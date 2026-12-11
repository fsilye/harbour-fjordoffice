// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentView.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>

#include <algorithm>
#include <cmath>

namespace
{
    const qint64 MaxBytes = 128 * 1024 * 1024; // of images, about 20 pages on the phone's width
    // What is drawn beforehand, in sizes of the screen. Less when zoomed in: it takes more tiles,
    // and there is something to see until then
    const double Ahead = 1.5;
    const double Behind = 0.5;
    const double AheadZoomed = 0.5;
    const double BehindZoomed = 0.1;

    qint64 bytesOf(const QImage &image)
    {
        return qint64(image.bytesPerLine()) * image.height();
    }

    // How far apart they are, 0 if they touch
    double distance(const QRectF &a, const QRectF &b)
    {
        return std::max({0.0, a.left() - b.right(), b.left() - a.right()})
                + std::max({0.0, a.top() - b.bottom(), b.top() - a.bottom()});
    }

    // The pages' paper, and above it the tiles: of zoom 1, of other sizes, and the sharp ones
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
            for (QSGNode *layer : {&papers, &base, &others, &sharp}) {
                layer->setFlag(QSGNode::OwnedByParent, false);
                appendChildNode(layer);
            }
        }

        static void move(QSGNode *node, QSGNode *layer)
        {
            if (node->parent() == layer)
                return;
            if (node->parent())
                node->parent()->removeChildNode(node);
            layer->appendChildNode(node);
        }

        QSGNode papers;
        QSGNode base;
        QSGNode others;
        QSGNode sharp;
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
    if (m_document) {
        disconnect(m_document, nullptr, this, nullptr);
        ask(QVector<TileKey>());
    }
    m_document = document;
    if (document) {
        connect(document, &DocumentController::changed, this, &DocumentView::onDocumentChanged);
        connect(document, &DocumentController::pagesChanged, this, &DocumentView::onPagesChanged);
        connect(document, &DocumentController::tileDrawn, this, &DocumentView::onTileDrawn);
    }
    onDocumentChanged();
    emit documentChanged();
}

void DocumentView::setPage(int page)
{
    if (page == m_page)
        return;
    m_page = page;
    m_tiles.clear();
    m_bytes = 0;
    m_asked.clear();
    onDocumentChanged();
    refresh(); // pages of the same size
    emit pageChanged();
}

void DocumentView::setPriority(int priority)
{
    if (priority == m_priority)
        return;
    m_priority = priority;
    ask(m_asked);
    emit priorityChanged();
}

void DocumentView::setPageWidth(int width)
{
    if (width == m_pageWidth)
        return;
    const QPointF place = placeAt(m_visible.x(), m_visible.y());
    const bool hadPages = m_layout.pageCount() > 0;
    m_pageWidth = width;
    layOut();
    emit pageWidthChanged();
    if (hadPages && m_layout.pageCount() > 0)
        emit moved(pointOf(place));
}

void DocumentView::setZoom(qreal zoom)
{
    if (zoom == m_zoom || !(zoom > 0))
        return;
    m_zoom = zoom;
    layOut();
    emit zoomChanged();
}

void DocumentView::setZooming(bool zooming)
{
    if (zooming == m_zooming)
        return;
    m_zooming = zooming;
    refresh();
    emit zoomingChanged();
}

void DocumentView::setVisibleArea(const QRectF &area)
{
    if (area == m_visible)
        return;
    if (area.y() != m_visible.y())
        m_upwards = area.y() < m_visible.y();
    m_visible = area;
    refresh();
    emit visibleAreaChanged();
}

void DocumentView::setSpacing(int spacing)
{
    if (spacing == m_spacing)
        return;
    m_spacing = spacing;
    layOut();
    emit spacingChanged();
}

QPointF DocumentView::placeAt(qreal x, qreal y) const
{
    if (m_layout.pageCount() == 0)
        return QPointF();
    const PageLayout::Place place = m_layout.placeAt(y);
    // What is between two pages counts as the end of the first
    return QPointF(x / m_layout.page(place.page).width(), place.page + qMin(place.part, 0.999999));
}

QPointF DocumentView::pointOf(const QPointF &place) const
{
    if (m_layout.pageCount() == 0)
        return QPointF();
    PageLayout::Place vertical;
    vertical.page = qBound(0, int(std::floor(place.y())), m_layout.pageCount() - 1);
    vertical.part = place.y() - vertical.page;
    return QPointF(place.x() * m_layout.page(vertical.page).width(), m_layout.position(vertical));
}

QRectF DocumentView::pageRect(int page) const
{
    const int index = page - qMax(0, m_page);
    if ((m_page >= 0 && page != m_page) || index < 0 || index >= m_layout.pageCount())
        return QRectF();
    return m_layout.page(index);
}

void DocumentView::onDocumentChanged()
{
    QVector<QSizeF> sizes = m_document && m_document->state() == DocumentController::Ready
            ? m_document->pages() : QVector<QSizeF>();
    if (m_page >= 0)
        sizes = sizes.mid(m_page, 1);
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
        if (pages.contains(tile.key().page + qMax(0, m_page)))
            tile->old = true;
    m_asked.clear(); // even if they are the same, they have to be drawn again
    refresh();
}

void DocumentView::onTileDrawn(const TileKey &drawn, const QImage &image)
{
    TileKey key = drawn;
    if (m_page >= 0) {
        if (key.page != m_page)
            return;
        key.page = 0;
    }
    m_asked.removeOne(key);
    // For another size, or a page that is gone
    if (!m_layout.fits(key) && !m_base.fits(key))
        return;
    Tile &tile = m_tiles[key];
    m_bytes += bytesOf(image) - bytesOf(tile.image);
    tile.image = image;
    tile.old = false;
    refresh();
}

void DocumentView::layOut()
{
    m_base.set(m_sizes, m_pageWidth, m_spacing);
    m_layout.set(m_sizes, qRound(m_pageWidth * m_zoom), m_spacing);
    setImplicitSize(qRound(m_pageWidth * m_zoom), m_layout.height());
    refresh();
    emit laidOut();
}

QRectF DocumentView::nearArea() const
{
    const bool zoomed = m_zoom > 1;
    const double ahead = (zoomed ? AheadZoomed : Ahead) * m_visible.height();
    const double behind = (zoomed ? BehindZoomed : Behind) * m_visible.height();
    const double beside = zoomed ? BehindZoomed * m_visible.width() : 0;
    return m_visible.adjusted(-beside, m_upwards ? -ahead : -behind, beside, m_upwards ? behind : ahead);
}

// In the order to draw them: what is on the screen, then what comes next when scrolling goes on.
// Those of zoom 1 go first, as they show a whole page at once
QVector<TileKey> DocumentView::tilesNear() const
{
    QVector<TileKey> result;
    const auto add = [&result](const QVector<TileKey> &tiles) {
        for (const TileKey &key : tiles)
            if (!result.contains(key))
                result.append(key);
    };
    add(m_layout.tiles(m_visible, m_base));
    if (!m_zooming)
        add(m_layout.tiles(m_visible));
    QVector<TileKey> next = m_layout.tiles(nearArea(), m_base);
    if (!m_zooming)
        next += m_layout.tiles(nearArea());
    const double middle = m_visible.center().y();
    const auto urgency = [this, middle](const TileKey &key) {
        const QRectF rect = m_layout.tileRect(key);
        const bool behind = (rect.center().y() < middle) != m_upwards;
        return distance(rect, m_visible) + (behind ? m_visible.height() : 0);
    };
    std::stable_sort(next.begin(), next.end(),
                     [&urgency](const TileKey &a, const TileKey &b) { return urgency(a) < urgency(b); });
    add(next);
    return result;
}

// sharp: everything on the screen is
void DocumentView::dropTiles(const QVector<TileKey> &near, bool sharp)
{
    for (auto tile = m_tiles.begin(); tile != m_tiles.end();) {
        const TileKey &key = tile.key();
        if (key.page >= m_layout.pageCount() || (sharp && !m_layout.fits(key) && !m_base.fits(key))) {
            m_bytes -= bytesOf(tile->image);
            tile = m_tiles.erase(tile);
        } else {
            ++tile;
        }
    }
    while (m_bytes > MaxBytes) {
        auto farthest = m_tiles.end();
        double most = 0;
        for (auto tile = m_tiles.begin(); tile != m_tiles.end(); ++tile) {
            const double away = distance(m_layout.tileRect(tile.key()), m_visible);
            if (away > most && !near.contains(tile.key())) {
                farthest = tile;
                most = away;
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
    const int page = m_layout.pageAt(m_visible.center().y());
    if (page != m_currentPage) {
        m_currentPage = page;
        emit currentPageChanged();
    }
    const QVector<TileKey> near = tilesNear();
    QVector<TileKey> missing;
    for (const TileKey &key : near) {
        const auto tile = m_tiles.constFind(key);
        if (tile == m_tiles.constEnd() || tile->old)
            missing.append(key);
    }
    bool sharp = !m_zooming;
    for (const TileKey &key : m_layout.tiles(m_visible))
        sharp = sharp && m_tiles.contains(key);
    dropTiles(near, sharp);
    if (missing != m_asked) {
        m_asked = missing;
        ask(missing);
    }
    update();
}

void DocumentView::ask(QVector<TileKey> tiles)
{
    if (!m_document)
        return;
    for (TileKey &key : tiles)
        key.page += qMax(0, m_page);
    m_document->draw(this, m_priority, tiles);
}

// On the render thread, while the main thread waits
QSGNode *DocumentView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    PagesNode *node = static_cast<PagesNode *>(oldNode);
    if (!node)
        node = new PagesNode;
    const QVector<TileKey> near = tilesNear();
    const QRectF area = nearArea();

    QVector<QRect> papers;
    for (int page = qMax(0, m_layout.pageAt(area.top()));
         page < m_layout.pageCount() && m_layout.page(page).y() < area.bottom(); ++page)
        papers.append(m_layout.page(page));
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

    // Copying an image to the graphics chip takes a good part of a frame: one at a time
    bool copied = false, more = false;
    for (const TileKey &key : near) {
        const QImage image = m_tiles.value(key).image;
        const auto present = node->tiles.constFind(key);
        const bool isThere = present != node->tiles.constEnd();
        if (image.isNull() || (isThere && present->image == image.cacheKey()))
            continue;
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
        node->tiles.insert(key, PagesNode::Texture{tile, image.cacheKey()});
        copied = true;
    }
    if (more)
        QMetaObject::invokeMethod(this, "update", Qt::QueuedConnection);

    // Tiles of other sizes stay until the screen is sharp without them
    bool sharp = !m_zooming;
    for (const TileKey &key : m_layout.tiles(m_visible)) {
        const auto tile = m_tiles.constFind(key);
        sharp = sharp && (node->tiles.contains(key) || (tile != m_tiles.constEnd() && tile->image.isNull()));
    }
    for (auto texture = node->tiles.begin(); texture != node->tiles.end();) {
        const TileKey &key = texture.key();
        const bool current = m_layout.fits(key);
        const bool other = !current && !m_base.fits(key);
        const bool keep = key.page < m_layout.pageCount()
                && (other ? !sharp && m_layout.tileRect(key).intersects(area)
                          : near.contains(key) || (m_zooming && m_layout.tileRect(key).intersects(area)));
        if (!keep || m_sizes.isEmpty()) {
            delete texture->node;
            texture = node->tiles.erase(texture);
            continue;
        }
        PagesNode::move(texture->node, current ? &node->sharp : other ? &node->others : &node->base);
        const QRectF rect = m_layout.tileRect(key);
        if (texture->node->rect() != rect)
            texture->node->setRect(rect);
        ++texture;
    }
    return node;
}
