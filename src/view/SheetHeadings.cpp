// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "SheetHeadings.h"

#include <QFontMetricsF>
#include <QPainter>

namespace
{
    // The engine draws the cells' lines a little inside them: where, and how wide, in mm
    const double LineInside = 0.2;
    const double LineWidth = 0.25;
}

SheetHeadings::SheetHeadings(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
}

void SheetHeadings::setView(SheetView *view)
{
    if (view == m_view)
        return;
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    m_view = view;
    if (view) {
        connect(view, &SheetView::scrolled, this, &SheetHeadings::follow);
        connect(view, &SheetView::laidOut, this, &SheetHeadings::follow);
        connect(view, &QQuickItem::widthChanged, this, &SheetHeadings::follow);
        connect(view, &QQuickItem::heightChanged, this, &SheetHeadings::follow);
    }
    update();
    emit changed();
}

void SheetHeadings::paint(QPainter *painter)
{
    if (!m_view || m_view->layout().isEmpty())
        return;
    const bool across = m_orientation == Qt::Horizontal;
    const SheetLayout &layout = m_view->layout();
    QFont font = m_font;
    // Low rows, zoomed out: smaller numbers. The mean, so that all are alike
    const double low = double(layout.size().height()) / layout.rowCount();
    font.setPixelSize(qMax(1, qMin(QFontInfo(m_font).pixelSize(), int(low * 0.8))));
    painter->setFont(font);
    const double frozen = across ? m_view->frozenSize().width() : m_view->frozenSize().height();
    const double scroll = across ? m_view->contentX() : m_view->contentY();
    const double length = across ? width() : height();
    paintRange(painter, frozen, length, scroll);
    if (frozen > 0)
        paintRange(painter, 0, frozen, 0);
}

// Those that are between from and to in the item, with the sheet scrolled by offset
void SheetHeadings::paintRange(QPainter *painter, double from, double to, double offset) const
{
    const bool across = m_orientation == Qt::Horizontal;
    const SheetLayout &layout = m_view->layout();
    const int count = across ? layout.columnCount() : layout.rowCount();
    const double depth = across ? height() : width();
    const int lineWidth = qMax(1, qRound(LineWidth * layout.pixelsPerMm()));
    const double textHeight = QFontMetricsF(painter->font()).height();
    painter->save();
    painter->setClipRect(across ? QRectF(from, 0, to - from, depth) : QRectF(0, from, depth, to - from));
    for (int i = across ? layout.columnAt(from + offset) : layout.rowAt(from + offset); i < count; ++i) {
        const double start = (across ? layout.left(i) : layout.top(i)) - offset;
        const double end = (across ? layout.left(i + 1) : layout.top(i + 1)) - offset;
        if (start >= to)
            break;
        if (end - start < 1) // hidden
            continue;
        // On whole pixels: the painter's lines would be blurred, and the letters tremble
        const double line = qRound(end - LineInside * layout.pixelsPerMm() - lineWidth / 2.0);
        painter->fillRect(across ? QRectF(line, 0, lineWidth, depth) : QRectF(0, line, depth, lineWidth), m_lineColor);
        const QRectF rect = across ? QRectF(qRound(start), 0, line - qRound(start), depth)
                                   : QRectF(0, qRound(start), depth, line - qRound(start));
        const QString text = across ? SheetLayout::columnName(i) : QString::number(i + 1);
        painter->setPen(m_color);
        if (across ? painter->fontMetrics().width(text) < rect.width() : textHeight * 0.75 < rect.height())
            painter->drawText(rect, Qt::AlignCenter | Qt::TextDontClip, text);
    }
    painter->restore();
}
