// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "FieldFrames.h"

#include <QSGSimpleRectNode>

FieldFrames::FieldFrames(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void FieldFrames::setView(DocumentView *view)
{
    if (view == m_view)
        return;
    if (m_view)
        disconnect(m_view, nullptr, this, nullptr);
    m_view = view;
    if (view) {
        connect(view, &DocumentView::laidOut, this, &QQuickItem::update);
        connect(view, &DocumentView::visibleAreaChanged, this, &QQuickItem::update);
        connect(view, &DocumentView::documentChanged, this, &FieldFrames::onDocumentChanged);
    }
    onDocumentChanged();
    emit viewChanged();
}

void FieldFrames::setColor(const QColor &color)
{
    if (color == m_color)
        return;
    m_color = color;
    update();
    emit colorChanged();
}

void FieldFrames::setLineWidth(qreal width)
{
    if (qFuzzyCompare(width, m_lineWidth))
        return;
    m_lineWidth = width;
    update();
    emit lineWidthChanged();
}

void FieldFrames::onDocumentChanged()
{
    DocumentController *document = m_view ? m_view->document() : nullptr;
    if (document == m_document)
        return;
    if (m_document)
        disconnect(m_document, nullptr, this, nullptr);
    m_document = document;
    if (document)
        connect(document, &DocumentController::changed, this, &QQuickItem::update);
    update();
}

// Four lines for each, only near the screen
QSGNode *FieldFrames::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGNode *node = oldNode ? oldNode : new QSGNode;
    QVector<QRectF> lines;
    if (m_document && m_view && m_document->pdfEditor()) {
        const QRectF visible = m_view->visibleArea();
        const QRectF near = visible.adjusted(0, -visible.height(), 0, visible.height());
        const qreal w = m_lineWidth;
        for (const DocumentInfo::Field &field : m_document->info().emptyRequired()) {
            const QRectF page = m_view->pageRect(field.page);
            if (page.isEmpty())
                continue;
            const QRectF rect(page.x() + field.area.x() * page.width(), page.y() + field.area.y() * page.height(),
                              field.area.width() * page.width(), field.area.height() * page.height());
            const QRectF frame = rect.adjusted(-w, -w, w, w);
            if (!frame.intersects(near))
                continue;
            lines << QRectF(frame.left(), frame.top(), frame.width(), w) << QRectF(frame.left(), frame.bottom() - w, frame.width(), w)
                  << QRectF(frame.left(), frame.top() + w, w, frame.height() - 2 * w)
                  << QRectF(frame.right() - w, frame.top() + w, w, frame.height() - 2 * w);
        }
    }
    while (node->childCount() > lines.size())
        delete node->lastChild();
    while (node->childCount() < lines.size())
        node->appendChildNode(new QSGSimpleRectNode(QRectF(), m_color));
    QSGNode *child = node->firstChild();
    for (const QRectF &line : lines) {
        QSGSimpleRectNode *one = static_cast<QSGSimpleRectNode *>(child);
        if (one->rect() != line)
            one->setRect(line);
        if (one->color() != m_color)
            one->setColor(m_color);
        child = child->nextSibling();
    }
    return node;
}
