// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "FileOpener.h"

#include <QDBusConnection>
#include <QDBusError>
#include <QDebug>
#include <QDir>
#include <QUrl>

namespace
{
    // Sailjail lets the app have only <OrganizationName>.<ApplicationName>
    const char ServiceName[] = "io.github.fsilye.harbour-fjordoffice";
    const char ObjectPath[] = "/";
}

FileOpener::FileOpener(QObject *parent)
    : QObject(parent)
{
}

bool FileOpener::listen()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    // The object first: a call may be waiting for the name
    if (bus.registerObject(QString::fromLatin1(ObjectPath), this, QDBusConnection::ExportScriptableSlots)
            && bus.registerService(QString::fromLatin1(ServiceName)))
        return true;
    qWarning() << "Other apps can't open documents here:" << bus.lastError().message();
    return false;
}

QString FileOpener::pathOf(const QString &address)
{
    if (QDir::isAbsolutePath(address))
        return QDir::cleanPath(address);
    const QUrl url(address);
    return url.isLocalFile() ? QDir::cleanPath(url.toLocalFile()) : QString();
}

void FileOpener::openFiles(const QStringList &addresses)
{
    // One document at a time
    emit requested(addresses.isEmpty() ? QString() : pathOf(addresses.first()));
}
