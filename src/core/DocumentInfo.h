// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What the app knows about an open document.

#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QSizeF>
#include <QString>
#include <QStringList>

struct DocumentInfo
{
    enum Kind {
        Unknown,
        Text,
        Spreadsheet,
        Presentation,
        Pdf
    };

    int pageCount = 0;         // sheets that aren't hidden, for a spreadsheet
    QSizeF pageSize;           // the first page's, in mm; empty for a spreadsheet
    bool layoutPending = false; // pages are still being laid out, and pageCount grows

    static Kind kindOf(const QString &fileName);
    // "*.docx" and so on, of every kind
    static QStringList namePatterns();

    // Takes what it needs of the engine's state (eoEngine.getState(), JSON). Returns false, and
    // changes nothing, if that isn't a state.
    bool readState(const QByteArray &json);
};

inline bool operator==(const DocumentInfo &a, const DocumentInfo &b)
{
    return a.pageCount == b.pageCount && a.pageSize == b.pageSize && a.layoutPending == b.layoutPending;
}

inline bool operator!=(const DocumentInfo &a, const DocumentInfo &b)
{
    return !(a == b);
}

Q_DECLARE_METATYPE(DocumentInfo)
