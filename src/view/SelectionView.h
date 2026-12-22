// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The selected text over a DocumentView, as large as the view and in its place; and where the
// selection starts and ends and the cursor is, for the handles and the cursor in QML. Lines go
// from top to bottom, in the view's coordinates. A selected picture has a frame, which a finger can
// move or, at its corner, make larger or smaller.

#pragma once

#include "view/DocumentView.h"

#include <QPointer>
#include <QQuickItem>

class SelectionView : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(DocumentView *view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool hasStart READ hasStart NOTIFY linesChanged)
    Q_PROPERTY(QPointF startTop READ startTop NOTIFY linesChanged)
    Q_PROPERTY(QPointF startBottom READ startBottom NOTIFY linesChanged)
    Q_PROPERTY(bool hasEnd READ hasEnd NOTIFY linesChanged)
    Q_PROPERTY(QPointF endTop READ endTop NOTIFY linesChanged)
    Q_PROPERTY(QPointF endBottom READ endBottom NOTIFY linesChanged)
    Q_PROPERTY(bool hasCursor READ hasCursor NOTIFY linesChanged)
    Q_PROPERTY(QPointF cursorTop READ cursorTop NOTIFY linesChanged)
    Q_PROPERTY(QPointF cursorBottom READ cursorBottom NOTIFY linesChanged)
    Q_PROPERTY(bool hasDrawing READ hasDrawing NOTIFY linesChanged)
    Q_PROPERTY(QRectF drawing READ drawing NOTIFY linesChanged)
    Q_PROPERTY(bool canMoveDrawing READ canMoveDrawing NOTIFY linesChanged)
    Q_PROPERTY(bool canResizeDrawing READ canResizeDrawing NOTIFY linesChanged)

public:
    explicit SelectionView(QQuickItem *parent = nullptr);

    DocumentView *view() const { return m_view; }
    void setView(DocumentView *view);
    QColor color() const { return m_color; }
    void setColor(const QColor &color);

    bool hasStart() const { return m_start.valid; }
    QPointF startTop() const { return m_start.top; }
    QPointF startBottom() const { return m_start.bottom; }
    bool hasEnd() const { return m_end.valid; }
    QPointF endTop() const { return m_end.top; }
    QPointF endBottom() const { return m_end.bottom; }
    bool hasCursor() const { return m_cursor.valid; }
    QPointF cursorTop() const { return m_cursor.top; }
    QPointF cursorBottom() const { return m_cursor.bottom; }
    bool hasDrawing() const { return !m_drawing.isEmpty(); }
    QRectF drawing() const { return m_drawing; }
    bool canMoveDrawing() const { return m_canMove; }
    bool canResizeDrawing() const { return m_canResize; }

signals:
    void viewChanged();
    void colorChanged();
    void linesChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Line
    {
        bool valid = false;
        QPointF top;
        QPointF bottom;
    };

    void onDocumentChanged();
    void place();
    Line lineOf(const TextSelection::Line &line) const;
    QRectF rectOf(const TextSelection::Area &area) const;

    QPointer<DocumentView> m_view;
    QPointer<DocumentController> m_document;
    QColor m_color = QColor(0, 0, 255, 80);
    Line m_start;
    Line m_end;
    Line m_cursor;
    QRectF m_drawing; // around the first selected one
    bool m_canMove = false;
    bool m_canResize = false;
};
