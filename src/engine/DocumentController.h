// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The open document, for QML (context property "openDocument"). The engine works on its own thread;
// this only asks and tells, so it never waits for it.

#pragma once

#include "EngineWorker.h"

#include <QElapsedTimer>
#include <QObject>
#include <QThread>

class DocumentController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(Error error READ error NOTIFY changed)
    Q_PROPERTY(Kind kind READ kind NOTIFY changed)
    Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
    Q_PROPERTY(QSizeF pageSize READ pageSize NOTIFY changed)
    Q_PROPERTY(bool layoutPending READ layoutPending NOTIFY changed)
    Q_PROPERTY(int openingTime READ openingTime NOTIFY changed)
    Q_PROPERTY(int layoutTime READ layoutTime NOTIFY changed)

public:
    enum State {
        Closed,
        Starting, // the engine, for the first document
        Opening,
        Ready,
        Failed
    };
    Q_ENUM(State)

    enum Error {
        NoError,
        CannotOpen,
        NeedsPassword
    };
    Q_ENUM(Error)

    enum Kind {
        Unknown = DocumentInfo::Unknown,
        Text = DocumentInfo::Text,
        Spreadsheet = DocumentInfo::Spreadsheet,
        Presentation = DocumentInfo::Presentation,
        Pdf = DocumentInfo::Pdf
    };
    Q_ENUM(Kind)

    explicit DocumentController(const EnginePaths &paths, QObject *parent = nullptr);
    ~DocumentController() override;

    State state() const { return m_state; }
    Error error() const { return m_error; }
    Kind kind() const { return m_kind; }
    QString fileName() const { return m_fileName; }
    int pageCount() const { return m_info.pageCount; }
    QSizeF pageSize() const { return m_info.pageSize; }
    bool layoutPending() const { return m_info.layoutPending; }
    // In ms: until the first pages were there, and until all were; 0 before that
    int openingTime() const { return m_openingTime; }
    int layoutTime() const { return m_layoutTime; }

    // Opens a file instead of the one that is open. Returns a number for close().
    Q_INVOKABLE int open(const QString &path);
    // Closes that document, also while it is being opened; nothing if another is open by now
    Q_INVOKABLE void close(int id);

    // Stops the engine's thread. Returns false if it is still busy after timeoutMs: a document
    // being opened can't be interrupted. The process must then end with _exit().
    bool stop(int timeoutMs);

signals:
    void changed();

private slots:
    void onOpening(int id);
    void onOpened(int id, const DocumentInfo &info);
    void onChanged(int id, const DocumentInfo &info);
    void onFailed(int id, int code, const QString &details);

private:
    void reset(State state);
    void setInfo(const DocumentInfo &info);

    QThread m_thread;
    EngineWorker *m_worker;
    bool m_engineStarted = false;
    int m_lastId = 0;
    int m_id = 0; // 0: none
    State m_state = Closed;
    Error m_error = NoError;
    Kind m_kind = Unknown;
    QString m_fileName;
    DocumentInfo m_info;
    QElapsedTimer m_time;
    int m_openingTime = 0;
    int m_layoutTime = 0;
};
