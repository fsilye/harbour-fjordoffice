// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Frames around the form fields of a PDF that must be filled in and are still empty, over a
// DocumentView: as large as the view and in its place, as SelectionView.

#pragma once

#include "view/DocumentView.h"

#include <QColor>
#include <QPointer>
#include <QQuickItem>

class FieldFrames : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(DocumentView *view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY lineWidthChanged)

public:
    explicit FieldFrames(QQuickItem *parent = nullptr);

    DocumentView *view() const { return m_view; }
    void setView(DocumentView *view);
    QColor color() const { return m_color; }
    void setColor(const QColor &color);
    qreal lineWidth() const { return m_lineWidth; }
    void setLineWidth(qreal width);

signals:
    void viewChanged();
    void colorChanged();
    void lineWidthChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    void onDocumentChanged();

    QPointer<DocumentView> m_view;
    QPointer<DocumentController> m_document;
    QColor m_color = Qt::red;
    qreal m_lineWidth = 2;
};
