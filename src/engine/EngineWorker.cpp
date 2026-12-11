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
    , m_layoutTimer(this)
{
    m_layoutTimer.setSingleShot(true);
    connect(&m_layoutTimer, &QTimer::timeout, this, &EngineWorker::layOut);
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
    m_info = readInfo();
    emit opened(id, m_info);
    if (m_info.layoutPending)
        m_layoutTimer.start(0);
    else
        setMarker(QString());
}

void EngineWorker::close()
{
    m_layoutTimer.stop();
    if (m_id == 0)
        return;
    m_id = 0;
    m_engine.close();
    removeTemporaryFiles();
    setMarker(QString());
}

void EngineWorker::layOut()
{
    QElapsedTimer time;
    time.start();
    m_engine.execute(QByteArray("eoEngine.tick(" + QByteArray::number(SliceMs) + "); \"\"").constData());
    const DocumentInfo info = readInfo();
    if (info != m_info) {
        m_info = info;
        emit changed(m_id, m_info);
    }
    // Through the event loop, so that a request to close gets its turn
    if (m_info.layoutPending)
        m_layoutTimer.start(time.elapsed() < RestMs ? RestMs : 0);
    else
        setMarker(QString());
}

DocumentInfo EngineWorker::readInfo()
{
    DocumentInfo info;
    info.pageCount = m_engine.pageCount();
    double width = 0, height = 0;
    m_engine.pageSize(0, &width, &height);
    info.pageSize = QSizeF(width, height);
    info.readState(m_engine.execute("eoEngine.getState()"));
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
