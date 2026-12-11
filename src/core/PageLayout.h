// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Where a document's pages are below each other, in pixels, and the tiles they are drawn in.

#pragma once

#include <QHash>
#include <QMetaType>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QVector>

// A part of a page or sheet drawn at a size. All it takes to draw it, so one of another size is another tile.
struct TileKey
{
    int page = -1; // or the sheet, as in DocumentInfo::sheets
    QSize pageSize; // of the whole page, in pixels
    int column = 0;
    int row = 0;

    // The engine takes nearly as long for a part of a page as for all of it, so tiles are large: a
    // page as wide as the phone is one tile. What limits them is copying them to the graphics chip
    static const int Edge = 1536;
    // A sheet takes as long as it has cells in the tile, so small ones are there sooner
    static const int SheetEdge = 512;
    int edge = Edge;

    // In the page's pixels; the last column and row are smaller
    QRect rect() const
    {
        const QPoint corner(column * edge, row * edge);
        return QRect(corner, QSize(edge, edge)).intersected(QRect(QPoint(), pageSize));
    }
};

inline bool operator==(const TileKey &a, const TileKey &b)
{
    return a.page == b.page && a.pageSize == b.pageSize && a.edge == b.edge && a.column == b.column && a.row == b.row;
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

    // The tiles that are at least partly in the area, downwards. Their pages are as large as in
    // drawn, the same document with another width: such tiles are stretched to the pages here
    QVector<TileKey> tiles(const QRectF &area, const PageLayout &drawn) const;
    QVector<TileKey> tiles(const QRectF &area) const { return tiles(area, *this); }
    // Where a tile of any size belongs
    QRectF tileRect(const TileKey &key) const;
    // Whether a tile is drawn in the size the pages have here
    bool fits(const TileKey &key) const
    {
        return key.page >= 0 && key.page < m_pages.size() && key.pageSize == m_pages.at(key.page).size();
    }

private:
    QVector<QRect> m_pages;
    int m_height = 0;
};
