// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/SheetLayout.h"

#include <QtTest>

class TestSheetLayout : public QObject
{
    Q_OBJECT

private slots:
    void columnNames()
    {
        QCOMPARE(SheetLayout::columnName(0), QStringLiteral("A"));
        QCOMPARE(SheetLayout::columnName(25), QStringLiteral("Z"));
        QCOMPARE(SheetLayout::columnName(26), QStringLiteral("AA"));
        QCOMPARE(SheetLayout::columnName(701), QStringLiteral("ZZ"));
        QCOMPARE(SheetLayout::columnName(702), QStringLiteral("AAA"));
        QCOMPARE(SheetLayout::columnName(16383), QStringLiteral("XFD")); // Excel's last
    }

    void cells()
    {
        SheetLayout layout;
        layout.set(1, {0, 10, 10, 30}, {0, 5, 12}, 10);
        QCOMPARE(layout.sheet(), 1);
        QCOMPARE(layout.size(), QSize(300, 120));
        QCOMPARE(layout.columnCount(), 3);
        QCOMPARE(layout.rowCount(), 2);
        QCOMPARE(layout.left(2), 100.0);
        QCOMPARE(layout.left(3), 300.0);
        QCOMPARE(layout.columnAt(-5), 0);
        QCOMPARE(layout.columnAt(99), 0);
        QCOMPARE(layout.columnAt(100), 2); // not the hidden one
        QCOMPARE(layout.columnAt(1e9), 2);
        QCOMPARE(layout.rowAt(50), 1);
    }

    void empty()
    {
        SheetLayout layout;
        QVERIFY(layout.isEmpty());
        QVERIFY(layout.tiles(QRectF(0, 0, 100, 100)).isEmpty());
        layout.set(0, {0, 10}, {0, 5}, 10);
        QVERIFY(!layout.isEmpty());
        layout.set(0, {0, 10}, {0}, 10);
        QVERIFY(layout.isEmpty());
        QCOMPARE(layout.sheet(), -1);
        QCOMPARE(layout.rowCount(), 0);
    }

    void tiles()
    {
        SheetLayout layout;
        layout.set(3, {0, 200}, {0, 150}, 10);
        const QVector<TileKey> all = layout.tiles(QRectF(-100, -100, 5000, 5000));
        QCOMPARE(all.size(), 4 * 3);
        qint64 area = 0;
        for (const TileKey &key : all) {
            QVERIFY(layout.fits(key));
            QCOMPARE(layout.tileRect(key), QRectF(key.rect()));
            area += qint64(key.rect().width()) * key.rect().height();
        }
        QCOMPARE(area, qint64(2000) * 1500);
        QCOMPARE(layout.tiles(QRectF(512, 512, 512, 512)).size(), 1);
        QCOMPARE(layout.tiles(QRectF(511, 511, 2, 2)).size(), 4);
        QVERIFY(layout.tiles(QRectF(2000, 0, 100, 100)).isEmpty());

        // Drawn at half the size: covers the same cells
        SheetLayout larger;
        larger.set(3, {0, 200}, {0, 150}, 20);
        QVERIFY(!larger.fits(all.at(5)));
        QCOMPARE(larger.tileRect(all.at(5)), QRectF(1024, 1024, 1024, 1024));
        SheetLayout other;
        other.set(2, {0, 200}, {0, 150}, 10);
        QVERIFY(!other.fits(all.at(5)));
    }

    // Excel's largest sheet, zoomed in: the last cell is where it should be
    void huge()
    {
        QVector<double> columns, rows;
        for (int i = 0; i <= 16384; ++i)
            columns.append(i * 16.93);
        for (int i = 0; i <= 1048576; ++i)
            rows.append(i * 5.29);
        SheetLayout layout;
        layout.set(0, columns, rows, 30);
        QCOMPARE(layout.columnAt(layout.size().width() - 1), 16383);
        QCOMPARE(layout.rowAt(layout.size().height() - 2), 1048575);
        const QVector<TileKey> last = layout.tiles(QRectF(layout.size().width() - 10, layout.size().height() - 10, 10, 10));
        QCOMPARE(last.size(), 1);
        QCOMPARE(last.first().rect().bottomRight(), QPoint(layout.size().width() - 1, layout.size().height() - 1));
    }
};

QTEST_APPLESS_MAIN(TestSheetLayout)
#include "tst_sheetlayout.moc"
