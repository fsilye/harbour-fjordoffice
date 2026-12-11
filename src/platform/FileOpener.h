// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Receives the documents that other apps ask FjordOffice to open (QML: "fileOpener").
//
// harbour-fjordoffice.desktop has the kinds of files (MimeType) and the method to call (X-Maemo-*).
// Sailfish OS calls it over D-Bus, also for a tap on the app's icon, then without files; ExecDBus
// starts the app for that when it isn't running. So there is never a second one.

#pragma once

#include <QObject>
#include <QStringList>

class FileOpener : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.fsilye.fjordoffice")

public:
    explicit FileOpener(QObject *parent = nullptr);

    // Takes the app's name on the session bus; false if that failed
    bool listen();

    // Of a file:// address or a path; empty for anything else
    static QString pathOf(const QString &address);

public slots:
    Q_SCRIPTABLE void openFiles(const QStringList &addresses);

signals:
    // path is empty if only the app was asked for
    void requested(const QString &path);
};
