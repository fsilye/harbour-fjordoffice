// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "SheetLayout.h"

#include <algorithm>
#include <cmath>

void SheetLayout::set(int sheet, const QVector<double> &columns, const QVector<double> &rows, double pixelsPerMm)
{
    m_sheet = -1;
    m_columns.clear();
    m_rows.clear();
    m_size = QSize();
    if (columns.size() < 2 || rows.size() < 2 || !(columns.last() > 0) || !(rows.last() > 0) || !(pixelsPerMm > 0))
        return;
    m_sheet = sheet;
    m_columns = columns;
    m_rows = rows;
    const int width = std::max(1, qRound(columns.last() * pixelsPerMm));
    m_scale = width / columns.last();
    m_size = QSize(width, height(columns, rows, width));
}

int SheetLayout::height(const QVector<double> &columns, const QVector<double> &rows, int width)
{
    return std::max(1, int(std::ceil(rows.last() * (width / columns.last()))));
}

int SheetLayout::indexAt(const QVector<double> &boundaries, double position)
{
    const auto after = std::upper_bound(boundaries.begin(), boundaries.end(), position);
    return qBound(0, int(after - boundaries.begin()) - 1, qMax(0, boundaries.size() - 2));
}

QString SheetLayout::columnName(int column)
{
    QString name;
    for (int rest = column + 1; rest > 0; rest = (rest - 1) / 26)
        name.prepend(QLatin1Char(char('A' + (rest - 1) % 26)));
    return name;
}

QVector<TileKey> SheetLayout::tiles(const QRectF &area) const
{
    QVector<TileKey> result;
    const QRectF inside = area & QRectF(QPointF(), QSizeF(m_size));
    if (isEmpty() || inside.isEmpty())
        return result;
    TileKey key;
    key.page = m_sheet;
    key.pageSize = m_size;
    key.edge = TileKey::SheetEdge;
    const int firstColumn = int(inside.left()) / key.edge;
    for (key.row = int(inside.top()) / key.edge; key.row * double(key.edge) < inside.bottom(); ++key.row)
        for (key.column = firstColumn; key.column * double(key.edge) < inside.right(); ++key.column)
            result.append(key);
    return result;
}

QRectF SheetLayout::tileRect(const TileKey &key) const
{
    const QRectF part = key.rect();
    // The same both ways, as the scale
    const double ratio = double(m_size.width()) / key.pageSize.width();
    return QRectF(part.topLeft() * ratio, part.bottomRight() * ratio);
}
