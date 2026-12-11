// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Owns the engine, on EngineThread's thread: opens one document at a time and lays out its pages.

#pragma once

#include "EngineLibrary.h"
#include "core/DocumentInfo.h"
#include "core/OpenError.h"

#include <QObject>
#include <QTimer>

#include <atomic>

struct EnginePaths
{
    QString install; // has lib/ and runtime/
    QString data;    // the app's own, for the runtime folder
    QString cache;   // for the open document's temporary files
    QString buildId; // another one renews the runtime folder
    QString converter; // the program that can be the Converter; empty: none
    qint64 spareBytes = 50 * 1024 * 1024; // to leave free on the disk

    // Names the document while it is being opened: still there at the next start if the app
    // didn't survive that
    QString marker() const { return data + QStringLiteral("/opening"); }
};

class EngineWorker : public QObject
{
    Q_OBJECT

public:
    explicit EngineWorker(const EnginePaths &paths);
    ~EngineWorker() override; // closes the document; on the thread, too

    // The request that still matters, or 0. From any thread: stops the conversion for another one
    void setWanted(int id) { m_wanted = id; }

public slots:
    void removeTemporaryFiles(); // after a crash, too
    // id names the request in the signals
    void open(int id, const QString &path);
    void close();

signals:
    void opening(int id);   // the engine has started
    void opened(int id, const DocumentInfo &info);
    void changed(int id, const DocumentInfo &info);
    // details are for the log. Not sent for a request that isn't wanted any more
    void failed(int id, OpenError error, const QString &details);

private slots:
    void layOut();

private:
    bool start(QString *error);
    DocumentInfo readInfo();
    void setMarker(const QString &path);

    const EnginePaths m_paths;
    EngineLibrary m_engine;
    bool m_started = false;
    int m_id = 0;
    std::atomic<int> m_wanted{0};
    QString m_tempDir;
    DocumentInfo m_info;
    QTimer m_layoutTimer;
};
