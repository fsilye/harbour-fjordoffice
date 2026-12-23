// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentController.h"
#include "view/PreviewImages.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <climits>
#include <cmath>

namespace
{
    const uint StackSize = 16 * 1024 * 1024; // layout and JavaScript recurse deeply
    const int CopyAfterMs = 30000; // a copy of the work, at most this long after a change
    const int QuietMs = 3000; // and not while the user types
    const double MmPerPoint = 25.4 / 72;

    // mm as points, to a tenth
    double points(double mm)
    {
        return std::round(mm / MmPerPoint * 10) / 10;
    }

    // Those the engine writes, of text documents, presentations and spreadsheets (editors-engine's
    // Document::SaveWithPassword)
    bool canWrite(const QString &suffix)
    {
        static const QStringList formats = {
            QStringLiteral("docx"), QStringLiteral("docm"), QStringLiteral("dotx"), QStringLiteral("dotm"),
            QStringLiteral("docxf"), QStringLiteral("oform"), QStringLiteral("odt"), QStringLiteral("ott"),
            QStringLiteral("rtf"), QStringLiteral("txt"), QStringLiteral("html"), QStringLiteral("epub"), QStringLiteral("fb2"),
            QStringLiteral("pptx"), QStringLiteral("pptm"), QStringLiteral("potx"), QStringLiteral("potm"),
            QStringLiteral("ppsx"), QStringLiteral("ppsm"), QStringLiteral("odp"), QStringLiteral("otp"),
            QStringLiteral("xlsx"), QStringLiteral("xlsm"), QStringLiteral("xltx"), QStringLiteral("xltm"),
            QStringLiteral("ods"), QStringLiteral("ots"), QStringLiteral("csv")
        };
        return formats.contains(suffix);
    }

    // name.docx beside the file, or name (2).docx, ...
    QString freeName(const QString &path, const QString &suffix)
    {
        const QFileInfo file(path);
        const QString start = file.absolutePath() + QLatin1Char('/') + file.completeBaseName();
        QString name = start + QLatin1Char('.') + suffix;
        for (int number = 2; QFileInfo::exists(name); ++number)
            name = QStringLiteral("%1 (%2).%3").arg(start).arg(number).arg(suffix);
        return name;
    }
}

DocumentController::DocumentController(const EnginePaths &paths, QObject *parent)
    : QObject(parent)
    , m_marker(paths.marker())
    , m_worker(new EngineWorker(paths))
    , m_templates(paths.install + QStringLiteral("/runtime/empty/"))
    , m_recovery(paths.data + QStringLiteral("/recovery"))
{
    qRegisterMetaType<DocumentInfo>();
    qRegisterMetaType<OpenError>();
    qRegisterMetaType<PageLink>();
    qRegisterMetaType<TextOptions>();
    qRegisterMetaType<TextEdit>();
    qRegisterMetaType<QVector<TextEdit>>();
    qRegisterMetaType<TextSelection>();
    qRegisterMetaType<TileKey>();
    qRegisterMetaType<QVector<TileKey>>();
    qRegisterMetaType<QVector<int>>();
    qRegisterMetaType<SaveError>();
    m_copyTimer.setSingleShot(true);
    connect(&m_copyTimer, &QTimer::timeout, this, &DocumentController::onCopyTimer);
    if (QGuiApplication *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive)
                keepWork();
        });
    QFile marker(m_marker);
    if (marker.open(QIODevice::ReadOnly)) {
        m_crashedFile = QString::fromUtf8(marker.readAll());
        marker.remove();
    }
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &EngineWorker::opening, this, &DocumentController::onOpening);
    connect(m_worker, &EngineWorker::opened, this, &DocumentController::onOpened);
    connect(m_worker, &EngineWorker::changed, this, &DocumentController::onChanged);
    connect(m_worker, &EngineWorker::sheetShown, this, &DocumentController::onSheetShown);
    connect(m_worker, &EngineWorker::pagesChanged, this, &DocumentController::onPagesChanged);
    connect(m_worker, &EngineWorker::tileDrawn, this, &DocumentController::onTileDrawn);
    connect(m_worker, &EngineWorker::linkFound, this, &DocumentController::onLinkFound);
    connect(m_worker, &EngineWorker::wordsCounted, this, &DocumentController::onWordsCounted);
    connect(m_worker, &EngineWorker::headingsRead, this, &DocumentController::onHeadingsRead);
    connect(m_worker, &EngineWorker::failed, this, &DocumentController::onFailed);
    connect(m_worker, &EngineWorker::edited, this, &DocumentController::onEdited);
    connect(m_worker, &EngineWorker::copied, this, &DocumentController::onCopied);
    connect(m_worker, &EngineWorker::functionsRead, this, &DocumentController::onFunctionsRead);
    connect(m_worker, &EngineWorker::fontsRead, this, &DocumentController::onFontsRead);
    connect(m_worker, &EngineWorker::saved, this, &DocumentController::onSaved);
    connect(m_worker, &EngineWorker::previewsListed, this, &DocumentController::onPreviewsListed);
    connect(m_worker, &EngineWorker::previewDrawn, this, &DocumentController::onPreviewDrawn);
    m_thread.setObjectName(QStringLiteral("engine"));
    m_thread.setStackSize(StackSize);
    m_thread.start();
    QMetaObject::invokeMethod(m_worker, "removeTemporaryFiles", Qt::QueuedConnection);
}

DocumentController::~DocumentController()
{
    stop(-1);
}

bool DocumentController::stop(int timeoutMs)
{
    if (!m_thread.isRunning())
        return true;
    m_worker->setWanted(0);
    m_thread.quit(); // the worker closes the document when it is deleted
    if (m_thread.wait(timeoutMs < 0 ? ULONG_MAX : ulong(timeoutMs)))
        return true;
    QFile::remove(m_marker); // the user ended this, it isn't a crash
    return false;
}

int DocumentController::open(const QString &path, const QString &password, int encoding, int delimiter, bool readOnly)
{
    TextOptions text;
    text.encoding = encoding;
    text.delimiter = delimiter;
    if (!text.isValid())
        text = TextOptions();
    const int id = openFile(path, path, password, text);
    m_hasPassword = !password.isEmpty();
    m_password = password;
    m_readOnly = readOnly;
    emit changed();
    return id;
}

bool DocumentController::canEditPdf() const
{
    // The engine knows a PDF to edit by its name
    return !m_readOnly && m_state == Ready && m_kind == Pdf && m_info.finished && QFileInfo(m_path).suffix() == QLatin1String("pdf");
}

int DocumentController::editPdf()
{
    if (!canEditPdf())
        return 0;
    const QString path = m_path, password = m_password;
    const int id = openFile(path, path, password, TextOptions(), true);
    m_hasPassword = !password.isEmpty();
    m_password = password;
    return id;
}

int DocumentController::restore(const QString &path, const QString &password)
{
    const Recovery::Copy copy = m_recovery.find(path);
    if (!copy.isValid())
        return open(path, password);
    // A PDF's work is a PDF, for the PDF editor
    const int id = openFile(copy.copy, path, password, TextOptions(), DocumentInfo::kindOf(path) == DocumentInfo::Pdf);
    m_restoring = true;
    m_readOnly = false;
    m_hasPassword = !password.isEmpty();
    m_password = password;
    return id;
}

// file is what the engine opens, path the document's file
int DocumentController::openFile(const QString &file, const QString &path, const QString &password, const TextOptions &text,
                                 bool editPdf)
{
    reset(m_engineStarted ? Opening : Starting);
    m_path = path;
    m_id = ++m_lastId;
    m_worker->setWanted(m_id);
    m_crashedFile.clear();
    m_fileName = QFileInfo(path).fileName();
    m_kind = Kind(DocumentInfo::kindOf(m_fileName));
    m_time.start();
    QMetaObject::invokeMethod(m_worker, "open", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QString, file),
                              Q_ARG(QString, password), Q_ARG(TextOptions, text), Q_ARG(bool, editPdf));
    emit changed();
    return m_id;
}

void DocumentController::close(int id)
{
    if (id == 0 || id != m_id)
        return;
    // What was asked is done first: saving, before leaving
    if (!m_edits.isEmpty())
        QMetaObject::invokeMethod(m_worker, "edit", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QVector<TextEdit>, m_edits));
    // Its work was undone, or saved
    else if (m_state == Ready && !modified() && !m_editSent && !m_saving && !m_restoring && m_recovery.find(m_path).isValid()) {
        m_recovery.forget(m_path);
        emit recoveryChanged();
    }
    reset(Closed);
    m_worker->setWanted(0);
    QMetaObject::invokeMethod(m_worker, "close", Qt::QueuedConnection);
    emit changed();
}

void DocumentController::leave(int id)
{
    if (id != 0 && id == m_id && canEdit() && (modified() || m_changed)) {
        m_changed = true;
        keepWork();
        save();
    }
    close(id);
}

void DocumentController::reset(State state)
{
    m_id = 0;
    m_state = state;
    m_error = NoError;
    m_kind = Unknown;
    m_fileName.clear();
    m_password.clear();
    m_info = DocumentInfo();
    for (Request &request : m_requests)
        request.tiles.clear();
    m_askedSheet = -1;
    if (m_sheet != -1) {
        m_sheet = -1;
        emit currentSheetChanged();
    }
    m_openingTime = 0;
    m_layoutTime = 0;
    m_tilesReceived = 0;
    m_drawingTime = 0;
    m_longestDrawingTime = 0;
    m_edits.clear();
    m_editSent = false;
    m_slideFollowed = false;
    m_headings.clear();
    m_headingsWanted = false;
    m_wordsWanted = false;
    if (m_mobileView) {
        m_mobileView = false;
        emit mobileViewChanged();
    }
    m_restoring = false;
    m_restoreMarked = false;
    m_changed = false;
    m_copyTimer.stop();
    if (m_saving) {
        m_saving = false; // the answer comes, but not for this one
        emit savingChanged();
    }
    const bool hadSelection = m_selection != TextSelection();
    m_selection = TextSelection();
    if (hadSelection)
        emit selectionChanged();
    if (!m_documentFonts.isEmpty() || !m_styles.isEmpty()) {
        m_documentFonts.clear();
        m_styles.clear();
        emit fontsChanged();
    }
    if (!m_previews.isEmpty()) {
        for (const QString &kind : m_previews.keys())
            PreviewImages::clear(kind);
        m_previews.clear();
        m_previewRounds.clear();
        emit previewsChanged();
    }
    if (m_editing) {
        m_editing = false;
        emit editingChanged();
    }
}

void DocumentController::setEditing(bool editing)
{
    if (editing == m_editing || (editing && (!canEdit() || m_readOnly)))
        return;
    m_editing = editing;
    TextEdit edit;
    edit.action = TextEdit::Edit;
    edit.on = editing;
    ask(edit);
    emit editingChanged();
    // They may have changed
    if (!editing)
        askHeadings();
}

void DocumentController::selectWords(const QPointF &from, const QPointF &to)
{
    TextEdit edit;
    edit.action = TextEdit::SelectWords;
    edit.from = from;
    edit.to = to;
    ask(edit);
}

void DocumentController::select(const QPointF &from, const QPointF &to)
{
    TextEdit edit;
    edit.action = TextEdit::Select;
    edit.from = from;
    edit.to = to;
    ask(edit);
}

void DocumentController::insertPicture(const QString &path, bool photo)
{
    TextEdit edit;
    edit.action = TextEdit::InsertImage;
    // The pickers give a URL
    edit.text = path.startsWith(QLatin1String("file:")) ? QUrl(path).toLocalFile() : path;
    // Only the app's own photos are removed
    const QFileInfo file(edit.text);
    edit.on = photo && file.fileName().startsWith(QLatin1String("photo-"))
              && file.absolutePath() == QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (m_editing && !path.isEmpty())
        ask(edit);
}

void DocumentController::dragDrawing(const QPointF &from, const QPointF &to)
{
    TextEdit edit;
    edit.action = TextEdit::DragDrawing;
    edit.from = from;
    edit.to = to;
    if (m_editing && !m_selection.drawings.isEmpty())
        ask(edit);
}

void DocumentController::drawInk(const QVariantList &places)
{
    TextEdit edit;
    edit.action = TextEdit::Ink;
    for (const QVariant &place : places) {
        const QVariant plain = place.userType() == qMetaTypeId<QJSValue>() ? place.value<QJSValue>().toVariant() : place;
        if (plain.canConvert<QPointF>())
            edit.points.append(plain.toPointF());
    }
    if (m_editing && pdfEditor() && (m_selection.format.pen || m_selection.format.eraser) && !edit.points.isEmpty())
        ask(edit);
}

void DocumentController::addTextBox(const QPointF &place)
{
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::TextBox;
    edit.from = place;
    if (m_editing && (pdfEditor() || m_kind == Presentation))
        type(edit);
}

void DocumentController::goToSlide(int slide)
{
    if (!m_editing || m_kind != Presentation || slide < 0 || slide >= m_info.pages.size())
        return;
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::Slide;
    edit.text = QStringLiteral("go");
    edit.value = slide;
    ask(edit);
}

void DocumentController::selectCells(int c1, int r1, int c2, int r2)
{
    if (!m_editing || m_kind != Spreadsheet || c1 < 0 || r1 < 0 || c2 < 0 || r2 < 0)
        return;
    TextEdit edit;
    edit.action = TextEdit::SelectCells;
    edit.from = QPointF(c1, r1);
    edit.to = QPointF(c2, r2);
    ask(edit);
}

void DocumentController::setCellText(const QString &text)
{
    if (!m_editing || m_kind != Spreadsheet)
        return;
    TextEdit edit;
    edit.action = TextEdit::CellText;
    edit.text = text;
    ask(edit);
}

void DocumentController::clearCells()
{
    if (!m_editing || m_kind != Spreadsheet)
        return;
    TextEdit edit;
    edit.action = TextEdit::ClearCells;
    ask(edit);
}

QVariantMap DocumentController::cells() const
{
    const TextSelection::Cells &cells = m_selection.cells;
    if (!m_editing || !cells.isValid())
        return QVariantMap();
    return QVariantMap{
        {QStringLiteral("col"), cells.col}, {QStringLiteral("row"), cells.row},
        {QStringLiteral("c1"), cells.c1}, {QStringLiteral("r1"), cells.r1},
        {QStringLiteral("c2"), cells.c2}, {QStringLiteral("r2"), cells.r2},
        {QStringLiteral("name"), cells.name}, {QStringLiteral("text"), cells.text}
    };
}

void DocumentController::onFunctionsRead(int id, const QStringList &names)
{
    if (id != m_id || names == m_functions)
        return;
    m_functions = names;
    emit functionsChanged();
}

void DocumentController::chooseFieldOption(int index)
{
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::FieldOption;
    edit.value = index;
    if (m_editing && pdfEditor() && index >= 0 && index < m_selection.format.fieldOptions.size())
        ask(edit);
}

QString DocumentController::signatureFile() const
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(folder);
    return folder + QStringLiteral("/signature-%1.png").arg(QDateTime::currentMSecsSinceEpoch(), 0, 36);
}

bool DocumentController::addSignature(const QString &path, const QRectF &drawn, const QPointF &place, qreal width)
{
    // Only what was drawn on, and a little space around it. Not used, the file goes
    QImage image(path);
    const QRect crop = drawn.toAlignedRect().adjusted(-4, -4, 4, 4).intersected(image.rect());
    if (!m_editing || !pdfEditor() || width <= 0 || drawn.isEmpty() || image.isNull() || crop.isEmpty()
            || !image.copy(crop).save(path, "PNG")) {
        QFile::remove(path);
        return false;
    }
    TextEdit edit;
    edit.action = TextEdit::InsertImage;
    edit.text = path;
    edit.on = true; // the app's own file: the document's now
    edit.from = place;
    edit.value = width;
    ask(edit);
    return true;
}

double DocumentController::nextRequiredField(double place) const
{
    const QVector<DocumentInfo::Field> fields = pdfEditor() ? m_info.emptyRequired() : QVector<DocumentInfo::Field>();
    if (fields.isEmpty())
        return -1;
    // Just above it, so that it isn't at the screen's edge; after the last, the first again
    for (const DocumentInfo::Field &field : fields) {
        const double top = field.page + field.area.y();
        if (top > place + 0.001)
            return top;
    }
    return fields.first().page + fields.first().area.y();
}

int DocumentController::emptyRequiredFields() const
{
    return pdfEditor() ? m_info.emptyRequired().size() : 0;
}

QVariantList DocumentController::requiredFields() const
{
    QVariantList list;
    if (pdfEditor())
        for (const DocumentInfo::Field &field : m_info.emptyRequired())
            list.append(QVariantMap{{QStringLiteral("page"), field.page}, {QStringLiteral("area"), field.area},
                                    {QStringLiteral("name"), field.name}});
    return list;
}

void DocumentController::selectAll()
{
    TextEdit edit;
    edit.action = TextEdit::SelectAll;
    ask(edit);
}

void DocumentController::clearSelection()
{
    TextEdit edit;
    edit.action = TextEdit::Clear;
    ask(edit);
}

void DocumentController::putCursor(const QPointF &place)
{
    if (!m_editing)
        return;
    TextEdit edit;
    edit.action = TextEdit::PutCursor;
    edit.from = place;
    ask(edit);
}

void DocumentController::copy()
{
    TextEdit edit;
    edit.action = TextEdit::Copy;
    ask(edit);
}

void DocumentController::cut()
{
    if (!m_editing)
        return;
    TextEdit edit;
    edit.action = TextEdit::Cut;
    ask(edit);
}

void DocumentController::paste(const QString &text)
{
    TextEdit edit;
    edit.action = TextEdit::Paste;
    edit.text = text;
    if (text == m_copiedText)
        edit.internal = m_copiedInternal;
    if (m_editing && (!edit.text.isEmpty() || !edit.internal.isEmpty()))
        ask(edit);
}

void DocumentController::type(const TextEdit &edit)
{
    if (m_editing && (edit.action == TextEdit::Type || edit.action == TextEdit::Key || edit.action == TextEdit::Undo
                      || edit.action == TextEdit::Redo || edit.action == TextEdit::Format))
        ask(edit);
}

void DocumentController::pressKey(int key, bool shift)
{
    TextEdit edit;
    edit.action = TextEdit::Key;
    edit.key = key;
    edit.shift = shift;
    type(edit);
}

void DocumentController::undo()
{
    TextEdit edit;
    edit.action = TextEdit::Undo;
    type(edit);
}

void DocumentController::redo()
{
    TextEdit edit;
    edit.action = TextEdit::Redo;
    type(edit);
}

QVariantMap DocumentController::format() const
{
    const TextFormat &format = m_selection.format;
    const bool known = m_editing && format.known;
    QVariantList chosen;
    for (int index : format.fieldChosen)
        chosen.append(index);
    return QVariantMap{
        {QStringLiteral("known"), known},
        {QStringLiteral("bold"), known && format.bold},
        {QStringLiteral("italic"), known && format.italic},
        {QStringLiteral("underline"), known && format.underline},
        {QStringLiteral("strikeout"), known && format.strikeout},
        {QStringLiteral("caps"), known && format.caps},
        {QStringLiteral("smallCaps"), known && format.smallCaps},
        {QStringLiteral("baseline"), known ? format.baseline : int(Normal)},
        {QStringLiteral("font"), known ? format.font : QString()},
        {QStringLiteral("size"), known ? format.size : 0.0},
        {QStringLiteral("color"), known ? format.color : QString()},
        {QStringLiteral("highlight"), known ? format.highlight : QString()},
        {QStringLiteral("style"), known ? format.style : QString()},
        {QStringLiteral("align"), known ? format.align : int(AlignUnknown)},
        {QStringLiteral("list"), known ? format.list : int(NoList)},
        {QStringLiteral("lineSpacing"), known && format.lineRule == TextFormat::Multiple ? format.line : 0.0},
        {QStringLiteral("spaceBefore"), known ? points(format.spaceBefore) : 0.0},
        {QStringLiteral("spaceAfter"), known ? points(format.spaceAfter) : 0.0},
        {QStringLiteral("firstLine"), known ? std::round(format.firstLine * 10) / 10 : 0.0},
        {QStringLiteral("rtl"), known && format.rtl},
        {QStringLiteral("shading"), known ? format.shading : QString()},
        {QStringLiteral("inTable"), known && format.inTable},
        {QStringLiteral("tableStyle"), known ? format.tableStyle : QString()},
        {QStringLiteral("tableStyleName"), known ? format.tableStyleName : QString()},
        {QStringLiteral("rows"), known ? format.rows : 0},
        {QStringLiteral("columns"), known ? format.columns : 0},
        {QStringLiteral("picture"), known && format.picture},
        {QStringLiteral("wrap"), known ? format.wrap : -1},
        {QStringLiteral("link"), known ? format.link : QString()},
        // The page: a size and margins by their names, "" for others
        {QStringLiteral("pageSize"), known ? TextEdit::pageSizeName(format.pageWidth, format.pageHeight) : QString()},
        {QStringLiteral("pageWidth"), known ? format.pageWidth : 0},
        {QStringLiteral("pageHeight"), known ? format.pageHeight : 0},
        {QStringLiteral("orientation"), known ? int(format.landscape) : -1},
        {QStringLiteral("margins"), known ? TextEdit::marginSetName(format.margins) : QString()},
        {QStringLiteral("pageColumns"), known ? format.pageColumns : 0},
        {QStringLiteral("watermark"), known ? format.watermark : QString()},
        {QStringLiteral("mobileView"), m_mobileView},
        {QStringLiteral("inNote"), known && format.inNote},
        {QStringLiteral("inHeaderFooter"), known && format.inHeaderFooter},
        {QStringLiteral("differentFirst"), known && format.differentFirst},
        {QStringLiteral("differentOddEven"), known && format.differentOddEven},
        {QStringLiteral("pdf"), known && format.pdf},
        {QStringLiteral("pen"), known && format.pen},
        {QStringLiteral("eraser"), known && format.eraser},
        {QStringLiteral("annotation"), known && format.annotation},
        {QStringLiteral("textBox"), known && format.textBox},
        {QStringLiteral("fieldType"), known ? format.fieldType : QString()},
        {QStringLiteral("fieldOptions"), known ? format.fieldOptions : QStringList()},
        {QStringLiteral("fieldChosen"), chosen},
        {QStringLiteral("slide"), known ? format.slide : -1},
        {QStringLiteral("slideCount"), known ? format.slideCount : 0},
        {QStringLiteral("slideHidden"), known && format.slideHidden},
        {QStringLiteral("layout"), known ? format.layout : -1},
        {QStringLiteral("layoutName"), known ? format.layoutName : QString()},
        {QStringLiteral("penColor"), m_penColor},
        {QStringLiteral("penWidth"), m_penWidth}
    };
}

QVariantList DocumentController::commands(const QString &tab) const
{
    QVariantList list;
    for (const Command &command : Command::all()) {
        // All of them for "": to find one
        if ((!tab.isEmpty() && tab != QLatin1String(command.tab)) || !command.isFor(m_kind))
            continue;
        list.append(QVariantMap{
            {QStringLiteral("name"), QString::fromLatin1(command.name)},
            {QStringLiteral("group"), QCoreApplication::translate("Commands", command.group)},
            {QStringLiteral("type"), int(command.type)},
            {QStringLiteral("tab"), QString::fromLatin1(command.tab)},
            {QStringLiteral("text"), QCoreApplication::translate("Commands", command.text)},
            {QStringLiteral("icon"), QString::fromLatin1(command.icon)},
            {QStringLiteral("columns"), command.columns}
        });
    }
    return list;
}

QVariantMap DocumentController::commandState() const
{
    const QVariantMap format = this->format();
    const bool known = format.value(QStringLiteral("known")).toBool();
    QVariantMap states;
    for (const Command &command : Command::all()) {
        const QVariant value = format.value(QLatin1String(command.state));
        states.insert(QString::fromLatin1(command.name), QVariantMap{
            {QStringLiteral("on"), known && command.type == Command::Toggle
                                   && (command.plain() ? value.toBool() : value.toInt() == command.stateValue)},
            {QStringLiteral("value"), value},
            // What the value is called, where it isn't the value itself
            {QStringLiteral("text"), command.property == TextEdit::TableStyle ? format.value(QStringLiteral("tableStyleName"))
                                     : command.property == TextEdit::Layout ? format.value(QStringLiteral("layoutName")) : QVariant()},
            {QStringLiteral("enabled"), known && isPossible(command)}
        });
    }
    return states;
}

bool DocumentController::isPossible(const Command &command) const
{
    switch (command.needs) {
    case Command::Nothing: return true;
    case Command::Selection: return hasSelection();
    case Command::NumberedList: return m_selection.format.list == TextFormat::Numbers;
    case Command::CopiedFormat: return m_selection.formatCopied;
    case Command::InTable: return m_selection.format.inTable;
    case Command::MergeableCells: return m_selection.format.canMerge;
    case Command::SplittableCell: return m_selection.format.canSplit;
    case Command::PictureSelected: return m_selection.format.picture;
    case Command::InLink: return !m_selection.format.link.isEmpty();
    case Command::InHeaderFooter: return m_selection.format.inHeaderFooter;
    case Command::InBody: return !m_selection.format.inHeaderFooter && !m_selection.format.inNote;
    case Command::InNote: return m_selection.format.inNote;
    case Command::AnnotationSelected: return m_selection.format.annotation;
    case Command::EmptyRequiredField: return pdfEditor() && !m_info.emptyRequired().isEmpty();
    case Command::SeveralSlides: return m_selection.format.slideCount > 1;
    case Command::NotFirstSlide: return m_selection.format.slide > 0;
    case Command::NotLastSlide: return m_selection.format.slide >= 0 && m_selection.format.slide < m_selection.format.slideCount - 1;
    }
    return false;
}

// Not checked against isPossible(): the edits before this one may not be answered yet
bool DocumentController::run(const QString &name, const QVariant &value)
{
    const Command *command = Command::find(name);
    TextEdit edit;
    // From QML a JavaScript value may come wrapped
    const QVariant plain = value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant() : value;
    if (!m_editing || !command || !command->edit(plain, &edit)) {
        qWarning() << "Can't run" << name << value;
        return false;
    }
    // A header or footer of the page the cursor is on
    if (edit.property == TextEdit::HeaderFooter && edit.action == TextEdit::Format)
        edit.value = qMax(0, m_selection.cursor.isValid() ? m_selection.cursor.page : m_selection.start.page);
    // The pen's colour and width are for the next time it is on, and now if it is
    if (edit.property == TextEdit::PenColor || edit.property == TextEdit::PenWidth) {
        if (edit.property == TextEdit::PenColor)
            m_penColor = edit.text.toUpper();
        else
            m_penWidth = edit.value;
        emit selectionChanged();
        if (!m_selection.format.pen)
            return true;
        edit.property = TextEdit::Pen;
        edit.on = true;
    }
    if (edit.property == TextEdit::Pen && edit.on) {
        edit.text = m_penColor;
        edit.value = m_penWidth;
    }
    type(edit);
    return true;
}

void DocumentController::onFontsRead(int id, const QStringList &fonts, const QStringList &documentFonts, const QStringList &styles,
                                      const QStringList &themeColors)
{
    if (id != m_id || (fonts == m_fonts && documentFonts == m_documentFonts && styles == m_styles
                       && themeColors == m_themeColors))
        return;
    m_fonts = fonts;
    m_documentFonts = documentFonts;
    m_styles = styles;
    m_themeColors = themeColors;
    emit fontsChanged();
}

void DocumentController::askPreviews(const QString &kind, int width)
{
    if (!m_editing || m_id == 0)
        return;
    QMetaObject::invokeMethod(m_worker, "drawPreviews", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QString, kind), Q_ARG(int, width));
}

void DocumentController::onPreviewsListed(int id, const QString &kind, int round, const QVariantList &items)
{
    if (id != m_id)
        return;
    // The old pictures, where the same one is in the same place
    const QVariantList old = m_previews.value(kind).toList();
    QVariantList list;
    for (int i = 0; i < items.size(); ++i) {
        const QVariantMap item = items.at(i).toMap();
        const QVariantMap was = i < old.size() ? old.at(i).toMap() : QVariantMap();
        const bool same = was.value(QStringLiteral("id")) == item.value(QStringLiteral("id"));
        list.append(QVariantMap{
            {QStringLiteral("id"), item.value(QStringLiteral("id")).toString()},
            {QStringLiteral("name"), item.value(QStringLiteral("name")).toString()},
            {QStringLiteral("source"), same ? was.value(QStringLiteral("source")).toString() : QString()}
        });
    }
    m_previewRounds.insert(kind, round);
    // Those of the round before stay until these are drawn
    PreviewImages::forget(kind, (round - 1) * 1000);
    m_previews.insert(kind, list);
    emit previewsChanged();
}

void DocumentController::onPreviewDrawn(int id, const QString &kind, int round, int number, const QImage &image)
{
    if (id != m_id || m_previewRounds.value(kind) != round)
        return;
    QVariantList list = m_previews.value(kind).toList();
    if (number >= list.size() || image.isNull())
        return;
    // Each round has its own addresses: QML keeps pictures by them
    const int slot = round * 1000 + number;
    PreviewImages::put(kind, slot, image);
    QVariantMap item = list.at(number).toMap();
    item.insert(QStringLiteral("source"), QStringLiteral("image://previews/%1/%2").arg(kind).arg(slot));
    list[number] = item;
    m_previews.insert(kind, list);
    emit previewsChanged();
}

void DocumentController::save()
{
    if (!canEdit() || m_saving)
        return;
    TextEdit edit;
    edit.action = TextEdit::Save;
    edit.internal = QFileInfo(m_path).suffix().toLower();
    edit.text = m_path;
    if (!canWrite(edit.internal) && !(pdfEditor() && edit.internal == QLatin1String("pdf"))) {
        edit.internal = QLatin1String(m_kind == Presentation ? "pptx" : m_kind == Spreadsheet ? "xlsx" : "docx");
        edit.text = freeName(m_path, edit.internal);
    }
    m_savingFrom = m_path;
    m_saving = true;
    emit savingChanged();
    ask(edit);
}

void DocumentController::keepWork()
{
    if (!m_changed || !canEdit())
        return;
    m_changed = false;
    m_copyTimer.stop();
    m_copyingFor = m_path;
    TextEdit edit;
    edit.action = TextEdit::Save;
    edit.text = m_recovery.copyFor(m_path);
    edit.internal = Recovery::formatFor(m_path);
    edit.on = true;
    edit.recovery = true;
    ask(edit);
}

void DocumentController::saveCopy(const QString &folder, const QString &name, const QString &format)
{
    if (!canEdit() || name.trimmed().isEmpty())
        return;
    TextEdit edit;
    edit.action = TextEdit::Save;
    edit.internal = format.toLower();
    edit.text = freeName(folder + QLatin1Char('/') + name.trimmed() + QLatin1Char('.') + edit.internal, edit.internal);
    edit.on = true;
    ask(edit);
}

void DocumentController::exportPdf()
{
    const QFileInfo file(m_path);
    saveCopy(file.absolutePath(), file.completeBaseName(), QStringLiteral("pdf"));
}

bool DocumentController::canSetPassword() const
{
    const QString suffix = QFileInfo(m_path).suffix().toLower();
    return canEdit() && !m_readOnly && (suffix == QLatin1String("docx") || suffix == QLatin1String("docm") || suffix == QLatin1String("dotx")
                         || suffix == QLatin1String("dotm"));
}

void DocumentController::setPassword(const QString &password)
{
    if (!canSetPassword())
        return;
    TextEdit edit;
    edit.action = TextEdit::Password;
    edit.text = password;
    ask(edit);
    // Counted as a change, to be saved
    m_changed = true;
    if (!m_copyTimer.isActive())
        m_copyTimer.start(CopyAfterMs);
    if (m_hasPassword != !password.isEmpty()) {
        m_hasPassword = !password.isEmpty();
        emit changed();
    }
}

QString DocumentController::newDocument(const QString &folder, const QString &name, const QString &format) const
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.contains(QLatin1Char('/'))
            || (format != QLatin1String("docx") && format != QLatin1String("odt") && format != QLatin1String("pptx")
                && format != QLatin1String("xlsx"))
            || !QDir().mkpath(folder))
        return QString();
    const QString path = freeName(folder + QLatin1Char('/') + trimmed + QLatin1Char('.') + format, format);
    if (!QFile::copy(m_templates + QStringLiteral("new.") + format, path))
        return QString();
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser | QFileDevice::WriteUser);
    return path;
}

void DocumentController::onCopyTimer()
{
    const qint64 quiet = m_lastChange.isValid() ? m_lastChange.elapsed() : QuietMs;
    if (quiet < QuietMs)
        m_copyTimer.start(int(QuietMs - quiet));
    else
        keepWork();
}

QDateTime DocumentController::recoveryTime(const QString &path) const
{
    return m_recovery.find(path).time;
}

void DocumentController::discardRecovery(const QString &path)
{
    m_recovery.forget(path);
    emit recoveryChanged();
}

QStringList DocumentController::recoveredFiles() const
{
    QStringList paths;
    for (const Recovery::Copy &copy : m_recovery.all())
        paths.append(copy.path);
    return paths;
}

void DocumentController::onSaved(int id, const QString &path, SaveError error, bool copy, bool recovery)
{
    if (recovery) {
        if (error == SaveError::None && m_recovery.remember(m_copyingFor))
            emit recoveryChanged();
        return;
    }
    if (copy) {
        emit copySaved(int(error), QFileInfo(path).fileName());
        return;
    }
    const bool current = id == m_id;
    if (current && m_saving) {
        m_saving = false;
        emit savingChanged();
    }
    const bool other = path != m_savingFrom;
    if (error == SaveError::None) {
        m_recovery.forget(m_savingFrom);
        m_recovery.forget(path);
        emit recoveryChanged();
        if (current) {
            m_changed = false;
            m_copyTimer.stop();
            if (other) {
                m_path = path;
                m_fileName = QFileInfo(path).fileName();
                emit changed();
            }
        }
    } else if (current) {
        // Kept, at least
        m_changed = true;
        keepWork();
    }
    emit saved(int(error), QFileInfo(path).fileName(), other);
    if (error == SaveError::None)
        emit fileSaved(path);
}

void DocumentController::ask(const TextEdit &edit)
{
    if (!canEdit())
        return;
    if (edit.changes() && m_editing) {
        m_changed = true;
        m_lastChange.start();
        if (!m_copyTimer.isActive())
            m_copyTimer.start(CopyAfterMs);
    }
    if (!m_edits.isEmpty() && ((edit.replaceable() && m_edits.last().action == edit.action
                                && m_edits.last().property == edit.property)
                               || (edit.composesOnly() && m_edits.last().composesOnly())))
        m_edits.last() = edit;
    else
        m_edits.append(edit);
    sendEdit();
}

// What came while the engine was busy goes together: a finger sends more than the engine can do,
// and letters shouldn't wait for each other
void DocumentController::sendEdit()
{
    if (m_editSent || m_edits.isEmpty())
        return;
    m_editSent = true;
    // A slide added, moved or deleted: its answer shows the slide that is current then
    for (const TextEdit &edit : m_edits)
        if (edit.action == TextEdit::Format && edit.property == TextEdit::Slide && edit.text != QLatin1String("hide")
                && edit.text != QLatin1String("show") && edit.text != QLatin1String("go"))
            m_slideFollowed = true;
    QMetaObject::invokeMethod(m_worker, "edit", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QVector<TextEdit>, m_edits));
    m_edits.clear();
}

void DocumentController::onEdited(int id, const TextSelection &selection, bool answer)
{
    if (id != m_id)
        return;
    bool followed = false;
    if (answer) {
        m_editSent = false;
        followed = m_slideFollowed && selection.format.slide >= 0;
        m_slideFollowed = false;
    }
    if (selection.modified && m_restoreMarked)
        m_restoring = false;
    const bool navigated = selection.navigate >= 0 || followed;
    if (selection != m_selection) {
        m_selection = selection;
        emit selectionChanged();
    }
    if (navigated)
        emit this->navigated(followed ? double(selection.format.slide) : selection.navigate);
    sendEdit();
    sendQuestions();
}

void DocumentController::onCopied(int id, const QString &text, const QString &internal)
{
    if (id != m_id)
        return;
    m_copiedText = text;
    m_copiedInternal = internal;
    emit copied(text);
}

void DocumentController::draw(QObject *view, int priority, const QVector<TileKey> &tiles)
{
    if (m_state != Ready)
        return;
    auto request = std::find_if(m_requests.begin(), m_requests.end(),
                                [view](const Request &request) { return request.view == view; });
    if (request == m_requests.end()) {
        if (tiles.isEmpty())
            return;
        connect(view, &QObject::destroyed, this, [this](QObject *gone) {
            const auto last = std::remove_if(m_requests.begin(), m_requests.end(),
                                             [gone](const Request &request) { return request.view == gone; });
            m_requests.erase(last, m_requests.end());
            sendSoon();
        });
        m_requests.append(Request{view, priority, tiles});
    } else {
        request->priority = priority;
        request->tiles = tiles;
    }
    sendSoon();
}

// When all views have asked: the most urgent may not be the first to do so
void DocumentController::sendSoon()
{
    if (!m_sending)
        QMetaObject::invokeMethod(this, "sendRequests", Qt::QueuedConnection);
    m_sending = true;
}

void DocumentController::sendRequests()
{
    m_sending = false;
    if (m_state != Ready)
        return;
    QVector<const Request *> sorted;
    for (const Request &request : m_requests)
        sorted.append(&request);
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Request *a, const Request *b) { return a->priority < b->priority; });
    QVector<TileKey> tiles;
    for (const Request *request : sorted)
        for (const TileKey &tile : request->tiles)
            if (!tiles.contains(tile))
                tiles.append(tile);
    QMetaObject::invokeMethod(m_worker, "draw", Qt::QueuedConnection, Q_ARG(int, m_id),
                              Q_ARG(QVector<TileKey>, tiles), Q_ARG(int, m_tilesReceived));
}

QStringList DocumentController::sheetNames() const
{
    QStringList names;
    for (const DocumentInfo::Sheet &sheet : m_info.sheets)
        names.append(sheet.name);
    return names;
}

QVariantList DocumentController::contents() const
{
    if (m_kind == Text)
        return m_headings;
    QVariantList entries;
    for (const DocumentInfo::Entry &entry : m_info.contents)
        entries.append(QVariantMap{
            {QStringLiteral("title"), entry.title},
            {QStringLiteral("level"), entry.level},
            {QStringLiteral("page"), int(entry.place) + 1},
            {QStringLiteral("place"), entry.place}
        });
    return entries;
}

void DocumentController::openLinkAtCursor()
{
    if (canEdit() && m_kind == Text)
        QMetaObject::invokeMethod(m_worker, "followLink", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QPointF, QPointF(-1, -1)));
}

void DocumentController::findLink(int page, qreal x, qreal y, qreal reach)
{
    if (canEdit() && m_kind == Text && page >= 0 && page < m_info.pages.size()) {
        QMetaObject::invokeMethod(m_worker, "followLink", Qt::QueuedConnection, Q_ARG(int, m_id),
                                  Q_ARG(QPointF, QPointF(qBound(0.0, x, 1.0), page + qBound(0.0, y, 0.999))));
        return;
    }
    if (m_state == Ready)
        QMetaObject::invokeMethod(m_worker, "findLink", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(int, page),
                                  Q_ARG(QPointF, QPointF(x, y)), Q_ARG(double, reach));
}

void DocumentController::askHeadings()
{
    if (!canEdit() || m_kind != Text)
        return;
    m_headingsWanted = true;
    sendQuestions();
}

void DocumentController::countWords()
{
    if (!canEdit() || m_kind != Text)
        return;
    m_wordsWanted = true;
    sendQuestions();
}

void DocumentController::sendQuestions()
{
    if (m_editSent || !m_edits.isEmpty())
        return;
    if (m_headingsWanted)
        QMetaObject::invokeMethod(m_worker, "readHeadings", Qt::QueuedConnection, Q_ARG(int, m_id));
    if (m_wordsWanted)
        QMetaObject::invokeMethod(m_worker, "countWords", Qt::QueuedConnection, Q_ARG(int, m_id));
    m_headingsWanted = false;
    m_wordsWanted = false;
}

void DocumentController::onWordsCounted(int id, const QVariantMap &counts)
{
    if (id == m_id)
        emit wordsCounted(counts);
}

void DocumentController::onHeadingsRead(int id, const QVariantList &headings)
{
    if (id != m_id || headings == m_headings)
        return;
    m_headings = headings;
    emit changed();
}

void DocumentController::find(const QString &text, bool matchCase, bool wholeWords, bool forward)
{
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::Find;
    edit.text = text;
    edit.value = (matchCase ? TextEdit::MatchCase : 0) | (wholeWords ? TextEdit::WholeWords : 0);
    edit.on = forward;
    if (!text.isEmpty())
        ask(edit);
}

void DocumentController::replace(const QString &text, const QString &replacement, bool matchCase, bool wholeWords, bool all)
{
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::Replace;
    edit.text = text;
    edit.replacement = replacement;
    edit.value = (matchCase ? TextEdit::MatchCase : 0) | (wholeWords ? TextEdit::WholeWords : 0);
    edit.on = all;
    if (m_editing && !text.isEmpty())
        ask(edit);
}

void DocumentController::endFind()
{
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::EndFind;
    if (m_selection.search.count >= 0)
        ask(edit);
}

QVariantMap DocumentController::search() const
{
    return QVariantMap{
        {QStringLiteral("count"), m_selection.search.count},
        {QStringLiteral("current"), m_selection.search.current},
        {QStringLiteral("replaced"), m_selection.search.replaced}
    };
}

void DocumentController::setMobileView(bool on, qreal widthMm, qreal heightMm, qreal scale, qreal keep)
{
    if (!canEdit() || m_kind != Text || (!on && !m_mobileView) || (on && (widthMm < 20 || heightMm < 20 || scale <= 0)))
        return;
    TextEdit edit;
    edit.action = TextEdit::Format;
    edit.property = TextEdit::MobileView;
    edit.on = on;
    edit.from = QPointF(widthMm, heightMm);
    edit.value = scale;
    edit.to = QPointF(0, keep);
    ask(edit);
    if (on != m_mobileView) {
        m_mobileView = on;
        emit mobileViewChanged();
    }
    // At other places now
    if (!m_headings.isEmpty())
        askHeadings();
}

void DocumentController::setCurrentSheet(int sheet)
{
    if (sheet == m_sheet || sheet < 0 || sheet >= m_info.sheets.size())
        return;
    m_sheet = sheet;
    askForSheet();
    emit currentSheetChanged();
}

// One at a time: a large sheet takes a while, and only the last one asked for matters
void DocumentController::askForSheet()
{
    if (m_askedSheet >= 0 || m_sheet == m_info.sheet)
        return;
    m_askedSheet = m_sheet;
    QMetaObject::invokeMethod(m_worker, "showSheet", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(int, m_sheet));
}

int DocumentController::peakMemory()
{
    QFile status(QStringLiteral("/proc/self/status"));
    if (status.open(QIODevice::ReadOnly)) {
        for (const QByteArray &line : status.readAll().split('\n'))
            if (line.startsWith("VmHWM:"))
                return line.mid(6).trimmed().split(' ').first().toInt() / 1024;
    }
    return 0;
}

void DocumentController::onOpening(int id)
{
    m_engineStarted = true;
    if (id != m_id)
        return;
    m_state = Opening;
    emit changed();
}

void DocumentController::onOpened(int id, const DocumentInfo &info)
{
    if (id != m_id) // closed meanwhile; the worker gets that request next
        return;
    m_state = Ready;
    m_openingTime = int(m_time.elapsed());
    setInfo(info);
    markRestored();
}

// What was restored counts as changed, until it is saved. Once it is laid out: the engine counts a
// document it has just opened as unchanged then
void DocumentController::markRestored()
{
    if (!m_restoring || m_restoreMarked || m_state != Ready || m_info.layoutPending)
        return;
    m_restoreMarked = true;
    TextEdit edit;
    edit.action = TextEdit::Modified;
    ask(edit);
}

void DocumentController::onChanged(int id, const DocumentInfo &info)
{
    if (id != m_id)
        return;
    setInfo(info);
    markRestored();
}

void DocumentController::onSheetShown(int id, const DocumentInfo &info)
{
    if (id != m_id)
        return;
    const int asked = m_askedSheet;
    m_askedSheet = -1;
    const bool other = m_sheet == asked && info.sheet != asked;
    if (other) // the engine couldn't
        m_sheet = info.sheet;
    setInfo(info);
    askForSheet(); // if another was asked for since
    if (other)
        emit currentSheetChanged();
}

void DocumentController::setInfo(const DocumentInfo &info)
{
    const bool wasPending = m_info.layoutPending || m_info.pages.isEmpty();
    m_info = info;
    // The name may say something else
    if (info.isSpreadsheet())
        m_kind = Spreadsheet;
    else if (info.finished || info.pdfEditor)
        m_kind = Pdf;
    else if (m_kind == Spreadsheet || m_kind == Pdf)
        m_kind = Text;
    if (!info.layoutPending && m_layoutTime == 0)
        m_layoutTime = int(m_time.elapsed());
    const bool first = m_sheet < 0 && info.sheet >= 0;
    if (first)
        m_sheet = info.sheet;
    emit changed();
    if (first)
        emit currentSheetChanged();
    // The headings, once they are all laid out
    if (m_kind == Text && m_state == Ready && wasPending && !info.layoutPending)
        askHeadings();
}

void DocumentController::onPagesChanged(int id, const QVector<int> &pages)
{
    if (id == m_id)
        emit pagesChanged(pages);
}

void DocumentController::onTileDrawn(int id, const TileKey &tile, const QImage &image, int ms)
{
    if (id != m_id)
        return;
    ++m_tilesReceived;
    for (Request &request : m_requests)
        request.tiles.removeOne(tile);
    m_drawingTime += ms;
    m_longestDrawingTime = qMax(m_longestDrawingTime, ms);
    if (image.isNull())
        qWarning() << "Can't draw page" << tile.page + 1;
    emit tileDrawn(tile, image);
    emit tilesDrawn();
}

void DocumentController::onLinkFound(int id, int page, const PageLink &link)
{
    if (id == m_id)
        emit linkFound(page, link.area, link.address, link.place);
}

void DocumentController::onFailed(int id, OpenError error, const QString &details)
{
    qWarning() << "Can't open a document:" << int(error) << details;
    if (id != m_id)
        return;
    m_state = Failed;
    m_error = Error(error);
    emit changed();
}
