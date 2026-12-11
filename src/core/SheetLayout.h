// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Where a sheet's columns and rows are, in pixels from its top left corner, and the tiles it is
// drawn in.

#pragma once

#include "PageLayout.h"

class SheetLayout
{
public:
    // sheet: its place in DocumentInfo::sheets. columns, rows: boundaries in mm, from 0
    void set(int sheet, const QVector<double> &columns, const QVector<double> &rows, double pixelsPerMm);

    // Of a sheet that is so many pixels wide
    static int height(const QVector<double> &columns, const QVector<double> &rows, int width);

    bool isEmpty() const { return m_size.isEmpty(); }
    int sheet() const { return m_sheet; }
    QSize size() const { return m_size; }
    double pixelsPerMm() const { return m_scale; }
    int columnCount() const { return qMax(0, m_columns.size() - 1); }
    int rowCount() const { return qMax(0, m_rows.size() - 1); }

    // Where it starts; that of columnCount() is where the last one ends
    double left(int column) const { return m_columns.at(column) * m_scale; }
    double top(int row) const { return m_rows.at(row) * m_scale; }
    // The one there, or the nearest
    int columnAt(double x) const { return indexAt(m_columns, x / m_scale); }
    int rowAt(double y) const { return indexAt(m_rows, y / m_scale); }

    // "A" for 0, "AA" for 26
    static QString columnName(int column);

    // The tiles that are at least partly in the area
    QVector<TileKey> tiles(const QRectF &area) const;
    // Where a tile of this sheet belongs, if it was drawn in another size too
    QRectF tileRect(const TileKey &key) const;
    // Whether a tile is drawn in the size the sheet has here
    bool fits(const TileKey &key) const { return key.page == m_sheet && key.pageSize == m_size; }

private:
    static int indexAt(const QVector<double> &boundaries, double position);

    int m_sheet = -1;
    QVector<double> m_columns;
    QVector<double> m_rows;
    double m_scale = 1; // pixels per mm: what the engine makes of the rounded width, so that all meet
    QSize m_size;
};
