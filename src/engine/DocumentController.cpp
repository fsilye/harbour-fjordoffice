// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentController.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>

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
    connect(m_worker, &EngineWorker::failed, this, &DocumentController::onFailed);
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

int DocumentController::open(const QString &path)
{
    reset(m_engineStarted ? Opening : Starting);
    m_id = ++m_lastId;
    m_worker->setWanted(m_id);
    m_crashedFile.clear();
    m_fileName = QFileInfo(path).fileName();
    m_kind = Kind(DocumentInfo::kindOf(m_fileName));
    m_time.start();
    QMetaObject::invokeMethod(m_worker, "open", Qt::QueuedConnection, Q_ARG(int, m_id), Q_ARG(QString, path));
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
    m_openingTime = 0;
    m_layoutTime = 0;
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

void DocumentController::setInfo(const DocumentInfo &info)
{
    m_info = info;
    if (!info.layoutPending && m_layoutTime == 0)
        m_layoutTime = int(m_time.elapsed());
    emit changed();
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
