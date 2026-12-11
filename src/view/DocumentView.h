// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Shows the open document's pages below each other, as wide as the item. It is as high as all of
// them, for a Flickable to scroll; visibleTop and visibleHeight say what is on the screen. Scrolling
// uses the tiles that are ready and never waits: a page without one yet is white paper.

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
    Q_PROPERTY(qreal visibleTop READ visibleTop WRITE setVisibleTop NOTIFY visibleTopChanged)
    Q_PROPERTY(qreal visibleHeight READ visibleHeight WRITE setVisibleHeight NOTIFY visibleHeightChanged)
    Q_PROPERTY(int spacing READ spacing WRITE setSpacing NOTIFY spacingChanged)
    Q_PROPERTY(int currentPage READ currentPage NOTIFY currentPageChanged)

public:
    explicit DocumentView(QQuickItem *parent = nullptr);

    DocumentController *document() const { return m_document; }
    void setDocument(DocumentController *document);
    qreal visibleTop() const { return m_visibleTop; }
    void setVisibleTop(qreal top);
    qreal visibleHeight() const { return m_visibleHeight; }
    void setVisibleHeight(qreal height);
    int spacing() const { return m_spacing; }
    void setSpacing(int spacing);
    // The page in the middle of the screen, from 0; -1 without pages
    int currentPage() const { return m_currentPage; }

signals:
    void documentChanged();
    void visibleTopChanged();
    void visibleHeightChanged();
    void spacingChanged();
    void currentPageChanged();
    // The width changed, and with it all heights: what was at visibleTop is now at top
    void moved(qreal top);

protected:
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;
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
    QVector<TileKey> tilesNear() const;
    void dropFarTiles(const QVector<TileKey> &near);

    QPointer<DocumentController> m_document;
    PageLayout m_layout;
    QVector<QSizeF> m_sizes;
    QHash<TileKey, Tile> m_tiles;
    qint64 m_bytes = 0; // of their images
    QVector<TileKey> m_asked;
    qreal m_visibleTop = 0;
    qreal m_visibleHeight = 0;
    bool m_upwards = false;
    int m_spacing = 0;
    int m_currentPage = -1;
};
