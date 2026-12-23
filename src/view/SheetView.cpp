// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "SheetView.h"

#include <QQuickWindow>
#include <QSGClipNode>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>

#include <algorithm>
#include <limits>

namespace
{
    const qint64 MaxBytes = 128 * 1024 * 1024; // of images, about 8 screens
    // What is drawn beforehand, in sizes of the item
    const double Ahead = 1;
    const double Behind = 0.25;
    const double Beside = 0.25;
    // The most that frozen rows and columns may take of the item
    const double MostFrozen = 0.6;
    const double FrozenLine = 2; // pixels
    const QRgb FrozenColor = qRgb(128, 128, 128);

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

    void removeFrom(QSGNode *layer, int count)
    {
        while (layer->childCount() > count)
            delete layer->lastChild();
    }

    // The part of the sheet in one pane: paper, and above it the tiles
    class PaneNode : public QSGClipNode
    {
    public:
        PaneNode()
            : m_geometry(QSGGeometry::defaultAttributes_Point2D(), 4)
            , m_paper(QRectF(), Qt::white)
        {
            setGeometry(&m_geometry);
            setIsRectangular(true);
            for (QSGNode *node : {static_cast<QSGNode *>(&m_paper), &m_tiles}) {
                node->setFlag(QSGNode::OwnedByParent, false);
                appendChildNode(node);
            }
        }

        void setPlace(const QRectF &place, const QRectF &paper)
        {
            if (clipRect() != place) {
                setClipRect(place);
                QSGGeometry::updateRectGeometry(&m_geometry, place);
                markDirty(QSGNode::DirtyGeometry);
            }
            if (m_paper.rect() != paper)
                m_paper.setRect(paper);
        }

        // The later ones above the others
        void setTiles(const QVector<QPair<QSGTexture *, QRectF>> &tiles)
        {
            removeFrom(&m_tiles, tiles.size());
            QSGNode *child = m_tiles.firstChild();
            for (const auto &tile : tiles) {
                QSGSimpleTextureNode *node = static_cast<QSGSimpleTextureNode *>(child);
                if (!node) {
                    node = new QSGSimpleTextureNode;
                    node->setTexture(tile.first);
                    node->setFiltering(QSGTexture::Linear);
                    m_tiles.appendChildNode(node);
                } else if (node->texture() != tile.first) {
                    node->setTexture(tile.first);
                }
                if (node->rect() != tile.second)
                    node->setRect(tile.second);
                child = node->nextSibling();
            }
        }

    private:
        QSGGeometry m_geometry;
        QSGSimpleRectNode m_paper;
        QSGNode m_tiles;
    };

    class SheetNode : public QSGNode
    {
    public:
        struct Texture
        {
            QSGTexture *texture;
            qint64 image; // QImage::cacheKey() of what is in it
        };

        SheetNode()
        {
            for (QSGNode *layer : {&panes, &lines}) {
                layer->setFlag(QSGNode::OwnedByParent, false);
                appendChildNode(layer);
            }
        }

        ~SheetNode() override
        {
            removeFrom(&panes, 0);
            for (const Texture &texture : textures)
                delete texture.texture;
        }

        QSGNode panes;
        QSGNode lines;
        QHash<TileKey, Texture> textures; // a tile can be in several panes
    };
}

SheetView::SheetView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void SheetView::setDocument(DocumentController *document)
{
    if (document == m_document)
        return;
    if (m_document) {
        disconnect(m_document, nullptr, this, nullptr);
        m_document->draw(this, 0, QVector<TileKey>());
    }
    m_document = document;
    if (document) {
        connect(document, &DocumentController::changed, this, &SheetView::onDocumentChanged);
        connect(document, &DocumentController::tileDrawn, this, &SheetView::onTileDrawn);
        connect(document, &DocumentController::pagesChanged, this, &SheetView::onPagesChanged);
    }
    onDocumentChanged();
    emit documentChanged();
}

void SheetView::setPixelsPerMm(qreal pixels)
{
    if (pixels == m_pixelsPerMm || !(pixels > 0))
        return;
    m_pixelsPerMm = pixels;
    layOut();
    emit pixelsPerMmChanged();
}

void SheetView::setZoom(qreal zoom)
{
    if (zoom == m_zoom || !(zoom > 0))
        return;
    m_zoom = zoom;
    layOut();
    emit zoomChanged();
}

void SheetView::setZooming(bool zooming)
{
    if (zooming == m_zooming)
        return;
    m_zooming = zooming;
    refresh();
    emit zoomingChanged();
}

void SheetView::scrollTo(const QPointF &point)
{
    if (point.x() == m_scroll.x() && point.y() == m_scroll.y())
        return;
    if (point.y() != m_scroll.y())
        m_upwards = point.y() < m_scroll.y();
    m_scroll = point;
    refresh();
    emit scrolled();
}

QPointF SheetView::placeAt(qreal x, qreal y) const
{
    return m_layout.isEmpty() ? QPointF() : QPointF(x / sheetWidth(), y / sheetHeight());
}

QPointF SheetView::pointOf(const QPointF &place) const
{
    return m_layout.isEmpty() ? QPointF() : QPointF(place.x() * sheetWidth(), place.y() * sheetHeight());
}

QPoint SheetView::cellAt(qreal x, qreal y) const
{
    if (m_layout.isEmpty())
        return QPoint(-1, -1);
    return QPoint(qBound(0, m_layout.columnAt(x), m_layout.columnCount() - 1), qBound(0, m_layout.rowAt(y), m_layout.rowCount() - 1));
}

QRectF SheetView::cellsRect(int c1, int r1, int c2, int r2) const
{
    const int columns = m_layout.columnCount(), rows = m_layout.rowCount();
    if (m_layout.isEmpty() || c1 < 0 || r1 < 0 || c1 >= columns || r1 >= rows)
        return QRectF();
    const int right = qBound(c1, c2, columns - 1) + 1, bottom = qBound(r1, r2, rows - 1) + 1;
    return QRectF(QPointF(m_layout.left(c1), m_layout.top(r1)), QPointF(m_layout.left(right), m_layout.top(bottom)));
}

QPoint SheetView::cellOn(qreal x, qreal y) const
{
    const QSizeF frozen = frozenSize();
    const bool frozenColumn = frozen.width() > 0 && x < frozen.width();
    const bool frozenRow = frozen.height() > 0 && y < frozen.height();
    return cellAt(frozenColumn ? x : x + m_scroll.x(), frozenRow ? y : y + m_scroll.y());
}

QRectF SheetView::cellsOn(int c1, int r1, int c2, int r2) const
{
    const QRectF cells = cellsRect(c1, r1, c2, r2);
    if (cells.isEmpty())
        return cells;
    // Each edge where its column or row is
    const QSizeF frozen = frozenSize();
    const auto across = [&](double x, bool end) { return (end ? x <= frozen.width() : x < frozen.width()) ? x : x - m_scroll.x(); };
    const auto down = [&](double y, bool end) { return (end ? y <= frozen.height() : y < frozen.height()) ? y : y - m_scroll.y(); };
    return QRectF(QPointF(across(cells.left(), false), down(cells.top(), false)),
                  QPointF(across(cells.right(), true), down(cells.bottom(), true)));
}

QSizeF SheetView::frozenSize() const
{
    if (m_layout.isEmpty())
        return QSizeF(0, 0);
    const double across = m_layout.left(qMin(m_frozenColumns, m_layout.columnCount()));
    const double down = m_layout.top(qMin(m_frozenRows, m_layout.rowCount()));
    return QSizeF(across <= width() * MostFrozen ? across : 0, down <= height() * MostFrozen ? down : 0);
}

void SheetView::onDocumentChanged()
{
    const DocumentInfo info = m_document && m_document->state() == DocumentController::Ready
            ? m_document->info() : DocumentInfo();
    if (info.sheet == m_sheet && info.columns == m_columns && info.rows == m_rows
            && info.frozenColumns == m_frozenColumns && info.frozenRows == m_frozenRows)
        return;
    const bool sameSheet = !m_layout.isEmpty() && info.sheet == m_sheet && info.columns == m_columns && !info.rows.isEmpty();
    const SheetLayout before = m_layout;
    const QVector<double> rowsBefore = m_rows;
    const double frozen = frozenSize().height();
    m_sheet = info.sheet;
    m_columns = info.columns;
    m_rows = info.rows;
    m_frozenColumns = info.frozenColumns;
    m_frozenRows = info.frozenRows;
    if (m_sheet < 0) {
        m_tiles.clear();
        m_old.clear();
        m_bytes = 0;
    }
    m_asked.clear(); // the worker has dropped them
    if (!sameSheet) {
        layOut();
        return;
    }
    m_layout.set(m_sheet, m_columns, m_rows, m_pixelsPerMm * m_zoom);
    keepTiles(before, rowsBefore);
    layOut();
    const double top = m_scroll.y() + frozen;
    const int row = qMin(before.rowAt(top), m_layout.rowCount() - 1);
    const double now = m_layout.top(row) + top - before.top(row) - frozenSize().height();
    if (qAbs(now - m_scroll.y()) >= 1)
        emit shifted(now);
}

// Those above the first row that has moved are still right
void SheetView::keepTiles(const SheetLayout &before, const QVector<double> &rowsBefore)
{
    int row = 0;
    while (row < qMin(rowsBefore.size(), m_rows.size()) && rowsBefore.at(row) == m_rows.at(row))
        ++row;
    const double end = before.top(qMin(row, before.rowCount()) - 1);
    QHash<TileKey, QImage> kept;
    QSet<TileKey> old;
    for (auto tile = m_tiles.constBegin(); tile != m_tiles.constEnd(); ++tile) {
        TileKey key = tile.key();
        const bool isOld = m_old.contains(key);
        if (before.fits(key) && before.tileRect(key).bottom() <= end)
            key.pageSize = m_layout.size();
        kept.insert(key, *tile);
        if (isOld)
            old.insert(key);
    }
    m_tiles = kept;
    m_old = old;
}

void SheetView::onPagesChanged(const QVector<int> &pages)
{
    if (!pages.contains(m_layout.sheet()))
        return;
    for (auto tile = m_tiles.constBegin(); tile != m_tiles.constEnd(); ++tile)
        if (tile.key().page == m_layout.sheet())
            m_old.insert(tile.key());
    m_asked.clear(); // even if they are the same, they have to be drawn again
    refresh();
}

void SheetView::onTileDrawn(const TileKey &key, const QImage &image)
{
    m_asked.removeOne(key);
    m_old.remove(key);
    if (!m_layout.fits(key)) // another sheet, or another size
        return;
    QImage &tile = m_tiles[key];
    m_bytes += bytesOf(image) - bytesOf(tile);
    tile = image;
    refresh();
}

void SheetView::layOut()
{
    m_layout.set(m_sheet, m_columns, m_rows, m_pixelsPerMm * m_zoom);
    refresh();
    emit laidOut();
}

void SheetView::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChanged(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        refresh();
}

// The cells that scroll, then the frozen columns, the frozen rows, and those that are both
QVector<SheetView::Pane> SheetView::panes() const
{
    QVector<Pane> result;
    const QSizeF frozen = frozenSize();
    const double across = frozen.width(), down = frozen.height();
    const QSizeF rest(width() - across, height() - down);
    if (m_layout.isEmpty() || rest.isEmpty())
        return result;
    result.append(Pane{QRectF(QPointF(across, down), rest), QPointF(m_scroll.x() + across, m_scroll.y() + down)});
    if (across > 0)
        result.append(Pane{QRectF(0, down, across, rest.height()), QPointF(0, m_scroll.y() + down)});
    if (down > 0)
        result.append(Pane{QRectF(across, 0, rest.width(), down), QPointF(m_scroll.x() + across, 0)});
    if (across > 0 && down > 0)
        result.append(Pane{QRectF(0, 0, across, down), QPointF()});
    return result;
}

double SheetView::distanceTo(const QVector<Pane> &panes, const TileKey &key) const
{
    double least = std::numeric_limits<double>::max();
    if (key.page == m_layout.sheet())
        for (const Pane &pane : panes)
            least = std::min(least, distance(m_layout.tileRect(key), pane.area()));
    return least;
}

// In the order to draw them: what is on the screen, then what comes next when scrolling goes on
QVector<TileKey> SheetView::tilesNear(const QVector<Pane> &panes) const
{
    QVector<TileKey> result;
    const auto add = [&result](const QVector<TileKey> &tiles) {
        for (const TileKey &key : tiles)
            if (!result.contains(key))
                result.append(key);
    };
    if (m_zooming || panes.isEmpty())
        return result;
    for (const Pane &pane : panes)
        add(m_layout.tiles(pane.area()));
    QVector<TileKey> next;
    const double ahead = Ahead * height(), behind = Behind * height(), beside = Beside * width();
    const QSizeF frozen = frozenSize();
    for (const Pane &pane : panes) {
        const bool frozenRows = frozen.height() > 0 && pane.place.top() == 0;
        const bool frozenColumns = frozen.width() > 0 && pane.place.left() == 0;
        next += m_layout.tiles(pane.area().adjusted(frozenColumns ? 0 : -beside,
                                                    frozenRows ? 0 : m_upwards ? -ahead : -behind,
                                                    frozenColumns ? 0 : beside,
                                                    frozenRows ? 0 : m_upwards ? behind : ahead));
    }
    const double middle = panes.first().area().center().y();
    const auto urgency = [&](const TileKey &key) {
        const bool isBehind = (m_layout.tileRect(key).center().y() < middle) != m_upwards;
        return distanceTo(panes, key) + (isBehind ? height() : 0);
    };
    std::stable_sort(next.begin(), next.end(),
                     [&urgency](const TileKey &a, const TileKey &b) { return urgency(a) < urgency(b); });
    add(next);
    return result;
}

bool SheetView::isSharp(const QVector<Pane> &panes) const
{
    if (m_zooming)
        return false;
    for (const Pane &pane : panes)
        for (const TileKey &key : m_layout.tiles(pane.area()))
            if (!m_tiles.contains(key))
                return false;
    return true;
}

void SheetView::dropTiles(const QVector<Pane> &panes, const QVector<TileKey> &near)
{
    if (isSharp(panes)) {
        for (auto tile = m_tiles.begin(); tile != m_tiles.end();) {
            if (tile.key().page == m_layout.sheet() && !m_layout.fits(tile.key())) {
                m_bytes -= bytesOf(*tile);
                tile = m_tiles.erase(tile);
            } else {
                ++tile;
            }
        }
    }
    while (m_bytes > MaxBytes) {
        auto farthest = m_tiles.end();
        double most = 0;
        for (auto tile = m_tiles.begin(); tile != m_tiles.end(); ++tile) {
            const double away = distanceTo(panes, tile.key());
            if (away > most && !near.contains(tile.key())) {
                farthest = tile;
                most = away;
            }
        }
        if (farthest == m_tiles.end())
            return;
        m_bytes -= bytesOf(*farthest);
        m_tiles.erase(farthest);
    }
}

// What is on the screen has changed, or what there is to show
void SheetView::refresh()
{
    const QVector<Pane> panes = this->panes();
    const QVector<TileKey> near = tilesNear(panes);
    QVector<TileKey> missing;
    for (const TileKey &key : near)
        if (!m_tiles.contains(key) || m_old.contains(key))
            missing.append(key);
    dropTiles(panes, near);
    if (missing != m_asked) {
        m_asked = missing;
        if (m_document)
            m_document->draw(this, 0, missing);
    }
    update();
}

// On the render thread, while the main thread waits
QSGNode *SheetView::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    SheetNode *node = static_cast<SheetNode *>(oldNode);
    if (!node)
        node = new SheetNode;
    const QVector<Pane> panes = this->panes();
    const QVector<TileKey> near = tilesNear(panes);

    // Copying an image to the graphics chip takes time: what can be seen, but only so much a frame
    int copies = 4;
    bool more = false;
    QVector<QSGTexture *> replaced;
    for (const TileKey &key : near) {
        const QImage image = m_tiles.value(key);
        const auto present = node->textures.constFind(key);
        const bool isThere = present != node->textures.constEnd();
        if (image.isNull() || (isThere && present->image == image.cacheKey()))
            continue;
        if (copies-- == 0) {
            more = true;
            break;
        }
        QSGTexture *texture = window()->createTextureFromImage(image, QQuickWindow::TextureIsOpaque);
        if (!texture)
            continue;
        if (isThere)
            replaced.append(present->texture);
        node->textures.insert(key, SheetNode::Texture{texture, image.cacheKey()});
    }
    if (more)
        QMetaObject::invokeMethod(this, "update", Qt::QueuedConnection);

    // Tiles of other sizes stay until the screen is sharp without them
    bool sharp = !m_zooming;
    for (const Pane &pane : panes)
        for (const TileKey &key : m_layout.tiles(pane.area()))
            sharp = sharp && (node->textures.contains(key) || (m_tiles.contains(key) && m_tiles.value(key).isNull()));
    QVector<TileKey> shown; // the sharp ones last
    for (auto texture = node->textures.begin(); texture != node->textures.end();) {
        const TileKey &key = texture.key();
        const bool current = m_layout.fits(key);
        const bool onScreen = distanceTo(panes, key) == 0;
        if (current ? onScreen || near.contains(key) : onScreen && !sharp) {
            if (onScreen)
                current ? shown.append(key) : shown.prepend(key);
            ++texture;
        } else {
            replaced.append(texture->texture);
            texture = node->textures.erase(texture);
        }
    }

    removeFrom(&node->panes, panes.size());
    QSGNode *child = node->panes.firstChild();
    for (const Pane &pane : panes) {
        PaneNode *paneNode = static_cast<PaneNode *>(child);
        if (!paneNode) {
            paneNode = new PaneNode;
            node->panes.appendChildNode(paneNode);
        }
        const QPointF offset = pane.place.topLeft() - pane.sheet;
        paneNode->setPlace(pane.place, QRectF(offset, QSizeF(m_layout.size())) & pane.place);
        QVector<QPair<QSGTexture *, QRectF>> tiles;
        for (const TileKey &key : shown) {
            const QRectF rect = m_layout.tileRect(key);
            if (rect.intersects(pane.area()))
                tiles.append(qMakePair(node->textures.value(key).texture, rect.translated(offset)));
        }
        paneNode->setTiles(tiles);
        child = paneNode->nextSibling();
    }
    // Nothing uses them any more
    qDeleteAll(replaced);

    QVector<QRectF> lines;
    const QSizeF frozen = panes.isEmpty() ? QSizeF(0, 0) : frozenSize();
    const double right = std::min(width(), sheetWidth() - m_scroll.x());
    const double bottom = std::min(height(), sheetHeight() - m_scroll.y());
    if (frozen.width() > 0)
        lines.append(QRectF(frozen.width() - FrozenLine, 0, FrozenLine, bottom));
    if (frozen.height() > 0)
        lines.append(QRectF(0, frozen.height() - FrozenLine, right, FrozenLine));
    removeFrom(&node->lines, lines.size());
    while (node->lines.childCount() < lines.size())
        node->lines.appendChildNode(new QSGSimpleRectNode(QRectF(), QColor(FrozenColor)));
    child = node->lines.firstChild();
    for (const QRectF &line : lines) {
        static_cast<QSGSimpleRectNode *>(child)->setRect(line);
        child = child->nextSibling();
    }
    return node;
}
