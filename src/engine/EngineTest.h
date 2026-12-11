// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#pragma once

#include <QObject>
#include <QStringList>
#include <QThread>

// Runs the engine test (libenginetest.so) on a thread of its own and shows its log. The library
// is loaded only when the test starts, so that the app can show what is missing on this phone.
class EngineTest : public QThread
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(QString log READ log NOTIFY changed)
    Q_PROPERTY(QStringList pictures READ pictures NOTIFY changed)
    Q_PROPERTY(QString savedTo READ savedTo NOTIFY changed)

public:
    enum State {
        Ready,
        Running,
        Done,
        Crashed // the last time; the test can be run again
    };
    Q_ENUM(State)

    explicit EngineTest(QObject *parent = nullptr);

    State state() const { return m_state; }
    QString log() const { return m_log; }
    QStringList pictures() const { return m_pictures; }
    QString savedTo() const { return m_savedTo; }

    // jitless: V8 makes no machine code. The engine starts once per process, so only once.
    Q_INVOKABLE void startTest(bool jitless);
    Q_INVOKABLE void copyLog() const;

signals:
    void changed();

protected:
    void run() override;

private slots:
    void addLine(const QString &line);
    void finish();

private:
    static void onLine(const char *line, void *self);
    QString saveResults() const;

    const QString m_workDir;
    State m_state = Ready;
    bool m_jitless = false;
    QString m_log;
    QStringList m_pictures;
    QString m_savedTo;
};
