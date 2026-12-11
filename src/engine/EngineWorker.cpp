// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "EngineWorker.h"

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

void EngineWorker::open(int id, const QString &path)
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
                                     "", language.toLatin1().constData(), cancelled, &request);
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
    m_info = readInfo(&changedPages);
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
    m_engine.close();
    removeTemporaryFiles();
    setMarker(QString());
}

void EngineWorker::draw(int id, const QVector<TileKey> &tiles, int received)
{
    if (id != m_id)
        return;
    while (m_sent.size() > m_sentCount - received)
        m_sent.removeFirst();
    m_tiles.clear();
    for (const TileKey &tile : tiles)
        if (!m_sent.contains(tile) && tile.page >= 0 && tile.page < m_info.pages.size())
            m_tiles.append(tile);
    workOn();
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
    const QRect area = tile.rect();
    QImage image(area.size(), QImage::Format_RGB32);
    if (image.isNull() || !m_engine.draw(tile.page, tile.pageSize.width(), tile.pageSize.height(),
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
    // All at once: each call into JavaScript has its cost
    info.readPages(m_engine.execute("(function () { var sizes = []; for (var i = 0, n = eoEngine.getPageCount(); i < n; ++i)"
                                    " sizes.push(eoEngine.getPageWidth(i), eoEngine.getPageHeight(i));"
                                    " return JSON.stringify(sizes); })()"));
    info.readState(m_engine.execute("eoEngine.getState()"), changedPages);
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
