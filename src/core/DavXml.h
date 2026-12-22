// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The answers of a WebDAV PROPFIND (multistatus), as Nextcloud gives them for a folder.

#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

struct DavResource
{
    QString href; // as the server wrote it, percent-encoded
    QHash<QString, QString> texts; // getcontenttype, getlastmodified, getcontentlength, size, permissions, getetag
    QStringList types; // resourcetype: "collection" for a folder
};

namespace DavXml
{
    QList<DavResource> resources(const QByteArray &xml);
}
