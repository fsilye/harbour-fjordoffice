// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/PageLayout.h"

#include <QtTest>

class TestPageLayout : public QObject
{
    Q_OBJECT

private slots:
    void pages()
    {
        PageLayout layout;
        layout.set({{210, 297}, {297, 210}, {0, 0}}, 1080, 20);
        QCOMPARE(layout.pageCount(), 3);
        QCOMPARE(layout.page(0), QRect(0, 0, 1080, 1527));
        QCOMPARE(layout.page(1), QRect(0, 1547, 1080, 764));
        QCOMPARE(layout.page(2).height(), 1527); // without a size: as A4
        QCOMPARE(layout.height(), 1547 + 764 + 20 + 1527);
        QCOMPARE(layout.pageAt(-50), 0);
        QCOMPARE(layout.pageAt(1526), 0);
        QCOMPARE(layout.pageAt(1530), 0); // between two
        QCOMPARE(layout.pageAt(1547), 1);
        QCOMPARE(layout.pageAt(1e6), 2);
    }

    void empty()
    {
        PageLayout layout;
        QCOMPARE(layout.pageAt(0), -1);
        QVERIFY(layout.tiles(0, 1000).isEmpty());
        QCOMPARE(layout.position(layout.placeAt(10)), 0.0);
        layout.set({{210, 297}}, 0, 20);
        QCOMPARE(layout.pageCount(), 0);
    }

    void placeStaysWhenTurned()
    {
        const QVector<QSizeF> sizes(10, QSizeF(210, 297));
        PageLayout upright, turned;
        upright.set(sizes, 1080, 20);
        turned.set(sizes, 2340, 20);
        const PageLayout::Place place = upright.placeAt(upright.page(4).y() + upright.page(4).height() / 4.0);
        QCOMPARE(place.page, 4);
        QCOMPARE(turned.position(place), turned.page(4).y() + turned.page(4).height() / 4.0);
    }

    // Together the tiles cover each page exactly, and only those that can be seen are there
    void tiles()
    {
        PageLayout layout;
        layout.set(QVector<QSizeF>(3, QSizeF(210, 297)), 2340, 20);
        const QVector<TileKey> all = layout.tiles(0, layout.height());
        QCOMPARE(all.size(), 3 * 2 * 3);
        qint64 area = 0;
        for (const TileKey &tile : all) {
            QVERIFY(layout.page(tile.page).contains(layout.tileRect(tile)));
            area += qint64(tile.rect().width()) * tile.rect().height();
        }
        QCOMPARE(area, qint64(3) * layout.page(0).width() * layout.page(0).height());
        const QVector<TileKey> seen = layout.tiles(100, 1100);
        QCOMPARE(seen.size(), 2);
        QCOMPARE(seen.at(0).row, 0);
        QCOMPARE(seen.at(1).column, 1);
        // Touching isn't seeing
        QCOMPARE(layout.tiles(0, TileKey::Edge).size(), 2);
        QCOMPARE(layout.tiles(TileKey::Edge, TileKey::Edge + 1).first().row, 1);
        // The gap between two pages
        QVERIFY(layout.tiles(layout.page(1).y() - 15, layout.page(1).y() - 5).isEmpty());
    }

    void onePagePerTileOnThePhone()
    {
        PageLayout layout;
        layout.set({{210, 297}, {215.9, 279.4}}, 1080, 20);
        QCOMPARE(layout.tiles(0, layout.height()).size(), 2);
    }
};

QTEST_APPLESS_MAIN(TestPageLayout)
#include "tst_pagelayout.moc"
