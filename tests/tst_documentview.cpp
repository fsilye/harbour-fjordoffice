// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// DocumentView in a Flickable, as on the app's page but without Silica: opens documents with the
// engine, scrolls, and looks at the picture. With $PICTURES set, keeps the pictures there.

#include "view/DocumentView.h"
#include "view/DocumentInput.h"
#include "view/SelectionView.h"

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

    const char Page[] = R"(
import QtQuick 2.6
import FjordOffice 1.0

Flickable {
    id: flickable
    objectName: "flickable"
    width: 540; height: 1170
    contentWidth: view.width
    contentHeight: content.height
    Rectangle { width: parent.width; height: content.height; color: "yellow" } // as light as paper: not ink
    DocumentZoom {
        objectName: "zoom"
        width: flickable.contentWidth; height: flickable.contentHeight
        flickable: flickable
        view: view
        holdable: openDocument.canEdit
        onHeld: selection.begin(place)
        onHoldMoved: selection.drag(x, y)
        onHoldEnded: selection.end()
    }
    DocumentPlace {
        objectName: "place"
        property var told: []
        property int arrivals
        flickable: flickable
        view: view
        document: openDocument
        ready: openDocument.state === DocumentController.Ready
        onArrived: ++arrivals
        onLeft: told = told.concat([at])
    }
    Column {
        id: content
        Item { width: 1; height: 100 }
        DocumentView {
            id: view
            objectName: "view"
            width: implicitWidth
            pageWidth: flickable.width
            document: openDocument
            spacing: 12
            visibleArea: Qt.rect(flickable.contentX, flickable.contentY - y, flickable.width, flickable.height)
        }
    }
    TextSelection {
        id: selection
        objectName: "selection"
        x: view.x
        y: content.y + view.y
        width: view.width
        height: view.height
        document: openDocument
        view: view
        flickable: flickable
        color: Qt.rgba(0, 0, 1, 0.4)
    }
}
)";

    // Of the pixels in the area, the share that is darker than paper
    double ink(const QImage &picture, const QRect &area)
    {
        int dark = 0;
        for (int y = area.top(); y <= area.bottom(); ++y)
            for (int x = area.left(); x <= area.right(); ++x)
                dark += qGray(picture.pixel(x, y)) < 200;
        return double(dark) / (area.width() * area.height());
    }
}

class TestDocumentView : public QObject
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
        qmlRegisterType<DocumentView>("FjordOffice", 1, 0, "DocumentView");
        qmlRegisterType<DocumentInput>("FjordOffice", 1, 0, "DocumentInput");
        qmlRegisterType<SelectionView>("FjordOffice", 1, 0, "SelectionView");
        m_window.reset(new QQuickView);
        m_window->rootContext()->setContextProperty(QStringLiteral("openDocument"), m_document.data());
        QQmlComponent *component = new QQmlComponent(m_window->engine(), m_window.data());
        // The app's own components, away from their neighbours that need Silica
        for (const QString &name : {QStringLiteral("/DocumentZoom.qml"), QStringLiteral("/DocumentPlace.qml"),
                                     QStringLiteral("/TextSelection.qml")})
            QVERIFY(QFile::copy(QStringLiteral(SOURCE_DIR "/../qml/components") + name, m_home.path() + name));
        component->setData(Page, QUrl::fromLocalFile(m_home.filePath(QStringLiteral("test.qml"))));
        m_flickable = qobject_cast<QQuickItem *>(component->create());
        QVERIFY2(m_flickable, qPrintable(component->errorString()));
        m_window->setContent(QUrl(), component, m_flickable);
        m_window->setResizeMode(QQuickView::SizeRootObjectToView);
        m_window->resize(Screen);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.data()));
        m_view = m_flickable->findChild<DocumentView *>(QStringLiteral("view"));
        QVERIFY(m_view);
        connect(m_document.data(), &DocumentController::tileDrawn, this, [this](const TileKey &tile) { m_drawn.append(tile); });
    }

    void init()
    {
        m_drawn.clear();
        m_view->setZoom(1);
        m_flickable->setProperty("contentX", 0);
        m_flickable->setProperty("contentY", 0);
        QTest::qWait(0);
    }

    void cleanup()
    {
        m_document->close(m_id);
        QCOMPARE(m_view->implicitHeight(), 0.0);
        QCOMPARE(m_view->currentPage(), -1);
        m_window->resize(Screen);
    }

    void shows_data()
    {
        QTest::addColumn<QString>("file");
        QTest::newRow("docx") << QStringLiteral("sample.docx");
        QTest::newRow("pptx") << QStringLiteral("sample.pptx");
        QTest::newRow("pdf") << QStringLiteral("sample.pdf");
    }

    void shows()
    {
        QFETCH(QString, file);
        open(file);
        QTRY_VERIFY_WITH_TIMEOUT(!m_drawn.isEmpty() && m_drawn.first().page == 0, Timeout);
        QTRY_VERIFY_WITH_TIMEOUT(ink(picture(QStringLiteral("first-") + file), QRect(0, 100, 540, 300)) > 0.005, 5000);
        QCOMPARE(m_view->currentPage(), m_document->pageCount() > 1 && file.endsWith(QLatin1String("pptx")) ? 1 : 0);
        const QImage seen = picture(QString());
        QCOMPARE(seen.size(), Screen);
        QCOMPARE(seen.pixel(270, 50), qRgb(255, 255, 0)); // the header's place
        QVERIFY(seen.pixel(2, 102) != qRgb(255, 255, 0)); // the page's corner
    }

    void scrolls()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QCOMPARE(m_document->pageCount(), 94);
        QCOMPARE(int(m_view->implicitHeight()), 94 * 764 + 93 * 12);
        QTest::qWait(200);
        QVERIFY(m_drawn.size() < 10); // only what is near

        // Through the whole document in 2 seconds: the interface never waits for a page
        QElapsedTimer turn;
        int longest = 0;
        m_drawn.clear();
        const double end = m_flickable->property("contentHeight").toDouble() - Screen.height();
        for (int i = 1; i <= 125; ++i) {
            turn.start();
            m_flickable->setProperty("contentY", qRound(end * i / 125));
            QCoreApplication::processEvents();
            longest = qMax(longest, int(turn.elapsed()));
            QTest::qWait(16);
        }
        qInfo() << "longest turn while scrolling:" << longest << "ms," << m_drawn.size() << "pages drawn, each"
                << m_document->drawingTime() << "ms, at most" << m_document->longestDrawingTime();
        QVERIFY(longest < 100);
        QCOMPARE(m_view->currentPage(), 93);
        QTRY_VERIFY_WITH_TIMEOUT(ink(picture(QStringLiteral("last")), QRect(0, 100, 540, 500)) > 0.005, 5000);
        QTRY_VERIFY(!QFile::exists(m_marker));

        // Back a little: it is all there already
        QTest::qWait(500);
        m_drawn.clear();
        m_flickable->setProperty("contentY", qRound(end) - 300);
        QTest::qWait(300);
        QVERIFY(m_drawn.size() <= 2);
    }

    void noTileTwice()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QTest::qWait(300);
        m_drawn.clear();
        for (int y = 0; y < 8000; y += 40) {
            m_flickable->setProperty("contentY", y);
            QTest::qWait(5);
        }
        QTest::qWait(300);
        QSet<TileKey> different;
        for (const TileKey &tile : m_drawn)
            different.insert(tile);
        QCOMPARE(m_drawn.size(), different.size());
        QVERIFY(different.size() >= 8);
    }

    // Opened again: at the place it was left at, also when that is laid out late
    void returns_data()
    {
        QTest::addColumn<double>("start");
        QTest::addColumn<double>("there");
        QTest::newRow("middle") << 60.5 << 60.5;
        // It has become shorter: the end. The last screen starts in page 93
        const double top = 94 * 764 + 93 * 12 - Screen.height();
        QTest::newRow("beyond") << 500.0 << 92 + (top - 92 * (764 + 12)) / 764;
    }

    void returns()
    {
        QFETCH(double, start);
        QFETCH(double, there);
        QObject *place = startAt(start);
        open(QStringLiteral("long.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(place->property("arrivals").toInt(), 1, Timeout);
        const auto now = [this] {
            return m_view->placeAt(0, m_flickable->property("contentY").toDouble() - m_view->y()).y();
        };
        QVERIFY2(qAbs(now() - there) < 0.01, qPrintable(QString::number(now())));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QTest::qWait(100);
        QVERIFY(qAbs(now() - there) < 0.01);

        // Tells where it was left, once
        place->setProperty("told", QVariantList());
        for (int y = 5000; y <= 8000; y += 500) {
            m_flickable->setProperty("contentY", y);
            QTest::qWait(20);
        }
        QVERIFY(told(place).isEmpty());
        QTRY_COMPARE(told(place).size(), 1);
        QVERIFY(qAbs(told(place).first().toDouble() - now()) < 0.001);
        m_flickable->setProperty("contentY", 40);
        QVERIFY(QMetaObject::invokeMethod(place, "save"));
        QVERIFY(QMetaObject::invokeMethod(place, "save"));
        QCOMPARE(told(place).size(), 2);
        QCOMPARE(told(place).last().toDouble(), 0.0); // the header: the beginning
    }

    // As the contents list and links do, and back again
    void goes()
    {
        QObject *place = startAt(0);
        open(QStringLiteral("contents.pdf"));
        QTest::qWait(100);
        const auto y = [this] { return m_flickable->property("contentY").toDouble() - m_view->y(); };
        const auto go = [place](double at) { QMetaObject::invokeMethod(place, "go", Q_ARG(QVariant, at)); };
        place->setProperty("topInset", 50);
        QVERIFY(!place->property("canGoBack").toBool());
        go(4);
        QVERIFY(qAbs(m_view->placeAt(0, y()).y() - 4) < 0.002);
        go(2.25);
        QVERIFY(qAbs(m_view->placeAt(0, y() + 50).y() - 2.25) < 0.002); // below what is over the screen's edge
        QCOMPARE(place->property("arrivals").toInt(), 2);
        go(7.9); // the last screen
        QCOMPARE(m_flickable->property("contentY").toDouble(),
                 m_flickable->property("contentHeight").toDouble() - m_flickable->height());
        QVERIFY(QMetaObject::invokeMethod(place, "back"));
        QVERIFY(qAbs(m_view->placeAt(0, y() + 50).y() - 2.25) < 0.005);
        QVERIFY(QMetaObject::invokeMethod(place, "back"));
        QVERIFY(qAbs(m_view->placeAt(0, y()).y() - 4) < 0.005);
        QVERIFY(QMetaObject::invokeMethod(place, "back"));
        QCOMPARE(m_flickable->property("contentY").toDouble(), 0.0); // with the header
        QVERIFY(!place->property("canGoBack").toBool());
        QVERIFY(QMetaObject::invokeMethod(place, "back"));
        place->setProperty("topInset", 0);
        QVERIFY(QMetaObject::invokeMethod(place, "save")); // not in the next test
    }

    void startsAtTop()
    {
        QObject *place = startAt(0);
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QTest::qWait(1200);
        QCOMPARE(place->property("arrivals").toInt(), 0);
        QCOMPARE(m_flickable->property("contentY").toInt(), 0);
        QVERIFY(told(place).isEmpty());
    }

    void turned()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        m_flickable->setProperty("contentY", 100 + 20 * (764 + 12) + 382); // the middle of page 21
        QTest::qWait(100);
        m_window->resize(Screen.transposed());
        QTRY_COMPARE(int(m_view->width()), Screen.height());
        const int height = qRound(1170 * 297.0 / 210.0);
        const int middle = 100 + 20 * (height + 12) + height / 2;
        QVERIFY(qAbs(m_flickable->property("contentY").toInt() - middle) <= 2);
        QTRY_VERIFY_WITH_TIMEOUT(ink(picture(QStringLiteral("turned")), QRect(0, 0, 1170, 540)) > 0.005, 5000);
        // And back, where the whole document is shorter
        m_window->resize(Screen);
        QTRY_COMPARE(int(m_view->width()), Screen.width());
        QTest::qWait(500);
        QVERIFY(qAbs(m_flickable->property("contentY").toInt() - (100 + 20 * (764 + 12) + 382)) <= 2);
    }

    void pinch()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        m_flickable->setProperty("contentY", 5000);
        QTest::qWait(300);
        m_drawn.clear();
        const QPointF middle(200, 600);
        const QPointF place = placeOn(middle);
        QTouchDevice *device = QTest::createTouchDevice();
        const auto finger = [&middle](int side, int apart) { return (middle + QPointF(side * apart, 0)).toPoint(); };
        QTest::touchEvent(m_window.data(), device).press(0, finger(-1, 40), m_window.data());
        QTest::qWait(30); // Qt puts touches of the same frame together
        QTest::touchEvent(m_window.data(), device).move(0, finger(-1, 40), m_window.data()).press(1, finger(1, 40), m_window.data());
        for (int apart = 42; apart <= 120; apart += 2) {
            QTest::touchEvent(m_window.data(), device).move(0, finger(-1, apart), m_window.data())
                    .move(1, finger(1, apart), m_window.data());
            QTest::qWait(5);
        }
        QVERIFY(m_view->zooming());
        QVERIFY2(m_view->zoom() > 2 && m_view->zoom() < 3.1, qPrintable(QString::number(m_view->zoom())));
        for (const TileKey &tile : m_drawn)
            QCOMPARE(tile.pageSize.width(), Screen.width()); // nothing for the sizes on the way
        // Stretched meanwhile, not white
        QVERIFY(ink(picture(QStringLiteral("pinching")), QRect(0, 0, 540, 1170)) > 0.01);
        near(placeOn(middle), place, 12);
        QTest::touchEvent(m_window.data(), device).release(0, finger(-1, 120), m_window.data())
                .release(1, finger(1, 120), m_window.data());
        QTRY_VERIFY(!m_view->zooming());
        QTRY_VERIFY(sharp());
        near(placeOn(middle), place, 12);
        QVERIFY(ink(picture(QStringLiteral("pinched")), QRect(0, 0, 540, 1170)) > 0.01);
    }

    void doubleTap()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        m_flickable->setProperty("contentY", 5000);
        QTest::qWait(300);
        const QPoint tap(400, 500);
        const QPointF place = placeOn(tap);
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_COMPARE(m_view->zoom(), 2.5);
        QTRY_VERIFY(!m_view->zooming());
        near(placeOn(tap), place, 3);
        QCOMPARE(m_view->width(), 1350.0);
        QTRY_VERIFY(sharp());
        picture(QStringLiteral("tapped"));

        // Across the page and to the next: what isn't sharp yet shows the page at zoom 1
        m_flickable->setProperty("contentX", 800);
        m_flickable->setProperty("contentY", m_flickable->property("contentY").toInt() + 1000);
        QTRY_VERIFY(sharp());

        QTest::qWait(600); // not a triple tap
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_COMPARE(m_view->zoom(), 1.0);
        QTRY_VERIFY(!m_view->zooming());
        QCOMPARE(m_flickable->property("contentX").toInt(), 0);
        QCOMPARE(m_view->width(), 540.0);
    }

    // The same place of a page, small and sharply enlarged, has the same shapes
    void sharpPicture()
    {
        open(QStringLiteral("sample.pdf"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QTRY_VERIFY(sharp());
        const QImage small = picture(QString()).copy(0, 100, 270, 535).scaled(1080, 2140, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_view->setZoom(4);
        m_flickable->setProperty("contentY", 100);
        QTRY_VERIFY(sharp());
        QTest::qWait(300);
        const QImage large = picture(QStringLiteral("sharp"));
        qint64 difference = 0;
        for (int y = 0; y < 1170; ++y)
            for (int x = 0; x < 540; ++x)
                difference += qAbs(qGray(large.pixel(x, y)) - qGray(small.pixel(x, y)));
        const double mean = double(difference) / (540 * 1170);
        qInfo() << "mean difference" << mean;
        QVERIFY(mean > 0.2 && mean < 15);
        // The whole way down at the highest zoom, with bounded memory
        m_view->setZoom(5);
        for (int y = 0; y < 12000; y += 400) {
            m_flickable->setProperty("contentY", y);
            QTest::qWait(30);
        }
        QTRY_VERIFY(sharp());
    }

    // From Apache POI's test files: curves of 70 km, some without a length. Core would divide them for ever
    void endlessCurves()
    {
        m_id = m_document->open(QStringLiteral(SOURCE_DIR "/files/missing-moveto.ppt"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
        QTRY_VERIFY_WITH_TIMEOUT(m_drawn.size() >= 3, 10000);
    }

    // A finger held on the text selects words, and moved selects more; a handle moves an end
    void selects()
    {
        open(QStringLiteral("long.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QTRY_VERIFY(sharp());
        QObject *selection = m_flickable->findChild<QObject *>(QStringLiteral("selection"));
        SelectionView *marks = m_flickable->findChild<SelectionView *>();
        QVERIFY(selection && marks);
        QTouchDevice *device = QTest::createTouchDevice();
        const QPoint finger(200, 300);
        QTest::touchEvent(m_window.data(), device).press(0, finger, m_window.data());
        QTest::qWait(300);
        QVERIFY(!m_document->hasSelection()); // not yet
        QTRY_VERIFY_WITH_TIMEOUT(m_document->hasSelection(), 2000);
        QVERIFY(selection->property("dragging").toBool());
        QVERIFY(marks->hasStart() && marks->hasEnd());
        QCOMPARE(marks->startTop().y(), marks->endTop().y()); // a word
        const QPointF inView = m_view->mapFromItem(m_window->contentItem(), finger);
        QVERIFY(marks->startTop().x() <= inView.x() && marks->endTop().x() >= inView.x());
        QVERIFY(marks->startTop().y() <= inView.y() && marks->startBottom().y() >= inView.y());
        // Picture: the word is marked
        const QImage marked = picture(QStringLiteral("selected"));
        const QPoint middle = m_view->mapToItem(m_window->contentItem(), (marks->startBottom() + marks->endTop()) / 2).toPoint();
        QVERIFY(qBlue(marked.pixel(middle)) > qRed(marked.pixel(middle)) + 40);
        for (int y = 300; y <= 500; y += 20) {
            QTest::touchEvent(m_window.data(), device).move(0, QPoint(300, y), m_window.data());
            QTest::qWait(10);
        }
        QTRY_VERIFY(marks->endBottom().y() > m_view->mapFromItem(m_window->contentItem(), QPointF(300, 480)).y());
        QCOMPARE(m_flickable->property("contentY").toInt(), 0); // the page stayed
        QTest::touchEvent(m_window.data(), device).release(0, QPoint(300, 500), m_window.data());
        QTRY_VERIFY(!selection->property("dragging").toBool());
        QVERIFY(m_document->hasSelection());
        const double start = marks->startTop().y();

        // The end's handle hangs below its line; up by four lines
        const QPointF grip = m_view->mapToItem(m_window->contentItem(), marks->endBottom() + QPointF(0, 12));
        const double line = marks->endBottom().y() - marks->endTop().y();
        const double end = marks->endTop().y();
        QTest::touchEvent(m_window.data(), device).press(0, grip.toPoint(), m_window.data());
        for (int i = 1; i <= 10; ++i) {
            QTest::touchEvent(m_window.data(), device).move(0, (grip - QPointF(0, i * 0.4 * line)).toPoint(), m_window.data());
            QTest::qWait(10);
        }
        QTest::touchEvent(m_window.data(), device).release(0, (grip - QPointF(0, 4 * line)).toPoint(), m_window.data());
        QTRY_VERIFY(qAbs(marks->endTop().y() - (end - 4 * line)) < line / 2);
        QCOMPARE(marks->startTop().y(), start);
        QCOMPARE(m_flickable->property("contentY").toInt(), 0);

        // Out of the pages, and at the screen's bottom edge it scrolls on
        const QPointF bottom(grip.x(), Screen.height() - 10);
        QTest::touchEvent(m_window.data(), device).press(0, (grip - QPointF(0, 4 * line)).toPoint(), m_window.data());
        QTest::touchEvent(m_window.data(), device).move(0, bottom.toPoint(), m_window.data());
        QTRY_VERIFY(m_flickable->property("contentY").toInt() > 1500);
        QTest::touchEvent(m_window.data(), device).release(0, bottom.toPoint(), m_window.data());
        QTRY_VERIFY(m_document->selection().end.page >= 1);
        const int stopped = m_flickable->property("contentY").toInt();
        QTest::qWait(100);
        QCOMPARE(m_flickable->property("contentY").toInt(), stopped);
    }

    // The keyboard's text goes to the document; the page follows the cursor
    void types()
    {
        open(QStringLiteral("sample.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), Timeout);
        QObject *selection = m_flickable->findChild<QObject *>(QStringLiteral("selection"));
        DocumentInput *input = m_flickable->findChild<DocumentInput *>();
        QVERIFY(selection && input);
        QVERIFY(!input->accepting());
        QVERIFY(!input->inputMethodQuery(Qt::ImEnabled).toBool());
        m_document->setEditing(true);
        // Low on the screen
        const QPointF place = m_view->placeAt(m_view->width() / 2, m_view->mapFromItem(m_window->contentItem(),
                                                                                        QPointF(0, Screen.height() - 40)).y());
        m_document->putCursor(place);
        QTRY_VERIFY(input->accepting());
        QVERIFY(QMetaObject::invokeMethod(selection, "startTyping"));
        QTRY_VERIFY(input->hasActiveFocus());
        QVERIFY(selection->property("typing").toBool());
        QVERIFY(input->inputMethodQuery(Qt::ImEnabled).toBool());
        QVERIFY(!input->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
        QCOMPARE(m_flickable->property("contentY").toInt(), 0);

        const auto send = [input](const QString &commit, const QString &preedit = QString(), int start = 0, int length = 0) {
            QInputMethodEvent event(preedit, {});
            event.setCommitString(commit, start, length);
            QCoreApplication::sendEvent(input, &event);
            return event.isAccepted();
        };
        const QString before = m_document->selection().before;
        QVERIFY(send(QString(), QStringLiteral("S")));
        QVERIFY(send(QString(), QStringLiteral("Sm")));
        QCOMPARE(input->composing(), QStringLiteral("Sm"));
        QVERIFY(send(QStringLiteral("Smørbrød ")));
        QCOMPARE(input->composing(), QString());
        QTRY_COMPARE(input->inputMethodQuery(Qt::ImSurroundingText).toString().left(before.size() + 9),
                     before + QStringLiteral("Smørbrød "));
        QCOMPARE(input->inputMethodQuery(Qt::ImCursorPosition).toInt(), before.size() + 9);
        // Words being composed aren't in it
        QVERIFY(send(QString(), QStringLiteral("o")));
        QTest::qWait(200);
        QCOMPARE(input->inputMethodQuery(Qt::ImCursorPosition).toInt(), before.size() + 9);
        // A tap ends the word, which stays
        QMetaObject::invokeMethod(selection, "finishWord");
        QCOMPARE(input->composing(), QString());
        QTest::keyClick(m_window.data(), Qt::Key_Backspace);
        QTRY_COMPARE(input->inputMethodQuery(Qt::ImCursorPosition).toInt(), before.size() + 9);
        QTest::keyClick(m_window.data(), Qt::Key_X);
        QTRY_COMPARE(input->inputMethodQuery(Qt::ImCursorPosition).toInt(), before.size() + 10);

        // New lines move the cursor below the screen; the page follows
        SelectionView *marks = m_flickable->findChild<SelectionView *>();
        for (int i = 0; i < 8; ++i)
            QTest::keyClick(m_window.data(), Qt::Key_Return);
        QTRY_VERIFY(m_flickable->property("contentY").toInt() > 0);
        QTRY_VERIFY(marks->hasCursor() && marks->mapToItem(m_window->contentItem(), marks->cursorTop()).y() > 0);
        const QPointF cursor = marks->mapToItem(m_window->contentItem(), marks->cursorBottom());
        QVERIFY2(cursor.y() < Screen.height(), qPrintable(QString::number(cursor.y())));

        // Not after editing
        m_document->setEditing(false);
        QTRY_VERIFY(!input->accepting());
        QVERIFY(!input->hasActiveFocus());
        QVERIFY(!send(QStringLiteral("nei")));
    }

    // As if an edit had changed a page that is drawn
    void changedPages()
    {
        open(QStringLiteral("sample.docx"));
        QTRY_VERIFY_WITH_TIMEOUT(m_drawn.size() == 1 && !m_document->layoutPending(), Timeout);
        QTest::qWait(100);
        QCOMPARE(m_drawn.size(), 1);
        emit m_document->pagesChanged({0});
        QTRY_COMPARE(m_drawn.size(), 2);
        QTest::qWait(100);
        QCOMPARE(m_drawn.size(), 2);
    }

    void cleanupTestCase()
    {
        m_window.reset();
        QVERIFY(m_document->stop(Timeout));
    }

private:
    // As on a new page
    QObject *startAt(double start)
    {
        QObject *place = m_flickable->findChild<QObject *>(QStringLiteral("place"));
        place->setProperty("start", start);
        place->setProperty("_waiting", start > 0);
        place->setProperty("arrivals", 0);
        place->setProperty("told", QVariantList());
        return place;
    }

    static QVariantList told(QObject *place)
    {
        const QVariant value = place->property("told");
        return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant().toList() : value.toList();
    }

    void open(const QString &file)
    {
        m_id = m_document->open(QStringLiteral(PAYLOAD_DIR "/samples/") + file);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
    }

    QPointF placeOn(const QPointF &screen) const
    {
        return m_view->placeAt(m_flickable->property("contentX").toDouble() + screen.x(),
                               m_flickable->property("contentY").toDouble() + screen.y() - m_view->y());
    }

    // Within so many pixels of the screen
    void near(const QPointF &a, const QPointF &b, double pixels) const
    {
        const QPointF apart = m_view->pointOf(a) - m_view->pointOf(b);
        QVERIFY2(qAbs(apart.x()) <= pixels && qAbs(apart.y()) <= pixels,
                 qPrintable(QStringLiteral("%1 %2").arg(apart.x()).arg(apart.y())));
    }

    // All tiles on the screen have been drawn in its size
    bool sharp() const
    {
        PageLayout layout;
        layout.set(m_document->pages(), qRound(m_view->pageWidth() * m_view->zoom()), m_view->spacing());
        const QVector<TileKey> tiles = layout.tiles(m_view->visibleArea());
        return !tiles.isEmpty() && std::all_of(tiles.begin(), tiles.end(), [this](const TileKey &tile) { return m_drawn.contains(tile); });
    }

    QImage picture(const QString &name)
    {
        // Not grabWindow(): without a screen that gives nothing
        const QSharedPointer<QQuickItemGrabResult> result = m_flickable->grabToImage();
        if (!result || !QSignalSpy(result.data(), &QQuickItemGrabResult::ready).wait(5000) || result->image().isNull())
            qFatal("no picture");
        const QImage picture = result->image();
        const QString folder = QString::fromLocal8Bit(qgetenv("PICTURES"));
        if (!folder.isEmpty() && !name.isEmpty())
            picture.save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
        return picture;
    }

    QTemporaryDir m_home;
    QString m_marker;
    QScopedPointer<DocumentController> m_document;
    QScopedPointer<QQuickView> m_window;
    QQuickItem *m_flickable = nullptr;
    DocumentView *m_view = nullptr;
    QVector<TileKey> m_drawn;
    int m_id = 0;
};

QTEST_MAIN(TestDocumentView)
#include "tst_documentview.moc"
