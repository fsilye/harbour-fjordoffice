// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What the app knows about an open document.

#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVector>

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
    QVector<QSizeF> pages;     // the size of each page or slide, in mm; none for a spreadsheet
    bool layoutPending = false; // pages are still being laid out, and pageCount grows

    static Kind kindOf(const QString &fileName);
    // "*.docx" and so on, of every kind
    static QStringList namePatterns();

    // From a JSON list of widths and heights
    void readPages(const QByteArray &json);
    // Takes what it needs of the engine's state (eoEngine.getState(), JSON). Returns false, and
    // changes nothing, if that isn't a state. changedPages, if given: adds those to draw again.
    bool readState(const QByteArray &json, QVector<int> *changedPages = nullptr);
};

inline bool operator==(const DocumentInfo &a, const DocumentInfo &b)
{
    return a.pageCount == b.pageCount && a.pages == b.pages && a.layoutPending == b.layoutPending;
}

inline bool operator!=(const DocumentInfo &a, const DocumentInfo &b)
{
    return !(a == b);
}

Q_DECLARE_METATYPE(DocumentInfo)
