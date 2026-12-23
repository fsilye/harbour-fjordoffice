// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "EngineWorker.h"

#include "core/SheetLayout.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QFileInfo>
#include <QDateTime>
#include <QImageReader>
#include <QLocale>
#include <QRegularExpression>

#include <cmath>

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

namespace
{
    // On the disk before it takes the place of the file: after a power cut there is one or the other
    bool sync(const QString &path, int flags)
    {
        const int file = ::open(QFile::encodeName(path).constData(), flags);
        if (file < 0)
            return false;
        const bool done = ::fsync(file) == 0;
        ::close(file);
        return done;
    }

    bool replace(const QString &from, const QString &to)
    {
        if (!sync(from, O_RDONLY) || ::rename(QFile::encodeName(from).constData(), QFile::encodeName(to).constData()) != 0)
            return false;
        sync(QFileInfo(to).absolutePath(), O_RDONLY | O_DIRECTORY);
        return true;
    }

    // As Euro-Office's Android app: closing a document waits for one slice at most
    const int SliceMs = 30;
    const int RestMs = 5; // when a slice had little to do
}

EngineWorker::EngineWorker(const EnginePaths &paths)
    : m_paths(paths)
    , m_tempDir(paths.cache + QStringLiteral("/document"))
    , m_workTimer(this)
{
    m_workTimer.setSingleShot(true);
    connect(&m_workTimer, &QTimer::timeout, this, &EngineWorker::work);
}

EngineWorker::~EngineWorker()
{
    close();
}

bool EngineWorker::start(QString *error)
{
    if (m_started)
        return true;
    // Left by version 0.4's engine test
    QDir(m_paths.data + QStringLiteral("/engine-test")).removeRecursively();
    if (!m_engine.start && !m_engine.load(m_paths.install, error))
        return false;
    const int result = m_engine.start(QFile::encodeName(m_paths.install).constData(),
                                      QFile::encodeName(m_paths.data + QStringLiteral("/engine")).constData(),
                                      m_paths.buildId.toUtf8().constData(),
                                      QFile::encodeName(m_paths.converter).constData());
    m_started = result == FO_OK;
    if (!m_started)
        *error = QString::fromUtf8(m_engine.lastError());
    return m_started;
}

void EngineWorker::open(int id, const QString &path, const QString &password, const TextOptions &text, bool editPdf)
{
    close();
    if (id != m_wanted)
        return;
    OpenError reason = checkFile(path, m_paths.cache, m_paths.spareBytes);
    if (reason != OpenError::None) {
        emit failed(id, reason, QString());
        return;
    }
    m_path = path;
    setMarker(path);
    QString error;
    if (!start(&error)) {
        setMarker(QString());
        emit failed(id, isFull(m_paths.data, m_paths.spareBytes) ? OpenError::NoSpace : OpenError::EngineFailed, error);
        return;
    }
    emit opening(id);
    removeTemporaryFiles();
    QString language = QLocale::system().name();
    language.replace(QLatin1Char('_'), QLatin1Char('-'));
    struct Request { const std::atomic<int> &wanted; int id; } request = { m_wanted, id };
    const auto cancelled = [](void *context) {
        const Request *request = static_cast<const Request *>(context);
        return request->wanted != request->id;
    };
    m_engine.setPdfEditing(editPdf ? 1 : 0);
    const int result = m_engine.open(QFile::encodeName(path).constData(), QFile::encodeName(m_tempDir).constData(),
                                     password.toUtf8().constData(), language.toLatin1().constData(),
                                     text.encoding, text.delimiter, cancelled, &request);
    if (result != FO_OK) {
        // Before the temporary files go
        const bool full = isFull(m_paths.cache, m_paths.spareBytes / 10);
        removeTemporaryFiles();
        setMarker(QString());
        reason = full ? OpenError::NoSpace : openErrorOf(result, DocumentInfo::kindOf(path));
        if (result != FO_CANCELLED)
            emit failed(id, reason, QString::number(result) + QLatin1Char(' ') + QString::fromUtf8(m_engine.lastError()));
        return;
    }
    m_id = id;
    QVector<int> changedPages; // nobody has seen any yet
    m_info = DocumentInfo();
    m_info = readInfo(&changedPages);
    if (!m_info.finished)
        m_info.readTextOptions(m_engine.execute("JSON.stringify(eoEngine.textOptions || null)"));
    if (m_info.isSpreadsheet() && m_info.sheet < 0)
        switchTo(0);
    // Viewing, until editing is asked for
    if (!m_info.finished && !m_info.isSpreadsheet()) {
        TextEdit view;
        view.action = TextEdit::Edit;
        m_engine.execute(view.script(m_info.pages).constData());
    }
    emit opened(id, m_info);
    if (!m_info.layoutPending)
        setMarker(QString());
    workOn();
}

void EngineWorker::close()
{
    m_workTimer.stop();
    if (m_id == 0)
        return;
    m_id = 0;
    m_tiles.clear();
    m_sent.clear();
    m_sentCount = 0;
    m_drawnPages.clear();
    m_links.clear();
    m_editing = false;
    m_selection = TextSelection();
    m_composed.clear();
    m_previews.clear();
    m_nextPreview = 0;
    m_engine.close();
    removeTemporaryFiles();
    setMarker(QString());
}

void EngineWorker::showSheet(int id, int sheet)
{
    if (id != m_id)
        return;
    if (sheet >= 0 && sheet < m_info.sheets.size() && sheet != m_info.sheet) {
        m_tiles.clear(); // of the one that goes
        setMarker(m_path);
        switchTo(sheet);
        setMarker(QString());
    }
    emit sheetShown(m_id, m_info);
}

void EngineWorker::switchTo(int sheet)
{
    m_engine.execute(QByteArray("eoEngine.setActiveSheet(" + QByteArray::number(m_info.sheets.at(sheet).index)
                                + "); \"\"").constData());
    m_info = readInfo(nullptr);
}

bool EngineWorker::canDraw(const TileKey &tile) const
{
    if (!m_info.isSpreadsheet())
        return tile.page >= 0 && tile.page < m_info.pages.size();
    // The engine knows only the sheet it shows; and its rows may have become higher
    return tile.page >= 0 && tile.page == m_info.sheet && !m_info.columns.isEmpty() && !m_info.rows.isEmpty()
            && tile.pageSize.height() == SheetLayout::height(m_info.columns, m_info.rows, tile.pageSize.width());
}

// The engine measures the text in rows only when it first draws them, and those whose height the
// file doesn't tell may then become higher: everything below moves. So before. Returns whether.
bool EngineWorker::measureRows(const TileKey &tile)
{
    SheetLayout layout;
    layout.set(tile.page, m_info.columns, m_info.rows, tile.pageSize.width() / m_info.columns.last());
    const QRect area = tile.rect();
    const QString script = QStringLiteral(
            "(function () { var sheet = Asc.editor.wb.getWorksheet(), end = sheet._getRowTop(%1);"
            " sheet._prepareCellTextMetricsCache(new Asc.Range(0, %2, 0, %3));"
            " return sheet._getRowTop(%1) === end ? \"\" : \"moved\"; })()")
            .arg(layout.rowCount()).arg(layout.rowAt(area.top())).arg(layout.rowAt(area.bottom() + 1));
    if (QByteArray(m_engine.execute(script.toLatin1().constData())) != "moved")
        return false;
    const DocumentInfo info = readInfo(nullptr);
    const bool moved = info != m_info;
    m_info = info;
    return moved;
}

void EngineWorker::draw(int id, const QVector<TileKey> &tiles, int received)
{
    if (id != m_id)
        return;
    while (m_sent.size() > m_sentCount - received)
        m_sent.removeFirst();
    m_tiles.clear();
    for (const TileKey &tile : tiles)
        if (!m_sent.contains(tile) && canDraw(tile))
            m_tiles.append(tile);
    workOn();
}

void EngineWorker::findLink(int id, int page, const QPointF &point, double reach)
{
    if (id != m_id || !(m_info.finished || m_info.pdfEditor) || page < 0 || page >= m_info.pages.size())
        return;
    if (!m_links.contains(page)) {
        setMarker(m_path);
        const QByteArray lines = m_info.pdfEditor ? QByteArray(m_engine.execute(DocumentInfo::linksScript(page).constData()))
                                                  : QByteArray(m_engine.links(page));
        m_links.insert(page, PageLinks::read(lines, page, m_info));
        setMarker(QString());
    }
    const PageLink link = PageLinks::at(m_links.value(page), point, reach, m_info.pages.at(page));
    if (link.isValid())
        emit linkFound(m_id, page, link);
}

void EngineWorker::followLink(int id, const QPointF &place)
{
    if (id != m_id || m_info.finished || m_info.isSpreadsheet() || m_info.pages.isEmpty())
        return;
    if (place.y() >= 0) {
        TextEdit tap;
        tap.action = TextEdit::PutCursor;
        tap.from = place;
        m_engine.execute(tap.script(m_info.pages).constData());
    }
    // As eoEngine's linkAtCursor(), then where the cursor is after following it. sdkjs gives a
    // table of contents' entry without its bookmark (a hidden one, for a heading): it is the link's
    const QJsonObject link = QJsonDocument::fromJson(m_engine.execute(
            "(function () { var api = Asc.editor, logic = api.WordControl.m_oLogicDocument, found = null;"
            " try { (api.getSelectedElements() || []).forEach(function (element) {"
            " if (found || element.get_ObjectType() !== Asc.c_oAscTypeSelectElement.Hyperlink) return;"
            " var value = element.get_ObjectValue(), inner = value.get_InternalHyperlink && value.get_InternalHyperlink();"
            " found = { url: value.get_Value() || '', anchor: (value.get_Bookmark && value.get_Bookmark())"
            " || (inner && inner.GetAnchor && inner.GetAnchor())"
            " || (value.is_TopOfDocument && value.is_TopOfDocument() ? '_top' : '') }; });"
            " if (!found || (!found.url && !found.anchor)) return 'null';"
            " if (found.url) return JSON.stringify(found);"
            " if (found.anchor === '_top') logic.MoveCursorToStartOfDocument(); else logic.GoToBookmark(found.anchor, false);"
            " logic.Document_UpdateSelectionState();"
            " var paragraph = logic.GetCurrentParagraph(), at = paragraph"
            " ? paragraph.Get_XYByContentPos(paragraph.Get_ParaContentPos(false, false)) : null;"
            " if (at) { found.page = at.PageNum; found.y = at.Y; }"
            " return JSON.stringify(found);"
            " } catch (e) { eoEngine.reportError(e); return 'null'; } })()")).object();
    if (link.isEmpty())
        return;
    PageLink found;
    const int tapped = qBound(0, int(std::floor(qMax(0.0, place.y()))), m_info.pages.size() - 1);
    found.area = QRectF(qMax(0.0, place.x()), qMax(0.0, place.y()) - tapped, 0, 0);
    const QString url = link.value(QStringLiteral("url")).toString();
    const QString anchor = link.value(QStringLiteral("anchor")).toString();
    if (!url.isEmpty()) {
        found.address = anchor.isEmpty() ? url : url + QLatin1Char('#') + anchor;
        // Only the web and mail, as the links the app makes
        if (!TextEdit::isLink(found.address))
            return;
    } else {
        const int page = link.value(QStringLiteral("page")).toInt(-1);
        if (page < 0 || page >= m_info.pages.size() || m_info.pages.at(page).height() <= 0)
            return;
        found.place = page + qBound(0.0, link.value(QStringLiteral("y")).toDouble() / m_info.pages.at(page).height(), 0.999);
    }
    emit linkFound(m_id, tapped, found);
    // The cursor moved
    QVector<int> changedPages;
    QByteArray state;
    const DocumentInfo info = readInfo(&changedPages, &state);
    takeInfo(info, changedPages);
    readSelection(state);
    emit edited(m_id, m_selection, false);
}

void EngineWorker::countWords(int id)
{
    if (id != m_id || m_info.finished || m_info.isSpreadsheet() || m_info.pages.isEmpty())
        return;
    emit wordsCounted(m_id, QJsonDocument::fromJson(m_engine.execute("eoEngine.getStatistics()")).object().toVariantMap());
}

// eoEngine.getOutline()'s headings, with where each paragraph begins
void EngineWorker::readHeadings(int id)
{
    if (id != m_id || m_info.finished || m_info.isSpreadsheet() || m_info.pages.isEmpty())
        return;
    const QByteArray json = m_engine.execute(
            "(function () { var outline = Asc.editor.asc_ShowDocumentOutline(), headings = [];"
            " try { for (var i = 0; i < outline.get_ElementsCount(); ++i) {"
            " if (i === 0 && outline.isFirstItemNotHeader()) continue;"
            " var text = (outline.get_Text(i) || '').trim(), paragraph = outline.Elements[i].Paragraph;"
            " if (!text || !paragraph) continue;"
            " var at = paragraph.Get_XYByContentPos(paragraph.Get_StartPos());"
            " headings.push({ title: text, level: outline.get_Level(i) + 1, page: at ? at.PageNum : -1, y: at ? at.Y : 0 }); }"
            " } finally { Asc.editor.asc_HideDocumentOutline(); }"
            " return JSON.stringify(headings); })()");
    QVariantList headings;
    for (const QJsonValue &value : QJsonDocument::fromJson(json).array()) {
        const QJsonObject heading = value.toObject();
        const int page = heading.value(QStringLiteral("page")).toInt(-1);
        if (page < 0 || page >= m_info.pages.size() || m_info.pages.at(page).height() <= 0)
            continue;
        const double y = qBound(0.0, heading.value(QStringLiteral("y")).toDouble() / m_info.pages.at(page).height(), 0.999);
        headings.append(QVariantMap{
            {QStringLiteral("title"), heading.value(QStringLiteral("title")).toString()},
            {QStringLiteral("level"), qMax(1, heading.value(QStringLiteral("level")).toInt())},
            {QStringLiteral("page"), page + 1},
            {QStringLiteral("place"), page + y}
        });
    }
    emit headingsRead(m_id, headings);
}

void EngineWorker::edit(int id, const QVector<TextEdit> &edits)
{
    if (id != m_id)
        return;
    if (m_info.finished) {
        emit edited(m_id, m_selection, true);
        return;
    }
    const bool sheet = m_info.isSpreadsheet();
    for (const TextEdit &edit : edits) {
        if (edit.action == TextEdit::Edit) {
            // A spreadsheet's engine has no view-only state; the names of its functions, for formulas
            if (sheet && edit.on && !m_editing)
                readFunctions();
            m_editing = edit.on;
        }
        if (edit.action == TextEdit::Save) {
            m_composed.clear(); // saving finishes it
            emit saved(m_id, edit.text, saveTo(edit.text, edit.internal, edit.on), edit.on, edit.recovery);
            continue;
        }
        if (edit.action == TextEdit::Password) {
            m_engine.setPassword(edit.text.toUtf8().constData());
            continue;
        }
        if (sheet) {
            const QByteArray script = edit.sheetScript();
            const QByteArray result = script.isEmpty() ? QByteArray() : QByteArray(m_engine.execute(script.constData()));
            if (edit.action == TextEdit::Copy || edit.action == TextEdit::Cut)
                emitCopied(result);
            continue;
        }
        if (edit.action == TextEdit::InsertImage) {
            const TextEdit picture = takePicture(edit);
            if (picture.text.isEmpty())
                qWarning() << "Can't insert the picture" << edit.text;
            else
                m_engine.execute(picture.script(m_info.pages).constData());
            m_composed.clear();
            continue;
        }
        const QByteArray result = m_engine.execute(edit.script(m_info.pages).constData());
        if (edit.action == TextEdit::Edit && edit.on)
            readFonts();
        // Everything else ends the word the keyboard composed, where it is
        m_composed = edit.action == TextEdit::Type ? edit.compose : QString();
        if (edit.action == TextEdit::Copy || edit.action == TextEdit::Cut)
            emitCopied(result);
    }
    QVector<int> changedPages;
    QByteArray state;
    const DocumentInfo info = readInfo(&changedPages, &state);
    takeInfo(info, changedPages);
    readSelection(state);
    emit edited(m_id, m_selection, true);
    workOn();
}

void EngineWorker::emitCopied(const QByteArray &result)
{
    const QJsonObject clip = QJsonDocument::fromJson(result).object();
    const QString text = clip.value(QStringLiteral("text")).toString();
    const QString internal = clip.value(QStringLiteral("internal")).toString();
    if (!text.isEmpty() || !internal.isEmpty())
        emit copied(m_id, text, internal);
}

void EngineWorker::readFunctions()
{
    QStringList names;
    for (const QJsonValue &name : QJsonDocument::fromJson(m_engine.execute("eoEngine.getFunctions()")).array()) {
        if (!name.toString().isEmpty())
            names.append(name.toString());
    }
    emit functionsRead(m_id, names);
}

// Beside the file first, which then takes its place: a failure leaves the file as it was
SaveError EngineWorker::saveTo(const QString &path, const QString &format, bool copy)
{
    const QFileInfo target(path);
    const QString folder = target.absolutePath();
    if (!QFileInfo(folder).isWritable() || (target.exists() && !target.isWritable()))
        return SaveError::NoAccess;
    const QString temporary = folder + QStringLiteral("/.") + target.fileName() + QStringLiteral(".saving");
    QFile::remove(temporary);
    // A copy changes nothing: the engine counts the document as saved after writing a file
    // A spreadsheet counts as changed by its history alone (SetDocumentModified does nothing there):
    // where it was saved, and whether it has to be saved anyway
    const bool sheet = m_info.isSpreadsheet();
    const QByteArray before = m_engine.execute(sheet ? "JSON.stringify([AscCommon.History.SavedIndex, !!AscCommon.History.ForceSave,"
                                                       " !!eoEngine.passwordChanged])"
                                                     : "JSON.stringify([Asc.editor.isDocumentModified(), !!eoEngine.passwordChanged])");
    QElapsedTimer time;
    time.start();
    const int result = m_engine.save(QFile::encodeName(temporary).constData(), format.toLatin1().constData(),
                                     QFile::encodeName(m_tempDir + QStringLiteral("/saving")).constData());
    bool done = result == FO_OK && QFileInfo(temporary).size() > 0;
    if (done) {
        if (target.exists())
            QFile::setPermissions(temporary, QFile::permissions(path));
        done = replace(temporary, path);
    }
    qInfo() << (copy ? "Kept a copy of the work:" : "Saved:") << time.elapsed() << "ms, result" << result << done;
    SaveError error = SaveError::None;
    if (!done) {
        error = isFull(folder, m_paths.spareBytes / 10) ? SaveError::NoSpace : SaveError::Failed;
        if (result != FO_OK)
            qWarning() << "Can't save:" << result << m_engine.lastError();
        QFile::remove(temporary);
    }
    if (result == FO_OK && copy && sheet) {
        const QJsonArray was = QJsonDocument::fromJson(before).array();
        const QJsonValue index = was.at(0);
        m_engine.execute(QStringLiteral("AscCommon.History.SavedIndex = %1; AscCommon.History.ForceSave = %2;"
                                        " eoEngine.passwordChanged = %3; \"\"")
                         .arg(index.isDouble() ? QString::number(index.toInt()) : QStringLiteral("null"),
                              QLatin1String(was.at(1).toBool() ? "true" : "false"), QLatin1String(was.at(2).toBool() ? "true" : "false"))
                         .toUtf8().constData());
    } else if (result == FO_OK && !done && sheet) {
        m_engine.execute("AscCommon.History.ForceSave = true; \"\"");
    } else if (result == FO_OK && copy) {
        const QJsonArray was = QJsonDocument::fromJson(before).array();
        m_engine.execute(QStringLiteral("Asc.editor.SetDocumentModified(%1); eoEngine.passwordChanged = %2; \"\"")
                         .arg(QLatin1String(was.at(0).toBool() ? "true" : "false"), QLatin1String(was.at(1).toBool() ? "true" : "false"))
                         .toUtf8().constData());
    } else if (result == FO_OK && !done) {
        m_engine.execute("Asc.editor.SetDocumentModified(true); \"\"");
    } else if (done && m_info.pdfEditor) {
        // pdf.js' afterSave() leaves it changed
        m_engine.execute("Asc.editor.SetDocumentModified(false); \"\"");
    }
    return error;
}

// A copy of the picture in the engine's folder, upright as the camera saw it and at most
// MaxSide pixels long: photos are much larger than a page needs, and the engine keeps them in
// memory and in the file
TextEdit EngineWorker::takePicture(const TextEdit &edit)
{
    const int MaxSide = 2560;
    TextEdit picture = edit;
    picture.text.clear();
    QImageReader reader(edit.text);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    QImage image;
    if (size.isValid() && qint64(size.width()) * size.height() <= 100000000LL) // not to fill the memory
        image = reader.read();
    // A photo the app took is the document's now
    if (edit.on)
        QFile::remove(edit.text);
    if (image.isNull())
        return picture;
    if (image.width() > MaxSide || image.height() > MaxSide)
        image = image.scaled(MaxSide, MaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QString folder = QString::fromUtf8(m_engine.execute("eoEngine.getImagesDirectory()"));
    if (folder.isEmpty() || !QDir().mkpath(folder))
        return picture;
    // Photos as JPEG; what may be see-through as PNG
    const bool png = image.hasAlphaChannel();
    static int count = 0;
    const QString name = QStringLiteral("picture-%1-%2.%3").arg(QDateTime::currentMSecsSinceEpoch(), 0, 36).arg(++count)
            .arg(QLatin1String(png ? "png" : "jpg"));
    if (!image.save(folder + QLatin1Char('/') + name, png ? "PNG" : "JPEG", png ? -1 : 90))
        return picture;
    picture.text = name;
    picture.imageSize = image.size();
    return picture;
}

void EngineWorker::drawPreviews(int id, const QString &kind, int width)
{
    if (id != m_id || m_info.finished || m_info.isSpreadsheet() || width <= 0)
        return;
    static const QRegularExpression Kind(QStringLiteral("^[A-Za-z-]+$"));
    if (!Kind.match(kind).hasMatch())
        return;
    m_previewKind = kind;
    m_previewWidth = qMin(width, 1000);
    ++m_previewRound;
    m_previews = QJsonDocument::fromJson(m_engine.execute(QStringLiteral("eoEngine.previews(\"%1\")").arg(kind).toLatin1().constData()))
            .array().toVariantList();
    m_nextPreview = 0;
    emit previewsListed(m_id, kind, m_previewRound, m_previews);
    workOn();
}

// The engine draws them as pages with negative numbers
void EngineWorker::drawPreview()
{
    const int number = m_nextPreview++;
    const QVariantMap item = m_previews.at(number).toMap();
    const double width = item.value(QStringLiteral("width")).toDouble(), height = item.value(QStringLiteral("height")).toDouble();
    QImage image;
    if (width > 0 && height > 0) {
        image = QImage(m_previewWidth, qMax(1, int(std::round(m_previewWidth * height / width))), QImage::Format_RGB32);
        if (!m_engine.draw(-1 - number, image.width(), image.height(), 0, 0, image.width(), image.height(), image.bits()))
            image = QImage();
    }
    emit previewDrawn(m_id, m_previewKind, m_previewRound, number, image);
}

void EngineWorker::readFonts()
{
    const auto names = [this](const char *script) {
        QStringList list;
        for (const QJsonValue &name : QJsonDocument::fromJson(m_engine.execute(script)).array()) {
            if (!name.toString().isEmpty())
                list.append(name.toString());
        }
        return list;
    };
    emit fontsRead(m_id, names("eoEngine.getFonts()"), names("eoEngine.getDocumentFonts()"), names("eoEngine.getStyles()"),
                   names("JSON.stringify(JSON.parse(eoEngine.getThemeColors()).theme)"));
}

void EngineWorker::readSelection(const QByteArray &state)
{
    const QJsonObject engine = QJsonDocument::fromJson(state).object();
    const QString error = engine.value(QStringLiteral("error")).toString();
    if (!error.isEmpty())
        qWarning() << "The engine:" << error;
    // A spreadsheet has no text document for the bounds' script
    const QByteArray bounds = m_info.isSpreadsheet() ? QByteArray("{}") : QByteArray(m_engine.execute(TextSelection::boundsScript()));
    m_selection.read(state, bounds, m_info, m_editing);
    m_selection.leaveOut(m_composed);
}

// One piece at a time and back to the event loop, so that new requests get their turn
void EngineWorker::workOn()
{
    if (!m_tiles.isEmpty() || m_info.layoutPending || m_nextPreview < m_previews.size())
        m_workTimer.start(0);
}

void EngineWorker::work()
{
    if (!m_tiles.isEmpty()) {
        drawTile();
        workOn();
    } else if (m_nextPreview < m_previews.size()) {
        drawPreview();
        workOn();
    } else if (m_info.layoutPending) {
        layOut();
    }
}

void EngineWorker::drawTile()
{
    const TileKey tile = m_tiles.takeFirst();
    // The first time it is drawn is when a damaged page would bring the app down
    const bool first = !m_drawnPages.contains(tile.page) && !m_info.layoutPending;
    if (first)
        setMarker(m_path);
    QElapsedTimer time;
    time.start();
    if (m_info.isSpreadsheet() && measureRows(tile)) {
        if (first)
            setMarker(QString());
        m_tiles.clear(); // for the sheet as it was
        emit changed(m_id, m_info);
        return;
    }
    const QRect area = tile.rect();
    QImage image(area.size(), QImage::Format_RGB32);
    if (image.isNull() || !m_engine.draw(m_info.isSpreadsheet() ? 0 : tile.page, tile.pageSize.width(), tile.pageSize.height(),
                                         area.x(), area.y(), area.width(), area.height(), image.bits()))
        image = QImage();
    if (first)
        setMarker(QString());
    m_drawnPages.insert(tile.page);
    m_sent.append(tile);
    ++m_sentCount;
    emit tileDrawn(m_id, tile, image, int(time.elapsed()));
}

void EngineWorker::layOut()
{
    QElapsedTimer time;
    time.start();
    m_engine.execute(QByteArray("eoEngine.tick(" + QByteArray::number(SliceMs) + "); \"\"").constData());
    QVector<int> changedPages;
    QByteArray state;
    const DocumentInfo info = readInfo(&changedPages, &state);
    takeInfo(info, changedPages);
    // The pages under it may have moved
    if (!m_selection.isEmpty() || m_selection.cursor.isValid()) {
        const TextSelection was = m_selection;
        readSelection(state);
        if (m_selection != was)
            emit edited(m_id, m_selection, false);
    }
    if (m_info.layoutPending)
        m_workTimer.start(time.elapsed() < RestMs ? RestMs : 0);
    else
        setMarker(QString());
}

void EngineWorker::takeInfo(const DocumentInfo &info, const QVector<int> &changedPages)
{
    if (info != m_info) {
        m_info = info;
        emit changed(m_id, m_info);
    }
    // Most are new, and nobody has their tiles
    QVector<int> redraw;
    for (int page : changedPages)
        if (m_drawnPages.contains(page))
            redraw.append(page);
    if (redraw.isEmpty())
        return;
    for (int i = 0; i < m_sent.size(); ++i)
        if (redraw.contains(m_sent.at(i).page))
            m_sent[i] = TileKey(); // asked for again, it is another one
    emit pagesChanged(m_id, redraw);
}

DocumentInfo EngineWorker::readInfo(QVector<int> *changedPages, QByteArray *state)
{
    DocumentInfo info;
    if (m_engine.finishedPages()) {
        info.finished = true;
        info.pageCount = m_engine.pageCount();
        info.pages.reserve(info.pageCount);
        for (int page = 0; page < info.pageCount; ++page) {
            double width = 0, height = 0;
            m_engine.pageSize(page, &width, &height);
            info.pages.append(QSizeF(width, height));
        }
        info.readContents(m_engine.contents());
        return info;
    }
    // All at once: each call into JavaScript has its cost
    info.readPages(m_engine.execute("(function () { var sizes = []; for (var i = 0, n = eoEngine.getPageCount(); i < n; ++i)"
                                    " sizes.push(eoEngine.getPageWidth(i), eoEngine.getPageHeight(i));"
                                    " return JSON.stringify(sizes); })()"));
    const QByteArray json = m_engine.execute("eoEngine.getState()");
    info.readState(json, changedPages);
    if (state)
        *state = json;
    // A PDF's form fields; its contents once (they don't change)
    if (info.pdfEditor) {
        info.readFields(m_engine.execute(DocumentInfo::fieldsScript().constData()));
        if (m_info.pdfEditor && m_info.pages.size() == info.pages.size())
            info.contents = m_info.contents;
        else
            info.readContents(m_engine.execute(DocumentInfo::contentsScript().constData()));
    }
    info.text = m_info.text;
    if (info.columns.isEmpty() && info.rows.isEmpty() && info.sheet == m_info.sheet) {
        info.columns = m_info.columns;
        info.rows = m_info.rows;
    }
    return info;
}

void EngineWorker::removeTemporaryFiles()
{
    QDir(m_tempDir).removeRecursively();
}

// An empty path removes it
void EngineWorker::setMarker(const QString &path)
{
    QFile marker(m_paths.marker());
    if (path.isEmpty()) {
        marker.remove();
        return;
    }
    QDir().mkpath(m_paths.data);
    if (marker.open(QIODevice::WriteOnly))
        marker.write(path.toUtf8());
}
