// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "EngineWorker.h"

#include "core/SheetLayout.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLocale>

namespace
{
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

void EngineWorker::open(int id, const QString &path, const QString &password, const TextOptions &text)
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
    if (id != m_id || !m_info.finished || page < 0 || page >= m_info.pages.size())
        return;
    if (!m_links.contains(page)) {
        setMarker(m_path);
        m_links.insert(page, PageLinks::read(m_engine.links(page), page, m_info));
        setMarker(QString());
    }
    const PageLink link = PageLinks::at(m_links.value(page), point, reach, m_info.pages.at(page));
    if (link.isValid())
        emit linkFound(m_id, page, link);
}

// One piece at a time and back to the event loop, so that new requests get their turn
void EngineWorker::workOn()
{
    if (!m_tiles.isEmpty() || m_info.layoutPending)
        m_workTimer.start(0);
}

void EngineWorker::work()
{
    if (!m_tiles.isEmpty()) {
        drawTile();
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
    const DocumentInfo info = readInfo(&changedPages);
    if (info != m_info) {
        m_info = info;
        emit changed(m_id, m_info);
    }
    // Most are new, and nobody has their tiles
    QVector<int> redraw;
    for (int page : changedPages)
        if (m_drawnPages.contains(page))
            redraw.append(page);
    if (!redraw.isEmpty()) {
        for (int i = 0; i < m_sent.size(); ++i)
            if (redraw.contains(m_sent.at(i).page))
                m_sent[i] = TileKey(); // asked for again, it is another one
        emit pagesChanged(m_id, redraw);
    }
    if (m_info.layoutPending)
        m_workTimer.start(time.elapsed() < RestMs ? RestMs : 0);
    else
        setMarker(QString());
}

DocumentInfo EngineWorker::readInfo(QVector<int> *changedPages)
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
    info.readState(m_engine.execute("eoEngine.getState()"), changedPages);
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
