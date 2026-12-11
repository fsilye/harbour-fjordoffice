// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Where a document's pages are below each other, in pixels, and the tiles they are drawn in.

#pragma once

#include <QHash>
#include <QMetaType>
#include <QRect>
#include <QSize>
#include <QSizeF>
#include <QVector>

// A part of a page drawn at a size. All it takes to draw it, so one of another size is another tile.
struct TileKey
{
    int page = -1;
    QSize pageSize; // of the whole page, in pixels
    int column = 0;
    int row = 0;

    // The engine takes nearly as long for a part of a page as for all of it, so tiles are large: a
    // page as wide as the phone is one tile. What limits them is copying them to the graphics chip
    static const int Edge = 1536;

    // In the page's pixels; the last column and row are smaller
    QRect rect() const
    {
        const QPoint corner(column * Edge, row * Edge);
        return QRect(corner, QSize(Edge, Edge)).intersected(QRect(QPoint(), pageSize));
    }
};

inline bool operator==(const TileKey &a, const TileKey &b)
{
    return a.page == b.page && a.pageSize == b.pageSize && a.column == b.column && a.row == b.row;
}

inline bool operator!=(const TileKey &a, const TileKey &b) { return !(a == b); }

inline uint qHash(const TileKey &key, uint seed = 0)
{
    return qHash((quint64(uint(key.page)) << 32) | (uint(key.row) << 16) | uint(key.column), seed)
            ^ uint(key.pageSize.width()) ^ (uint(key.pageSize.height()) << 16);
}

Q_DECLARE_METATYPE(TileKey)

class PageLayout
{
public:
    // A place in the document that stays the same when the pages get another size
    struct Place
    {
        int page = 0;
        double part = 0; // from the page's top, of its height
    };

    // sizes: of the pages, in any unit. Each page is made as wide as width, with spacing between them
    void set(const QVector<QSizeF> &sizes, int width, int spacing);

    int pageCount() const { return m_pages.size(); }
    int height() const { return m_height; }
    QRect page(int index) const { return m_pages.at(index); }

    // The page there or, between pages, the one above; -1 if there are none
    int pageAt(double y) const;
    Place placeAt(double y) const;
    double position(const Place &place) const;

    // The tiles between top and bottom, downwards
    QVector<TileKey> tiles(double top, double bottom) const;
    QRect tileRect(const TileKey &key) const { return key.rect().translated(m_pages.at(key.page).topLeft()); }

private:
    QVector<QRect> m_pages;
    int m_height = 0;
};
