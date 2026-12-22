// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DavXml.h"

#include <QXmlStreamReader>

namespace
{
    const QStringList TextProperties{QStringLiteral("getcontenttype"), QStringLiteral("getlastmodified"),
                                     QStringLiteral("getcontentlength"), QStringLiteral("size"),
                                     QStringLiteral("permissions"), QStringLiteral("getetag")};

    void readElement(QXmlStreamReader &reader, DavResource &resource)
    {
        const QString name = reader.name().toString();
        if (name == QLatin1String("href")) {
            resource.href = reader.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
        } else if (name == QLatin1String("resourcetype")) {
            while (reader.readNextStartElement()) {
                resource.types.append(reader.name().toString());
                reader.skipCurrentElement();
            }
        } else if (TextProperties.contains(name)) {
            resource.texts.insert(name, reader.readElementText(QXmlStreamReader::SkipChildElements).trimmed());
        }
    }
}

// Properties the server doesn't have come in a <propstat> with 404, empty: they are left out
QList<DavResource> DavXml::resources(const QByteArray &xml)
{
    QList<DavResource> found;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement)
            continue;
        if (reader.name() == QLatin1String("response"))
            found.append(DavResource());
        else if (!found.isEmpty())
            readElement(reader, found.last());
    }
    if (reader.hasError() && reader.error() != QXmlStreamReader::PrematureEndOfDocumentError)
        return QList<DavResource>();
    return found;
}
