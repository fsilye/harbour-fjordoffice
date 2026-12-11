// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "PageLayout.h"

#include <algorithm>

void PageLayout::set(const QVector<QSizeF> &sizes, int width, int spacing)
{
    const double A4 = 297.0 / 210.0;
    m_pages.clear();
    m_height = 0;
    if (width <= 0)
        return;
    m_pages.reserve(sizes.size());
    for (const QSizeF &size : sizes) {
        const double ratio = size.width() > 0 && size.height() > 0 ? size.height() / size.width() : A4;
        const int height = std::max(1, qRound(width * ratio));
        if (!m_pages.isEmpty())
            m_height += spacing;
        m_pages.append(QRect(0, m_height, width, height));
        m_height += height;
    }
}

int PageLayout::pageAt(double y) const
{
    if (m_pages.isEmpty())
        return -1;
    const auto after = std::upper_bound(m_pages.begin(), m_pages.end(), y,
                                        [](double y, const QRect &page) { return y < page.y(); });
    return std::max(0, int(after - m_pages.begin()) - 1);
}

PageLayout::Place PageLayout::placeAt(double y) const
{
    Place place;
    if (m_pages.isEmpty())
        return place;
    place.page = pageAt(y);
    const QRect &page = m_pages.at(place.page);
    place.part = (y - page.y()) / page.height();
    return place;
}

double PageLayout::position(const Place &place) const
{
    if (m_pages.isEmpty())
        return 0;
    const QRect &page = m_pages.at(qBound(0, place.page, m_pages.size() - 1));
    return page.y() + place.part * page.height();
}

QRectF PageLayout::tileRect(const TileKey &key) const
{
    const QRect &page = m_pages.at(key.page);
    const QRect part = key.rect();
    const double x = double(page.width()) / key.pageSize.width();
    const double y = double(page.height()) / key.pageSize.height();
    // Both corners in the same way, so that neighbours meet exactly
    return QRectF(QPointF(page.x() + part.x() * x, page.y() + part.y() * y),
                  QPointF(page.x() + (part.x() + part.width()) * x, page.y() + (part.y() + part.height()) * y));
}

QVector<TileKey> PageLayout::tiles(const QRectF &area, const PageLayout &drawn) const
{
    QVector<TileKey> result;
    if (m_pages.isEmpty() || area.isEmpty())
        return result;
    for (int index = pageAt(area.top()); index < m_pages.size() && m_pages.at(index).y() < area.bottom(); ++index) {
        TileKey key;
        key.page = index;
        key.pageSize = drawn.m_pages.at(index).size();
        for (key.row = 0; key.row * TileKey::Edge < key.pageSize.height(); ++key.row) {
            for (key.column = 0; key.column * TileKey::Edge < key.pageSize.width(); ++key.column)
                if (tileRect(key).intersects(area))
                    result.append(key);
            key.column = 0;
        }
    }
    return result;
}
