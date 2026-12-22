// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "SelectionView.h"

#include <QSGSimpleRectNode>

SelectionView::SelectionView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void SelectionView::setView(DocumentView *view)
{
    if (view == m_view)
        return;
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    m_view = view;
    if (view) {
        connect(view, &DocumentView::laidOut, this, &SelectionView::place);
        connect(view, &DocumentView::visibleAreaChanged, this, &QQuickItem::update);
        connect(view, &DocumentView::documentChanged, this, &SelectionView::onDocumentChanged);
    }
    onDocumentChanged();
    emit viewChanged();
}

void SelectionView::setColor(const QColor &color)
{
    if (color == m_color)
        return;
    m_color = color;
    update();
    emit colorChanged();
}

void SelectionView::onDocumentChanged()
{
    DocumentController *document = m_view ? m_view->document() : nullptr;
    if (document == m_document)
        return;
    if (m_document)
        disconnect(m_document, nullptr, this, nullptr);
    m_document = document;
    if (document)
        connect(document, &DocumentController::selectionChanged, this, &SelectionView::place);
    place();
}

SelectionView::Line SelectionView::lineOf(const TextSelection::Line &line) const
{
    Line result;
    const QRectF page = line.isValid() && m_view ? m_view->pageRect(line.page) : QRectF();
    if (page.isEmpty())
        return result;
    const auto point = [&page](const QPointF &part) {
        return QPointF(page.x() + part.x() * page.width(), page.y() + part.y() * page.height());
    };
    result.valid = true;
    result.top = point(line.top);
    result.bottom = point(line.bottom);
    return result;
}

QRectF SelectionView::rectOf(const TextSelection::Area &area) const
{
    const QRectF page = m_view ? m_view->pageRect(area.page) : QRectF();
    if (page.isEmpty())
        return QRectF();
    return QRectF(page.x() + area.rect.x() * page.width(), page.y() + area.rect.y() * page.height(),
                  area.rect.width() * page.width(), area.rect.height() * page.height());
}

// The selection or the pages have changed
void SelectionView::place()
{
    const TextSelection none;
    const TextSelection &selection = m_document ? m_document->selection() : none;
    m_start = lineOf(selection.start);
    m_end = lineOf(selection.end);
    m_cursor = lineOf(selection.cursor);
    m_drawing = QRectF();
    m_canMove = m_canResize = false;
    const QRectF page = !selection.drawings.isEmpty() && m_view ? m_view->pageRect(selection.drawings.first().page) : QRectF();
    if (!page.isEmpty()) {
        const TextSelection::Drawing &drawing = selection.drawings.first();
        // Turned, it is the rectangle around it
        qreal left = 1e9, top = 1e9, right = -1e9, bottom = -1e9;
        for (const QPointF &part : drawing.corners) {
            const QPointF point(page.x() + part.x() * page.width(), page.y() + part.y() * page.height());
            left = qMin(left, point.x());
            top = qMin(top, point.y());
            right = qMax(right, point.x());
            bottom = qMax(bottom, point.y());
        }
        if (right > left && bottom > top) {
            m_drawing = QRectF(left, top, right - left, bottom - top);
            m_canMove = drawing.canMove;
            m_canResize = drawing.canResize;
        }
    }
    update();
    emit linesChanged();
}

// Only what is near the screen: everything may be selected, in a long document
QSGNode *SelectionView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGNode *node = oldNode ? oldNode : new QSGNode;
    QVector<QRectF> rects;
    if (m_document && m_view) {
        const QRectF visible = m_view->visibleArea();
        const QRectF near = visible.adjusted(0, -visible.height(), 0, visible.height());
        for (const TextSelection::Area &area : m_document->selection().areas) {
            const QRectF rect = rectOf(area);
            if (rect.intersects(near))
                rects.append(rect);
        }
    }
    while (node->childCount() > rects.size())
        delete node->lastChild();
    while (node->childCount() < rects.size())
        node->appendChildNode(new QSGSimpleRectNode(QRectF(), m_color));
    QSGNode *child = node->firstChild();
    for (const QRectF &rect : rects) {
        QSGSimpleRectNode *one = static_cast<QSGSimpleRectNode *>(child);
        if (one->rect() != rect)
            one->setRect(rect);
        if (one->color() != m_color)
            one->setColor(m_color);
        child = child->nextSibling();
    }
    return node;
}
