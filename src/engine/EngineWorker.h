// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Owns the engine, on EngineThread's thread: opens one document at a time and lays out its pages.

#pragma once

#include "EngineLibrary.h"
#include "core/DocumentInfo.h"

#include <QObject>
#include <QTimer>

struct EnginePaths
{
    QString install; // has lib/ and runtime/
    QString data;    // the app's own, for the runtime folder
    QString cache;   // for the open document's temporary files
    QString buildId; // another one renews the runtime folder
};

class EngineWorker : public QObject
{
    Q_OBJECT

public:
    explicit EngineWorker(const EnginePaths &paths);
    ~EngineWorker() override; // closes the document; on the thread, too

public slots:
    // id names the request in the signals
    void open(int id, const QString &path);
    void close();

signals:
    void opening(int id);   // the engine has started
    void opened(int id, const DocumentInfo &info);
    void changed(int id, const DocumentInfo &info);
    // code: FO_ERROR, or x2t's. details are for the log
    void failed(int id, int code, const QString &details);

private slots:
    void layOut();

private:
    bool start(QString *error);
    DocumentInfo readInfo();
    void removeTemporaryFiles();

    const EnginePaths m_paths;
    EngineLibrary m_engine;
    bool m_started = false;
    int m_id = 0;
    QString m_tempDir;
    DocumentInfo m_info;
    QTimer m_layoutTimer;
};
