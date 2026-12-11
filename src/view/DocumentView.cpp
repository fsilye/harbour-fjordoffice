// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentView.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>

#include <algorithm>

namespace
{
    const qint64 MaxBytes = 128 * 1024 * 1024; // of images, about 20 pages on the phone's width
    // What is drawn beforehand, in heights of the screen
    const double Ahead = 1.5;
    const double Behind = 0.5;

    qint64 bytesOf(const QImage &image)
    {
        return qint64(image.bytesPerLine()) * image.height();
    }

    // The pages' paper, and above it the tiles
    class PagesNode : public QSGNode
    {
    public:
        struct Texture
        {
            QSGSimpleTextureNode *node;
            qint64 image; // QImage::cacheKey() of what is in it
        };

        PagesNode()
        {
            appendChildNode(&papers);
            appendChildNode(&textures);
            papers.setFlag(QSGNode::OwnedByParent, false);
            textures.setFlag(QSGNode::OwnedByParent, false);
        }

        QSGNode papers;
        QSGNode textures;
        QHash<TileKey, Texture> tiles;
    };
}

DocumentView::DocumentView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void DocumentView::setDocument(DocumentController *document)
{
    if (document == m_document)
        return;
    if (m_document)
        disconnect(m_document, nullptr, this, nullptr);
    m_document = document;
    if (document) {
        connect(document, &DocumentController::changed, this, &DocumentView::onDocumentChanged);
        connect(document, &DocumentController::pagesChanged, this, &DocumentView::onPagesChanged);
        connect(document, &DocumentController::tileDrawn, this, &DocumentView::onTileDrawn);
    }
    onDocumentChanged();
    emit documentChanged();
}

void DocumentView::setVisibleTop(qreal top)
{
    if (top == m_visibleTop)
        return;
    m_upwards = top < m_visibleTop;
    m_visibleTop = top;
    refresh();
    emit visibleTopChanged();
}

void DocumentView::setVisibleHeight(qreal height)
{
    if (height == m_visibleHeight)
        return;
    m_visibleHeight = height;
    refresh();
    emit visibleHeightChanged();
}

void DocumentView::setSpacing(int spacing)
{
    if (spacing == m_spacing)
        return;
    m_spacing = spacing;
    layOut();
    emit spacingChanged();
}

void DocumentView::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChanged(newGeometry, oldGeometry);
    if (int(newGeometry.width()) == int(oldGeometry.width()))
        return;
    const PageLayout::Place place = m_layout.placeAt(m_visibleTop);
    const bool hadPages = m_layout.pageCount() > 0;
    m_tiles.clear();
    m_bytes = 0;
    layOut();
    if (hadPages && m_layout.pageCount() > 0)
        emit moved(m_layout.position(place));
}

void DocumentView::onDocumentChanged()
{
    const QVector<QSizeF> sizes = m_document && m_document->state() == DocumentController::Ready
            ? m_document->pages() : QVector<QSizeF>();
    if (sizes == m_sizes)
        return;
    m_sizes = sizes;
    if (sizes.isEmpty()) {
        m_tiles.clear();
        m_bytes = 0;
        m_asked.clear();
    }
    layOut();
}

void DocumentView::onPagesChanged(const QVector<int> &pages)
{
    for (auto tile = m_tiles.begin(); tile != m_tiles.end(); ++tile)
        if (pages.contains(tile.key().page))
            tile->old = true;
    m_asked.clear(); // even if they are the same, they have to be drawn again
    refresh();
}

void DocumentView::onTileDrawn(const TileKey &key, const QImage &image)
{
    m_asked.removeOne(key);
    // For another width, or a page that is gone
    if (key.page >= m_layout.pageCount() || key.pageSize != m_layout.page(key.page).size())
        return;
    Tile &tile = m_tiles[key];
    m_bytes += bytesOf(image) - bytesOf(tile.image);
    tile.image = image;
    tile.old = false;
    refresh();
    update();
}

void DocumentView::layOut()
{
    m_layout.set(m_sizes, int(width()), m_spacing);
    setImplicitHeight(m_layout.height());
    refresh();
    update();
}

// The visible ones first, then those that come next when scrolling goes on
QVector<TileKey> DocumentView::tilesNear() const
{
    const double bottom = m_visibleTop + m_visibleHeight;
    QVector<TileKey> result = m_layout.tiles(m_visibleTop, bottom);
    QVector<TileKey> below = m_layout.tiles(bottom, bottom + (m_upwards ? Behind : Ahead) * m_visibleHeight);
    QVector<TileKey> above = m_layout.tiles(m_visibleTop - (m_upwards ? Ahead : Behind) * m_visibleHeight, m_visibleTop);
    std::reverse(above.begin(), above.end());
    for (const TileKey &key : m_upwards ? above + below : below + above)
        if (!result.contains(key))
            result.append(key);
    return result;
}

void DocumentView::dropFarTiles(const QVector<TileKey> &near)
{
    while (m_bytes > MaxBytes) {
        auto farthest = m_tiles.end();
        int distance = -1;
        for (auto tile = m_tiles.begin(); tile != m_tiles.end(); ++tile) {
            const int pages = qAbs(tile.key().page - m_currentPage);
            if (pages > distance && !near.contains(tile.key())) {
                farthest = tile;
                distance = pages;
            }
        }
        if (farthest == m_tiles.end())
            return;
        m_bytes -= bytesOf(farthest->image);
        m_tiles.erase(farthest);
    }
}

// What is on the screen has changed, or what there is to show
void DocumentView::refresh()
{
    const int page = m_layout.pageAt(m_visibleTop + m_visibleHeight / 2);
    if (page != m_currentPage) {
        m_currentPage = page;
        emit currentPageChanged();
    }
    const QVector<TileKey> near = tilesNear();
    dropFarTiles(near);
    QVector<TileKey> missing;
    for (const TileKey &key : near) {
        const auto tile = m_tiles.constFind(key);
        if (tile == m_tiles.constEnd() || tile->old)
            missing.append(key);
    }
    if (missing != m_asked) {
        m_asked = missing;
        if (m_document)
            m_document->draw(missing);
    }
    update();
}

// On the render thread, while the main thread waits
QSGNode *DocumentView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    PagesNode *node = static_cast<PagesNode *>(oldNode);
    if (!node)
        node = new PagesNode;
    const QVector<TileKey> near = tilesNear();

    QVector<QRect> papers;
    for (const TileKey &key : near) {
        const QRect paper = m_layout.page(key.page);
        if (!papers.contains(paper))
            papers.append(paper);
    }
    while (node->papers.childCount() > papers.size())
        delete node->papers.lastChild();
    while (node->papers.childCount() < papers.size())
        node->papers.appendChildNode(new QSGSimpleRectNode(QRectF(), Qt::white));
    QSGNode *child = node->papers.firstChild();
    for (const QRect &paper : papers) {
        QSGSimpleRectNode *rect = static_cast<QSGSimpleRectNode *>(child);
        if (rect->rect() != QRectF(paper))
            rect->setRect(paper);
        child = child->nextSibling();
    }

    for (auto texture = node->tiles.begin(); texture != node->tiles.end();) {
        if (near.contains(texture.key()) && m_tiles.contains(texture.key())) {
            ++texture;
        } else {
            delete texture->node;
            texture = node->tiles.erase(texture);
        }
    }
    // Copying an image to the graphics chip takes a good part of a frame: one at a time
    bool copied = false, more = false;
    for (const TileKey &key : near) {
        const QImage image = m_tiles.value(key).image;
        const auto present = node->tiles.constFind(key);
        const bool isThere = present != node->tiles.constEnd();
        if (!image.isNull() && (!isThere || present->image != image.cacheKey())) {
            if (copied) {
                more = true;
                break;
            }
            QSGTexture *texture = window()->createTextureFromImage(image, QQuickWindow::TextureIsOpaque);
            if (!texture)
                continue;
            if (isThere)
                delete present->node;
            QSGSimpleTextureNode *tile = new QSGSimpleTextureNode;
            tile->setOwnsTexture(true);
            tile->setTexture(texture);
            tile->setFiltering(QSGTexture::Linear);
            tile->setRect(m_layout.tileRect(key));
            node->textures.appendChildNode(tile);
            node->tiles.insert(key, PagesNode::Texture{tile, image.cacheKey()});
            copied = true;
        } else if (isThere) {
            const QRectF rect = m_layout.tileRect(key);
            if (present->node->rect() != rect)
                present->node->setRect(rect);
        }
    }
    if (more)
        QMetaObject::invokeMethod(this, "update", Qt::QueuedConnection);
    return node;
}
