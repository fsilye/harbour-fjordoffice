// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// SheetView over a Flickable, as in the app's Spreadsheet but without Silica: opens spreadsheets
// with the engine, scrolls, and looks at the picture. With $PICTURES set, keeps the pictures there.

#include "view/SheetHeadings.h"
#include "view/SheetView.h"

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItemGrabResult>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

namespace
{
    const int Timeout = 60000;
    const QSize Screen(540, 1170); // half of the phone's
    const int Header = 100, Letters = 30, Numbers = 60;

    const char Page[] = R"(
import QtQuick 2.6
import FjordOffice 1.0

Rectangle {
    width: 540; height: 1170
    color: "yellow"
    SheetPlace {
        objectName: "place"
        property var told: []
        flickable: flickable
        view: view
        document: openDocument
        topMargin: 100
        onLeft: told = told.concat([at])
    }
    Flickable {
        id: flickable
        objectName: "flickable"
        anchors.fill: parent
        contentWidth: Math.max(width, 60 + view.sheetWidth)
        contentHeight: Math.max(height, 130 + view.sheetHeight)
        DocumentZoom {
            id: zoom
            width: flickable.contentWidth; height: flickable.contentHeight
            flickable: flickable
            view: view
            leftMargin: 60
            topMargin: 130
            minimumZoom: 0.4; maximumZoom: 4; tapZoom: 2
        }
    }
    Item {
        y: Math.max(0, 100 - flickable.contentY)
        width: parent.width; height: parent.height
        SheetHeadings {
            x: 60; width: 480; height: 30
            view: view
            font.pixelSize: 16
        }
        SheetHeadings {
            y: 30; width: 60; height: 1140
            orientation: Qt.Vertical
            view: view
            font.pixelSize: 16
        }
        SheetView {
            id: view
            objectName: "view"
            x: 60; y: 30; width: 480; height: 1140
            document: openDocument
            pixelsPerMm: 5
            contentX: Math.round(Math.max(0, Math.min(flickable.contentX, flickable.contentWidth - flickable.width)))
            contentY: Math.round(Math.max(0, Math.min(flickable.contentY, flickable.contentHeight - flickable.height) - 100))
        }
    }
}
)";

    // Of the pixels in the area, the share that is darker than paper
    double ink(const QImage &picture, const QRect &area)
    {
        int dark = 0;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                dark += qGray(picture.pixel(x, y)) < 160;
        return double(dark) / (area.width() * area.height());
    }
}

class TestSheetView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        EnginePaths paths;
        paths.install = QStringLiteral(PAYLOAD_DIR);
        paths.data = m_home.filePath(QStringLiteral("data"));
        paths.cache = m_home.filePath(QStringLiteral("cache"));
        paths.buildId = QStringLiteral("test");
        paths.converter = QStringLiteral(CONVERTER);
        m_marker = paths.marker();
        m_document.reset(new DocumentController(paths));
        qmlRegisterUncreatableType<DocumentController>("FjordOffice", 1, 0, "DocumentController", QString());
        qmlRegisterType<SheetView>("FjordOffice", 1, 0, "SheetView");
        qmlRegisterType<SheetHeadings>("FjordOffice", 1, 0, "SheetHeadings");
        for (const QString &name : {QStringLiteral("/DocumentZoom.qml"), QStringLiteral("/SheetPlace.qml")})
            QVERIFY(QFile::copy(QStringLiteral(SOURCE_DIR "/../qml/components") + name, m_home.path() + name));
        connect(m_document.data(), &DocumentController::tileDrawn, this, [this](const TileKey &tile) { m_drawn.append(tile); });
    }

    void cleanup()
    {
        m_document->close(m_id);
        if (m_view)
            QCOMPARE(m_view->sheet(), -1);
        m_window.reset();
        m_view = nullptr;
        m_drawn.clear();
    }

    void shows()
    {
        open(QStringLiteral("large.xlsx"));
        QCOMPARE(m_document->sheetNames(), (QStringList{QStringLiteral("Sales"), QStringLiteral("Summary"), QStringLiteral("Comments"), QStringLiteral("Empty")}));
        QCOMPARE(m_document->currentSheet(), 0);
        QCOMPARE(m_view->rowCount(), 5051);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 10000);
        QTRY_VERIFY(!QFile::exists(m_marker));
        const QImage seen = picture(QStringLiteral("sheet"));
        QCOMPARE(seen.pixel(270, 50), qRgb(255, 255, 0)); // the header's place
        QVERIFY(ink(seen, QRect(Numbers, Header, 480, Letters)) > 0.01);
        QVERIFY(ink(seen, QRect(0, Header + Letters, Numbers, 1000)) > 0.01);
        QVERIFY(ink(seen, QRect(Numbers, Header + Letters + 40, 480, 1000)) > 0.02);
        QVERIFY(m_drawn.size() < 25); // only what is near
        for (const TileKey &tile : m_drawn)
            QCOMPARE(tile.edge, int(TileKey::SheetEdge));
    }

    // Both ways through the whole sheet: nothing waits, and what is frozen stays
    void scrolls()
    {
        open(QStringLiteral("large.xlsx"));
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 10000);
        set("contentY", 100);
        QTest::qWait(100);
        const QSizeF frozen = m_view->frozenSize();
        QVERIFY(frozen.width() > 20 && frozen.height() > 20);
        const QImage before = picture(QString());
        QElapsedTimer turn;
        int longest = 0;
        const double down = get("contentHeight") - Screen.height(), across = get("contentWidth") - Screen.width();
        for (int i = 1; i <= 125; ++i) {
            turn.start();
            set("contentY", qRound(100 + (down - 100) * i / 125));
            set("contentX", qRound(across * i / 125));
            QCoreApplication::processEvents();
            longest = qMax(longest, int(turn.elapsed()));
            QTest::qWait(16);
        }
        qInfo() << "longest turn while scrolling:" << longest << "ms," << m_drawn.size() << "tiles drawn, each"
                << m_document->drawingTime() << "ms, at most" << m_document->longestDrawingTime();
        QVERIFY(longest < 100);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
        picture(QStringLiteral("sheet-end"));

        // In the middle the frozen corner is as it was, and the rest isn't
        set("contentX", 700);
        set("contentY", 40100);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
        const QImage after = picture(QStringLiteral("sheet-middle"));
        const QRect corner(Numbers, Letters, int(frozen.width()) - 3, int(frozen.height()) - 3);
        QCOMPARE(after.copy(corner), before.copy(corner));
        const QRect rows = corner.translated(0, int(frozen.height()) + 200);
        QVERIFY(after.copy(rows) != before.copy(rows));
        const QRect columns = corner.translated(int(frozen.width()) + 100, 0);
        QVERIFY(after.copy(columns) != before.copy(columns));
        QVERIFY(ink(after, QRect(Numbers, 200, 480, 900)) > 0.02);

        // Back where it has been: there already
        QTest::qWait(500);
        m_drawn.clear();
        set("contentY", 39900);
        QTest::qWait(200);
        for (const TileKey &key : visible())
            QVERIFY(!m_drawn.contains(key));
        QVERIFY(m_drawn.size() < 12);
    }

    // The numbers beside the rows and the cells' lines fit together, far down too
    void headingsFit()
    {
        open(QStringLiteral("large.xlsx"));
        set("contentY", get("contentHeight") - Screen.height());
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
        const QImage seen = picture(QString());
        const SheetLayout &layout = m_view->layout();
        const int row = layout.rowAt(m_view->contentY() + 600);
        const int line = qRound(layout.top(row) - m_view->contentY()) + Letters;
        const auto darkest = [&seen, line](int x) {
            int at = line;
            for (int y = line - 5; y <= line + 3; ++y)
                if (qGray(seen.pixel(x, y)) < qGray(seen.pixel(x, at)))
                    at = y;
            return at;
        };
        const int beside = darkest(3), inCells = darkest(Numbers + 300);
        QVERIFY(beside < line);
        QVERIFY2(qAbs(beside - inCells) <= 1, qPrintable(QStringLiteral("%1 %2").arg(beside).arg(inCells)));
    }

    void switchesSheets()
    {
        open(QStringLiteral("large.xlsx"));
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 10000);
        set("contentX", 300);
        set("contentY", 30000);
        QTRY_VERIFY(sharp());
        m_document->setCurrentSheet(1);
        QCOMPARE(m_document->currentSheet(), 1);
        QTRY_COMPARE(m_view->sheet(), 1);
        QTRY_COMPARE(int(get("contentY")), Header); // the header stays away
        QCOMPARE(int(get("contentX")), 0);
        QVERIFY(m_view->frozenSize().isEmpty());
        QTRY_VERIFY(sharp());
        const QImage seen = picture(QStringLiteral("sheet-2"));
        QVERIFY(ink(seen, QRect(Numbers, Letters, 300, 100)) > 0.01);
        // Back: at the same place
        m_document->setCurrentSheet(0);
        QTRY_COMPARE(m_view->sheet(), 0);
        QTRY_COMPARE(int(get("contentY")), 30000);
        QCOMPARE(int(get("contentX")), 300);
        QTRY_VERIFY(sharp());
        QVERIFY(!QFile::exists(m_marker));
        // Quickly: only the last one counts
        m_document->setCurrentSheet(1);
        m_document->setCurrentSheet(3);
        m_document->setCurrentSheet(0);
        m_document->setCurrentSheet(3);
        m_document->setCurrentSheet(7);
        QCOMPARE(m_document->currentSheet(), 3);
        QTRY_COMPARE(m_view->sheet(), 3);
        QTest::qWait(300);
        QCOMPARE(m_view->sheet(), 3);
        QCOMPARE(m_document->currentSheet(), 3);
        QTRY_VERIFY(sharp());
        QVERIFY(ink(picture(QStringLiteral("sheet-empty")), QRect(Numbers + 5, Letters + 5, 60, 10)) < 0.01);
    }

    // Rows whose height the file doesn't tell grow when the engine measures their text
    void growingRows()
    {
        open(QStringLiteral("large.xlsx"), 2.5);
        QTRY_COMPARE(m_view->sheet(), 2);
        const int rows = m_view->rowCount();
        QTRY_VERIFY_WITH_TIMEOUT(sharp() && get("contentY") > 1000, 5000);
        QTest::qWait(300); // what is near has been measured too
        QVERIFY(ink(picture(QStringLiteral("sheet-growing")), QRect(Numbers, 100, 480, 1000)) > 0.02);
        const int height = m_view->sheetHeight();

        // Upwards, where nothing has been measured: what is seen stays, though the rows above grow
        set("contentY", get("contentY") - 7000);
        QTest::qWait(0);
        const int row = m_view->layout().rowAt(m_view->contentY());
        QTRY_VERIFY(sharp());
        QTest::qWait(500);
        QVERIFY(sharp());
        QVERIFY(m_view->sheetHeight() > height);
        QCOMPARE(m_view->rowCount(), rows);
        QCOMPARE(m_view->layout().rowAt(m_view->contentY() + 1), row);

        // All of it once: then the heights stay
        for (int y = 0; y < get("contentHeight"); y += 800) {
            set("contentY", y);
            QTest::qWait(5);
            QTRY_VERIFY(sharp());
        }
        QTest::qWait(300);
        const int all = m_view->sheetHeight();
        set("contentY", 0);
        QTest::qWait(300);
        QTRY_VERIFY(sharp());
        QCOMPARE(m_view->sheetHeight(), all);
    }

    void returns()
    {
        open(QStringLiteral("large.xlsx"), 0.5);
        QTRY_VERIFY(get("contentY") > 1000);
        QCOMPARE(int(get("contentY")), Header + qRound(m_view->sheetHeight() * 0.5));
        QTRY_COMPARE(told().size(), 1);
        QVERIFY(qAbs(told().last().toDouble() - 0.5) < 0.0001);
        m_document->setCurrentSheet(1);
        QTRY_COMPARE(m_view->sheet(), 1);
        QTRY_COMPARE(told().last().toDouble(), 1.0);
        set("contentY", 500);
        QVERIFY(QMetaObject::invokeMethod(place(), "save"));
        const double left = told().last().toDouble();
        QVERIFY(left > 1 && left < 2);
        cleanup();

        open(QStringLiteral("large.xlsx"), left);
        QTRY_COMPARE(m_view->sheet(), 1);
        QTRY_COMPARE(int(get("contentY")), 500);
        cleanup();

        // The sheet is gone
        open(QStringLiteral("sample.xlsx"), 40.25);
        QTest::qWait(300);
        QCOMPARE(m_view->sheet(), 0);
        QCOMPARE(int(get("contentY")), 0);
    }

    void doubleTap()
    {
        open(QStringLiteral("large.xlsx"));
        set("contentX", 400);
        set("contentY", 30000);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
        const QPoint tap(300, 600);
        const QPointF place = placeOn(tap);
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_COMPARE(m_view->zoom(), 2.0);
        QTRY_VERIFY(!m_view->zooming());
        near(placeOn(tap), place);
        QTRY_VERIFY(sharp());
        QVERIFY(ink(picture(QStringLiteral("sheet-tapped")), QRect(Numbers, 100, 480, 1000)) > 0.02);
        QTest::qWait(600); // not a triple tap
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_COMPARE(m_view->zoom(), 1.0);
        QTRY_VERIFY(!m_view->zooming());
        near(placeOn(tap), place);
    }

    void pinch()
    {
        open(QStringLiteral("large.xlsx"));
        set("contentX", 1200); // the edge would stop it
        set("contentY", 30000);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
        QTest::qWait(300);
        m_drawn.clear();
        const QPointF middle(300, 600);
        const QPointF place = placeOn(middle);
        QTouchDevice *device = QTest::createTouchDevice();
        const auto finger = [&middle](int side, int apart) { return (middle + QPointF(0, side * apart)).toPoint(); };
        QTest::touchEvent(m_window.data(), device).press(0, finger(-1, 200), m_window.data());
        QTest::qWait(30);
        QTest::touchEvent(m_window.data(), device).move(0, finger(-1, 200), m_window.data()).press(1, finger(1, 200), m_window.data());
        for (int apart = 198; apart >= 60; apart -= 3) {
            QTest::touchEvent(m_window.data(), device).move(0, finger(-1, apart), m_window.data())
                    .move(1, finger(1, apart), m_window.data());
            QTest::qWait(5);
        }
        QVERIFY(m_view->zooming());
        QVERIFY2(m_view->zoom() >= 0.4 && m_view->zoom() < 0.6, qPrintable(QString::number(m_view->zoom())));
        QVERIFY(m_drawn.isEmpty()); // nothing for the sizes on the way
        QVERIFY(ink(picture(QStringLiteral("sheet-pinching")), QRect(Numbers, 400, 480, 400)) > 0.01); // not white
        QTest::touchEvent(m_window.data(), device).release(0, finger(-1, 60), m_window.data())
                .release(1, finger(1, 60), m_window.data());
        QTRY_VERIFY(!m_view->zooming());
        QTRY_VERIFY(sharp());
        near(placeOn(middle), place);
        picture(QStringLiteral("sheet-pinched"));
    }

    // Far down, the cells don't change place by fractions of a pixel: all zoom steps draw
    void zoomSteps()
    {
        open(QStringLiteral("sample.xlsx"));
        for (double zoom : {0.4, 0.77, 1.31, 2.9, 4.0}) {
            m_view->setZoom(zoom);
            QTRY_VERIFY_WITH_TIMEOUT(sharp(), 5000);
            QVERIFY(ink(picture(QStringLiteral("sheet-zoom-%1").arg(zoom)), QRect(Numbers, Header + Letters, 480, 900)) > 0.001);
        }
        // Frozen parts too large for the screen scroll along: never more than the greater part
        QVERIFY(m_view->frozenSize().width() <= 0.6 * m_view->width());
    }

    // What is typed into a cell is drawn at once; and a point finds its cell
    void edits()
    {
        open(QStringLiteral("large.xlsx"));
        m_document->setCurrentSheet(3); // Empty
        QTRY_COMPARE_WITH_TIMEOUT(m_view->sheet(), 3, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 10000);
        const QRectF cells = m_view->cellsRect(1, 2, 2, 2); // B3 and C3
        QVERIFY(cells.width() > 20 && cells.height() > 10);
        QCOMPARE(m_view->cellAt(cells.left() + 2, cells.top() + 2), QPoint(1, 2));
        QCOMPARE(m_view->cellAt(cells.right() - 2, cells.bottom() - 2), QPoint(2, 2));
        QCOMPARE(m_view->cellAt(-50, -50), QPoint(0, 0));
        QVERIFY(m_view->cellsRect(-1, 0, 0, 0).isEmpty());
        QVERIFY(m_view->cellsRect(100000, 0, 100000, 0).isEmpty());
        // On the screen: scrolled
        QCOMPARE(m_view->cellsOn(1, 2, 2, 2), cells);
        QCOMPARE(m_view->cellOn(cells.left() + 2, cells.top() + 2), QPoint(1, 2));
        set("contentY", 400);
        QTRY_VERIFY(m_view->contentY() > 0);
        const double scrolled = m_view->contentY();
        QCOMPARE(m_view->cellsOn(1, 2, 2, 2), cells.translated(0, -scrolled));
        QCOMPARE(m_view->cellOn(cells.left() + 2, cells.top() + 2 - scrolled), QPoint(1, 2));
        set("contentY", 0);
        QTRY_COMPARE(m_view->contentY(), 0.0);
        const QRect area = cells.translated(Numbers, Header + Letters).toRect().adjusted(2, 2, -2, -2);
        QVERIFY(ink(picture(QStringLiteral("empty")), area) < 0.01);
        m_document->setEditing(true);
        m_document->selectCells(1, 2, 1, 2);
        m_document->setCellText(QStringLiteral("WWWWWWWWWWWWWWWW"));
        QTRY_VERIFY(m_document->modified());
        QTRY_VERIFY_WITH_TIMEOUT(sharp() && ink(picture(QStringLiteral("typed")), area) > 0.02, 10000);
        m_document->undo();
        QTRY_VERIFY_WITH_TIMEOUT(sharp() && ink(picture(QStringLiteral("undone")), area) < 0.01, 10000);
    }

    // Frozen rows and columns stay where they are on the screen
    void frozenCells()
    {
        open(QStringLiteral("large.xlsx"));
        QTRY_VERIFY_WITH_TIMEOUT(sharp(), 10000);
        const QSizeF frozen = m_view->frozenSize();
        QVERIFY(frozen.width() > 20 && frozen.height() > 20);
        const QRectF first = m_view->cellsRect(0, 0, 0, 0);
        set("contentX", 300);
        set("contentY", 900);
        QTRY_VERIFY(m_view->contentX() > 0 && m_view->contentY() > 0);
        QCOMPARE(m_view->cellsOn(0, 0, 0, 0), first);
        QCOMPARE(m_view->cellOn(first.center().x(), first.center().y()), QPoint(0, 0));
        // Beyond them, scrolled
        const QPoint later = m_view->cellOn(frozen.width() + 5, frozen.height() + 5);
        QVERIFY(later.x() > 0 && later.y() > 0);
        const QRectF there = m_view->cellsOn(later.x(), later.y(), later.x(), later.y());
        QVERIFY(there.contains(QPointF(frozen.width() + 5, frozen.height() + 5)));
    }

    void cleanupTestCase()
    {
        m_window.reset();
        QVERIFY(m_document->stop(Timeout));
    }

private:
    // On a new page, as in the app
    void open(const QString &file, double start = 0)
    {
        m_window.reset(new QQuickView);
        m_window->rootContext()->setContextProperty(QStringLiteral("openDocument"), m_document.data());
        m_id = m_document->open(QStringLiteral(PAYLOAD_DIR "/samples/") + file);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
        QQmlComponent *component = new QQmlComponent(m_window->engine(), m_window.data());
        component->setData(Page, QUrl::fromLocalFile(m_home.filePath(QStringLiteral("test.qml"))));
        QObject *root = component->create();
        QVERIFY2(root, qPrintable(component->errorString()));
        m_window->setContent(QUrl(), component, root);
        m_window->resize(Screen);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.data()));
        m_view = root->findChild<SheetView *>(QStringLiteral("view"));
        m_flickable = root->findChild<QObject *>(QStringLiteral("flickable"));
        QVERIFY(m_view && m_flickable && place());
        place()->setProperty("start", start);
        QTest::qWait(50);
    }

    QObject *place() const { return m_window->rootObject()->findChild<QObject *>(QStringLiteral("place")); }
    double get(const char *name) const { return m_flickable->property(name).toDouble(); }
    void set(const char *name, double value) { m_flickable->setProperty(name, value); }

    QVariantList told() const
    {
        const QVariant value = place()->property("told");
        return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant().toList() : value.toList();
    }

    QVector<TileKey> visible() const
    {
        const QSizeF frozen = m_view->frozenSize();
        const QPointF scroll(m_view->contentX(), m_view->contentY());
        const SheetLayout &layout = m_view->layout();
        QVector<TileKey> seen = layout.tiles(QRectF(scroll + QPointF(frozen.width(), frozen.height()),
                                                    QSizeF(m_view->width() - frozen.width(), m_view->height() - frozen.height())));
        seen += layout.tiles(QRectF(0, scroll.y() + frozen.height(), frozen.width(), m_view->height() - frozen.height()));
        seen += layout.tiles(QRectF(scroll.x() + frozen.width(), 0, m_view->width() - frozen.width(), frozen.height()));
        return seen;
    }

    bool sharp() const { return m_view->isSharp(); }

    // What is at that point of the screen
    QPointF placeOn(const QPointF &point) const
    {
        return m_view->placeAt(get("contentX") + point.x() - Numbers, get("contentY") + point.y() - Header - Letters);
    }

    void near(const QPointF &now, const QPointF &then) const
    {
        const QPointF apart = m_view->pointOf(now) - m_view->pointOf(then);
        QVERIFY2(qAbs(apart.x()) <= 12 && qAbs(apart.y()) <= 12,
                 qPrintable(QStringLiteral("%1 %2").arg(apart.x()).arg(apart.y())));
    }

    QImage picture(const QString &name)
    {
        QTest::qWait(150); // some frames, for the textures
        const auto result = m_window->rootObject()->property("width").isValid()
                ? static_cast<QQuickItem *>(m_window->rootObject())->grabToImage() : QSharedPointer<QQuickItemGrabResult>();
        QSignalSpy ready(result.data(), &QQuickItemGrabResult::ready);
        ready.wait(5000);
        const QString folder = qEnvironmentVariable("PICTURES");
        if (!folder.isEmpty() && !name.isEmpty())
            result->image().save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
        return result->image();
    }

    QTemporaryDir m_home;
    QString m_marker;
    QScopedPointer<DocumentController> m_document;
    QScopedPointer<QQuickView> m_window;
    QPointer<SheetView> m_view;
    QObject *m_flickable = nullptr;
    QVector<TileKey> m_drawn;
    int m_id = 0;
};

QTEST_MAIN(TestSheetView)
#include "tst_sheetview.moc"
