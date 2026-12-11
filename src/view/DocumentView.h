// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Shows the open document's pages below each other, or one of them, pageWidth * zoom wide. Its implicit size is
// that of all of them, for a Flickable to scroll; visibleArea says what is on the screen. Scrolling
// and zooming use what is drawn already and never wait: tiles of another size are stretched until
// the sharp ones are there, and a page without any is white paper.

#pragma once

#include "core/PageLayout.h"
#include "engine/DocumentController.h"

#include <QHash>
#include <QImage>
#include <QPointer>
#include <QQuickItem>

class DocumentView : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(DocumentController *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(int priority READ priority WRITE setPriority NOTIFY priorityChanged)
    Q_PROPERTY(int pageWidth READ pageWidth WRITE setPageWidth NOTIFY pageWidthChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(bool zooming READ zooming WRITE setZooming NOTIFY zoomingChanged)
    Q_PROPERTY(QRectF visibleArea READ visibleArea WRITE setVisibleArea NOTIFY visibleAreaChanged)
    Q_PROPERTY(int spacing READ spacing WRITE setSpacing NOTIFY spacingChanged)
    Q_PROPERTY(int currentPage READ currentPage NOTIFY currentPageChanged)

public:
    explicit DocumentView(QQuickItem *parent = nullptr);

    DocumentController *document() const { return m_document; }
    void setDocument(DocumentController *document);
    // The only one to show, from 0; -1: all. It is page 0 of everything else here
    int page() const { return m_page; }
    void setPage(int page);
    // Where there are several views: those with a lower number are drawn first
    int priority() const { return m_priority; }
    void setPriority(int priority);
    // At zoom 1, in pixels
    int pageWidth() const { return m_pageWidth; }
    void setPageWidth(int width);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);
    // While the zoom keeps changing nothing is drawn for it
    bool zooming() const { return m_zooming; }
    void setZooming(bool zooming);
    QRectF visibleArea() const { return m_visible; }
    void setVisibleArea(const QRectF &area);
    int spacing() const { return m_spacing; }
    void setSpacing(int spacing);
    // The page in the middle of the screen, from 0; -1 without pages
    int currentPage() const { return m_currentPage; }

    // A place in the document that stays the same at any zoom: how far from the left, as a part
    // of the page's width, and the page plus how far down it. And where such a place is now.
    Q_INVOKABLE QPointF placeAt(qreal x, qreal y) const;
    Q_INVOKABLE QPointF pointOf(const QPointF &place) const;
    // Where a page of the document is now; empty if it isn't shown here
    QRectF pageRect(int page) const;

signals:
    void documentChanged();
    void pageChanged();
    void priorityChanged();
    void pageWidthChanged();
    void zoomChanged();
    void zoomingChanged();
    void visibleAreaChanged();
    void spacingChanged();
    void currentPageChanged();
    // pageWidth changed, and with it everything: what was at the top left of visibleArea is now here
    void moved(const QPointF &point);
    // The pages have another size or place
    void laidOut();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Tile
    {
        QImage image; // null: the engine can't draw it
        bool old = false; // the page has changed since
    };

    void onDocumentChanged();
    void onPagesChanged(const QVector<int> &pages);
    void onTileDrawn(const TileKey &key, const QImage &image);
    void layOut();
    void refresh();
    void ask(QVector<TileKey> tiles);
    QRectF nearArea() const;
    QVector<TileKey> tilesNear() const;
    void dropTiles(const QVector<TileKey> &near, bool sharp);

    QPointer<DocumentController> m_document;
    QVector<QSizeF> m_sizes;
    PageLayout m_layout;
    PageLayout m_base; // at zoom 1: these tiles are always there, under the sharp ones
    QHash<TileKey, Tile> m_tiles;
    qint64 m_bytes = 0; // of their images
    QVector<TileKey> m_asked;
    QRectF m_visible;
    bool m_upwards = false;
    int m_page = -1;
    int m_priority = 0;
    int m_pageWidth = 0;
    qreal m_zoom = 1;
    bool m_zooming = false;
    int m_spacing = 0;
    int m_currentPage = -1;
};
