// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentController.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <climits>

namespace
{
    const uint StackSize = 16 * 1024 * 1024; // layout and JavaScript recurse deeply
}

DocumentController::DocumentController(const EnginePaths &paths, QObject *parent)
    : QObject(parent)
    , m_marker(paths.marker())
    , m_worker(new EngineWorker(paths))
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
    connect(m_worker, &EngineWorker::failed, this, &DocumentController::onFailed);
    connect(m_worker, &EngineWorker::edited, this, &DocumentController::onEdited);
    connect(m_worker, &EngineWorker::copied, this, &DocumentController::onCopied);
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

int DocumentController::open(const QString &path, const QString &password, int encoding, int delimiter)
{
    reset(m_engineStarted ? Opening : Starting);
    m_id = ++m_lastId;
    m_worker->setWanted(m_id);
    m_crashedFile.clear();
    m_fileName = QFileInfo(path).fileName();
    m_kind = Kind(DocumentInfo::kindOf(m_fileName));
    m_time.start();
    TextOptions text;
    text.encoding = encoding;
    text.delimiter = delimiter;
    if (!text.isValid())
        text = TextOptions();
    QMetaObject::invokeMethod(m_worker, "open", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QString, path),
                              Q_ARG(QString, password), Q_ARG(TextOptions, text));
    emit changed();
    return m_id;
}

void DocumentController::close(int id)
{
    if (id == 0 || id != m_id)
        return;
    reset(Closed);
    m_worker->setWanted(0);
    QMetaObject::invokeMethod(m_worker, "close", Qt::QueuedConnection);
    emit changed();
}

void DocumentController::reset(State state)
{
    m_id = 0;
    m_state = state;
    m_error = NoError;
    m_kind = Unknown;
    m_fileName.clear();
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
    const bool hadSelection = m_selection != TextSelection();
    m_selection = TextSelection();
    if (hadSelection)
        emit selectionChanged();
    if (m_editing) {
        m_editing = false;
        emit editingChanged();
    }
}

void DocumentController::setEditing(bool editing)
{
    if (editing == m_editing || (editing && !canEdit()))
        return;
    m_editing = editing;
    TextEdit edit;
    edit.action = TextEdit::Edit;
    edit.on = editing;
    ask(edit);
    emit editingChanged();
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
    if (m_editing && (edit.action == TextEdit::Type || edit.action == TextEdit::Key))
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

void DocumentController::ask(const TextEdit &edit)
{
    if (!canEdit())
        return;
    if (!m_edits.isEmpty() && ((edit.replaceable() && m_edits.last().action == edit.action)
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
    QMetaObject::invokeMethod(m_worker, "edit", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QVector<TextEdit>, m_edits));
    m_edits.clear();
}

void DocumentController::onEdited(int id, const TextSelection &selection, bool answer)
{
    if (id != m_id)
        return;
    if (answer)
        m_editSent = false;
    if (selection != m_selection) {
        m_selection = selection;
        emit selectionChanged();
    }
    sendEdit();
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

void DocumentController::findLink(int page, qreal x, qreal y, qreal reach)
{
    if (m_state == Ready)
        QMetaObject::invokeMethod(m_worker, "findLink", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(int, page),
                                  Q_ARG(QPointF, QPointF(x, y)), Q_ARG(double, reach));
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
}

void DocumentController::onChanged(int id, const DocumentInfo &info)
{
    if (id == m_id)
        setInfo(info);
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
    m_info = info;
    // The name may say something else
    if (info.isSpreadsheet())
        m_kind = Spreadsheet;
    else if (info.finished)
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
