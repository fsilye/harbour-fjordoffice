// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Shows the cells of the open spreadsheet's sheet that fit in the item. A sheet can be a hundred
// thousand pixels high and more, where the graphics chip's numbers get coarse; so the item isn't
// as large as the sheet, as DocumentView is, but lies over a Flickable and gets its place from it
// (contentX, contentY). Frozen rows and columns stay at the top and the left. Scrolling and zooming
// never wait: tiles of another size are stretched until the sharp ones are there.

#pragma once

#include "core/SheetLayout.h"
#include "engine/DocumentController.h"

#include <QHash>
#include <QSet>
#include <QImage>
#include <QPointer>
#include <QQuickItem>

class SheetView : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(DocumentController *document READ document WRITE setDocument NOTIFY documentChanged)
    // At zoom 1, in pixels per mm
    Q_PROPERTY(qreal pixelsPerMm READ pixelsPerMm WRITE setPixelsPerMm NOTIFY pixelsPerMmChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(bool zooming READ zooming WRITE setZooming NOTIFY zoomingChanged)
    // How far the sheet is scrolled
    Q_PROPERTY(qreal contentX READ contentX WRITE setContentX NOTIFY scrolled)
    Q_PROPERTY(qreal contentY READ contentY WRITE setContentY NOTIFY scrolled)
    // The sheet that is shown, a place in DocumentController::sheetNames; -1: none
    Q_PROPERTY(int sheet READ sheet NOTIFY laidOut)
    Q_PROPERTY(int sheetWidth READ sheetWidth NOTIFY laidOut)
    Q_PROPERTY(int sheetHeight READ sheetHeight NOTIFY laidOut)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY laidOut)

public:
    explicit SheetView(QQuickItem *parent = nullptr);

    DocumentController *document() const { return m_document; }
    void setDocument(DocumentController *document);
    qreal pixelsPerMm() const { return m_pixelsPerMm; }
    void setPixelsPerMm(qreal pixels);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);
    // While the zoom keeps changing nothing is drawn for it
    bool zooming() const { return m_zooming; }
    void setZooming(bool zooming);
    qreal contentX() const { return m_scroll.x(); }
    void setContentX(qreal x) { scrollTo(QPointF(x, m_scroll.y())); }
    qreal contentY() const { return m_scroll.y(); }
    void setContentY(qreal y) { scrollTo(QPointF(m_scroll.x(), y)); }
    int sheet() const { return m_layout.sheet(); }
    int sheetWidth() const { return m_layout.size().width(); }
    int sheetHeight() const { return m_layout.size().height(); }
    int rowCount() const { return m_layout.rowCount(); }

    // A place in the sheet that stays the same at any zoom, as parts of its width and height. And
    // where such a place is now, in the sheet's pixels.
    Q_INVOKABLE QPointF placeAt(qreal x, qreal y) const;
    Q_INVOKABLE QPointF pointOf(const QPointF &place) const;
    // The cell at a point of the sheet, in its pixels, as (column, row) from 0; the nearest one
    // beside the cells. And where the cells from (c1, r1) to (c2, r2) are, in the sheet's pixels; an
    // empty rectangle for those beyond the cells it has
    Q_INVOKABLE QPoint cellAt(qreal x, qreal y) const;
    Q_INVOKABLE QRectF cellsRect(int c1, int r1, int c2, int r2) const;
    // The same in the item as it is now: scrolled, with the frozen rows and columns in place
    Q_INVOKABLE QPoint cellOn(qreal x, qreal y) const;
    Q_INVOKABLE QRectF cellsOn(int c1, int r1, int c2, int r2) const;

    const SheetLayout &layout() const { return m_layout; }
    // What stays in place, in pixels. None if it would leave too little of the item for the rest
    QSizeF frozenSize() const;
    // Everything in the item has come, in the size it is shown in
    bool isSharp() const { return !m_layout.isEmpty() && isSharp(panes()); }

signals:
    void documentChanged();
    void pixelsPerMmChanged();
    void zoomChanged();
    void zoomingChanged();
    void scrolled();
    void laidOut();
    // Rows above became higher: what was at the top is there now, with this contentY
    void shifted(qreal contentY);

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    // A part of the item that shows a part of the sheet, as large
    struct Pane
    {
        QRectF place;
        QPointF sheet; // what is at its top left
        QRectF area() const { return QRectF(sheet, place.size()); }
    };

    void onDocumentChanged();
    void onTileDrawn(const TileKey &key, const QImage &image);
    void onPagesChanged(const QVector<int> &pages);
    void keepTiles(const SheetLayout &before, const QVector<double> &rowsBefore);
    void scrollTo(const QPointF &point);
    void layOut();
    void refresh();
    QVector<Pane> panes() const;
    double distanceTo(const QVector<Pane> &panes, const TileKey &key) const;
    QVector<TileKey> tilesNear(const QVector<Pane> &panes) const;
    bool isSharp(const QVector<Pane> &panes) const;
    void dropTiles(const QVector<Pane> &panes, const QVector<TileKey> &near);

    QPointer<DocumentController> m_document;
    int m_sheet = -1;
    QVector<double> m_columns;
    QVector<double> m_rows;
    int m_frozenColumns = 0;
    int m_frozenRows = 0;
    SheetLayout m_layout;
    QHash<TileKey, QImage> m_tiles; // of other sheets too; null: the engine can't draw it
    QSet<TileKey> m_old; // shown until they are drawn again: the cells have changed
    qint64 m_bytes = 0; // of their images
    QVector<TileKey> m_asked;
    QPointF m_scroll;
    bool m_upwards = false;
    qreal m_pixelsPerMm = 4;
    qreal m_zoom = 1;
    bool m_zooming = false;
};
