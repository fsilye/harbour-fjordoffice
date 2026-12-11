// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The selected text of a document, or its cursor, as the engine reports them; and what the app asks
// the engine to do with them.

#pragma once

#include "DocumentInfo.h"

#include <QMetaType>
#include <QRectF>
#include <QString>
#include <QVector>

// Everything is on a page, as parts of its width and height
struct TextSelection
{
    struct Area
    {
        int page = -1;
        QRectF rect;
    };

    // Where a selection starts or ends, or the cursor: a line as high as the text
    struct Line
    {
        int page = -1;
        QPointF top;
        QPointF bottom;
        bool isValid() const { return page >= 0; }
    };

    QVector<Area> areas; // what is selected; on a line, those that meet are one
    Line start;
    Line end;
    Line cursor; // without a selection, and only while editing
    bool modified = false; // since the document was opened

    bool isEmpty() const { return areas.isEmpty(); }

    // From the engine's state (eoEngine.getState()) and the selection's bounds (boundsScript()),
    // both JSON. The pages are those of info
    void read(const QByteArray &state, const QByteArray &bounds, const DocumentInfo &info, bool editing);
    // JavaScript for the lines where the selection starts and ends
    static const char *boundsScript();
};

inline bool operator==(const TextSelection::Line &a, const TextSelection::Line &b)
{
    return a.page == b.page && a.top == b.top && a.bottom == b.bottom;
}

inline bool operator==(const TextSelection::Area &a, const TextSelection::Area &b)
{
    return a.page == b.page && a.rect == b.rect;
}

inline bool operator==(const TextSelection &a, const TextSelection &b)
{
    return a.areas == b.areas && a.start == b.start && a.end == b.end && a.cursor == b.cursor && a.modified == b.modified;
}

inline bool operator!=(const TextSelection &a, const TextSelection &b) { return !(a == b); }

// Something to do with the text. Places as DocumentView.placeAt(): x a part of the page's width,
// y the page plus a part of its height
struct TextEdit
{
    enum Action {
        Edit, // start editing (on), or stop (off)
        Clear, // the selection
        SelectWords, // those from one place to another: a finger held down and moved
        Select, // from one place to another: a handle moved
        SelectAll,
        PutCursor, // only while editing
        Copy,
        Cut,
        Paste
    };

    Action action = Clear;
    QPointF from;
    QPointF to;
    bool on = false;
    QString text; // to paste, and as the engine's own format if internal isn't empty
    QString internal;

    // Whether a later one of these can take its place before it is done
    bool replaceable() const { return action == SelectWords || action == Select || action == PutCursor; }
    // As JavaScript for the engine, in a document of those pages
    QByteArray script(const QVector<QSizeF> &pages) const;
};

Q_DECLARE_METATYPE(TextSelection)
Q_DECLARE_METATYPE(TextEdit)
