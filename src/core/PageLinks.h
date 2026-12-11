// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The links on a page of a PDF, XPS or DjVu file.

#pragma once

#include "DocumentInfo.h"

#include <QMetaType>
#include <QRectF>

struct PageLink
{
    QRectF area;       // on the page, as parts of its width and height
    QString address;   // on the web; empty: it leads to a place in the file
    double place = -1; // as DocumentInfo::Entry::place

    bool isValid() const { return !address.isEmpty() || place >= 0; }
};

namespace PageLinks
{
    // From fo_links() (engine_api.h); those that lead nowhere are left out
    QVector<PageLink> read(const QByteArray &lines, int page, const DocumentInfo &info);

    // The one at a point, or else the nearest within reach: these are small for a finger.
    // point: parts of the page's width and height; reach: a part of its width
    PageLink at(const QVector<PageLink> &links, const QPointF &point, double reach, const QSizeF &pageSize);

    // What the app opens outside: web and mail addresses, and those without "http://".
    // Empty for everything else
    QString address(const QString &text);
}

Q_DECLARE_METATYPE(PageLink)
