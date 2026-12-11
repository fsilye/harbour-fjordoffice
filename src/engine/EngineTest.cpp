// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "EngineTest.h"

#include "engine_test.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QUrl>

#include <dlfcn.h>

namespace
{
    const char InstallDir[] = "/usr/share/harbour-fjordoffice";
    const uint StackSize = 16 * 1024 * 1024; // layout and JavaScript recurse deeply

    QString readText(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }
}

EngineTest::EngineTest(QObject *parent)
    : QThread(parent)
    , m_workDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                + QStringLiteral("/engine-test"))
{
    setStackSize(StackSize);
    connect(this, &QThread::finished, this, &EngineTest::finish);

    // A log without a result is from a run that took the app down
    const QString last = readText(m_workDir + QStringLiteral("/test.log"));
    if (!last.isEmpty() && !last.contains(QStringLiteral("\nResult: "))) {
        m_state = Crashed;
        m_log = last + QStringLiteral("\n--- engine output ---\n")
                + readText(m_workDir + QStringLiteral("/engine-output.log")).right(4000);
        m_savedTo = saveResults();
        QFile::remove(m_workDir + QStringLiteral("/test.log")); // told once, not at every start
    }
}

void EngineTest::startTest(bool jitless)
{
    if (m_state != Ready && m_state != Crashed)
        return;
    m_state = Running;
    m_jitless = jitless;
    m_log.clear();
    m_savedTo.clear();
    emit changed();
    start();
}

void EngineTest::copyLog() const
{
    QGuiApplication::clipboard()->setText(m_log);
}

void EngineTest::run()
{
    const QByteArray library = QByteArray(InstallDir) + "/lib/libenginetest.so";
    void *handle = dlopen(library.constData(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        onLine("FAILED: the engine can't be loaded", this);
        onLine(dlerror(), this);
        return;
    }
    const auto runTest = reinterpret_cast<decltype(&engine_test_run)>(dlsym(handle, "engine_test_run"));
    if (!runTest) {
        onLine(dlerror(), this);
        return;
    }
    runTest(InstallDir, QFile::encodeName(m_workDir).constData(), m_jitless, onLine, this);
}

void EngineTest::onLine(const char *line, void *self)
{
    QMetaObject::invokeMethod(static_cast<EngineTest *>(self), "addLine", Qt::QueuedConnection,
                              Q_ARG(QString, QString::fromUtf8(line)));
}

void EngineTest::addLine(const QString &line)
{
    m_log += line + QLatin1Char('\n');
    emit changed();
}

void EngineTest::finish()
{
    m_state = Done;
    const QDir results(m_workDir + QStringLiteral("/results"));
    for (const QString &name : results.entryList(QStringList(QStringLiteral("*.png")), QDir::Files, QDir::Time | QDir::Reversed))
        m_pictures += QUrl::fromLocalFile(results.filePath(name)).toString();
    m_savedTo = saveResults();
    emit changed();
}

// Copies the log and the results to Documents, where the file manager can share them
QString EngineTest::saveResults() const
{
    const QString name = QStringLiteral("/engine-test-")
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QDir target(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + name);
    if (!target.mkpath(QStringLiteral(".")))
        return QString();
    QFile log(target.filePath(QStringLiteral("log.txt")));
    if (!log.open(QIODevice::WriteOnly) || log.write(m_log.toUtf8()) < 0)
        return QString();
    QFile::copy(m_workDir + QStringLiteral("/engine-output.log"), target.filePath(QStringLiteral("engine-output.txt")));
    const QDir results(m_workDir + QStringLiteral("/results"));
    for (const QString &file : results.entryList(QDir::Files))
        QFile::copy(results.filePath(file), target.filePath(file));
    return target.path();
}
