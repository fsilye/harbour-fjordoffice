// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's Slides and SlideStrip, without Silica: opens presentations with the engine, swipes
// and looks at the picture. With $PICTURES set, keeps the pictures there.

#include "view/DocumentView.h"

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
    const int StripHeight = 80;

    const char Page[] = R"(
import QtQuick 2.6
import FjordOffice 1.0

Rectangle {
    width: 540; height: 1170
    color: "yellow"
    property int taps
    Slides {
        id: slides
        objectName: "slides"
        width: parent.width
        height: parent.height - 80
        document: openDocument
        onTapped: ++parent.taps
    }
    SlideStrip {
        objectName: "strip"
        anchors.bottom: parent.bottom
        width: parent.width
        height: 80
        document: openDocument
        slide: slides.slide
        spacing: 10
        frameColor: "red"
        onChosen: slides.show(index)
    }
}
)";
}

class TestSlides : public QObject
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
        m_document.reset(new DocumentController(paths));
        qmlRegisterUncreatableType<DocumentController>("FjordOffice", 1, 0, "DocumentController", QString());
        qmlRegisterType<DocumentView>("FjordOffice", 1, 0, "DocumentView");
        for (const QString &name : {QStringLiteral("/DocumentZoom.qml"), QStringLiteral("/Slides.qml"), QStringLiteral("/SlideStrip.qml")})
            QVERIFY(QFile::copy(QStringLiteral(SOURCE_DIR "/../qml/components") + name, m_home.path() + name));
        connect(m_document.data(), &DocumentController::tileDrawn, this, [this](const TileKey &tile) { m_drawn.append(tile); });
    }

    void init()
    {
        m_drawn.clear();
        m_window.reset(new QQuickView);
        m_window->rootContext()->setContextProperty(QStringLiteral("openDocument"), m_document.data());
        QQmlComponent *component = new QQmlComponent(m_window->engine(), m_window.data());
        component->setData(Page, QUrl::fromLocalFile(m_home.filePath(QStringLiteral("test.qml"))));
        QObject *root = component->create();
        QVERIFY2(root, qPrintable(component->errorString()));
        m_window->setContent(QUrl(), component, root);
        m_window->setResizeMode(QQuickView::SizeRootObjectToView);
        m_window->resize(Screen);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.data()));
        m_slides = root->findChild<QQuickItem *>(QStringLiteral("slides"));
        m_strip = root->findChild<QQuickItem *>(QStringLiteral("strip"));
        QVERIFY(m_slides && m_strip);
        m_id = m_document->open(QStringLiteral(PAYLOAD_DIR "/samples/sample.pptx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
        QCOMPARE(m_document->pageCount(), 7);
        QTRY_VERIFY_WITH_TIMEOUT(drawn(0, Screen.width()) && drawn(1, Screen.width()), 10000);
        QTRY_VERIFY(drawn(4, 107)); // in the strip
    }

    void cleanup()
    {
        m_document->close(m_id);
        m_window.reset();
    }

    // The slide that is seen comes first, then its neighbour, and the small ones last
    void order()
    {
        QCOMPARE(m_drawn.at(0).page, 0);
        QCOMPARE(m_drawn.at(0).pageSize.width(), Screen.width());
        QCOMPARE(m_drawn.at(1).page, 1);
        QCOMPARE(m_drawn.at(1).pageSize.width(), Screen.width());
        for (int i = 2; i < m_drawn.size(); ++i)
            QCOMPARE(m_drawn.at(i).pageSize.width(), 107);
        QTest::qWait(300);
        QSet<TileKey> different;
        for (const TileKey &tile : m_drawn)
            different.insert(tile);
        QCOMPARE(m_drawn.size(), different.size());
        const QImage seen = picture(QStringLiteral("slide-first"));
        QCOMPARE(seen.pixel(270, 300), qRgb(255, 255, 0)); // above the slide
        QVERIFY(seen.pixel(270, 545) != qRgb(255, 255, 0)); // it is in the middle
        QVERIFY(seen.pixel(60, 1130) != qRgb(255, 255, 0)); // the strip
        QCOMPARE(seen.pixel(9, 1130), qRgb(255, 0, 0)); // the frame
    }

    void swipes()
    {
        const QImage first = picture(QString()).copy(0, 400, 540, 290);
        swipe(-1);
        QTRY_COMPARE(slide(), 1);
        QVERIFY(picture(QStringLiteral("slide-second")).copy(0, 400, 540, 290) != first);
        QTRY_VERIFY(drawn(2, Screen.width())); // the next one, beforehand
        QVERIFY(!drawn(4, Screen.width()));
        swipe(-1);
        QTRY_COMPARE(slide(), 2);
        swipe(1);
        QTRY_COMPARE(slide(), 1);
        swipe(1);
        QTRY_COMPARE(slide(), 0);
        QVERIFY(picture(QString()).copy(0, 400, 540, 290) == first);
        swipe(1); // the first stays
        QTest::qWait(500);
        QCOMPARE(slide(), 0);
        QCOMPARE(m_slides->property("contentX").toInt(), 0);
    }

    void strip()
    {
        QTest::mouseClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, QPoint(10 + 3 * 107 + 50, Screen.height() - 40));
        QCOMPARE(slide(), 3);
        QTRY_VERIFY(drawn(3, Screen.width()));
        QTest::qWait(300);
        QCOMPARE(m_slides->property("currentIndex").toInt(), 3);
        QCOMPARE(m_slides->property("contentX").toInt(), 3 * Screen.width());
        picture(QStringLiteral("slide-fourth"));
        // The last one isn't in the row until the strip has followed
        QVERIFY(QMetaObject::invokeMethod(m_slides, "show", Q_ARG(QVariant, 99)));
        QCOMPARE(slide(), 6);
        QTRY_VERIFY(drawn(6, 107));
        QVERIFY(m_strip->property("contentX").toInt() > 0);
        QTRY_VERIFY(drawn(6, Screen.width()));
        // To the one beside it
        QVERIFY(QMetaObject::invokeMethod(m_slides, "show", Q_ARG(QVariant, 5)));
        QTRY_COMPARE(m_slides->property("contentX").toInt(), 5 * Screen.width());
        QCOMPARE(slide(), 5);
    }

    void turned()
    {
        QVERIFY(QMetaObject::invokeMethod(m_slides, "show", Q_ARG(QVariant, 4)));
        QTest::qWait(200);
        m_window->resize(Screen.transposed());
        QTRY_COMPARE(int(m_slides->width()), Screen.height());
        QTRY_COMPARE(shownAt(), 0);
        QCOMPARE(slide(), 4);
        const int width = int((Screen.width() - StripHeight) * 16 / 9.0);
        QTRY_VERIFY(drawn(4, width) || drawn(4, width - 1) || drawn(4, width + 1)); // as high as fits
        picture(QStringLiteral("slide-turned"));
        m_window->resize(Screen);
        QTRY_COMPARE(int(m_slides->width()), Screen.width());
        QTRY_COMPARE(shownAt(), 0);
        QTest::qWait(300);
        QCOMPARE(slide(), 4);
        QCOMPARE(shownAt(), 0);
        QCOMPARE(m_slides->property("currentIndex").toInt(), 4);
        swipe(-1);
        QTRY_COMPARE(slide(), 5);
        QCOMPARE(shownAt(), 0);
    }

    void zoomed()
    {
        const QPoint tap(400, 545);
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_VERIFY(m_slides->property("zoomed").toBool() && !m_slides->property("zooming").toBool());
        QTRY_VERIFY(drawn(0, 1350));
        QTest::qWait(400);
        picture(QStringLiteral("slide-zoomed"));
        QCOMPARE(m_window->rootObject()->property("taps").toInt(), 0);
        // A swipe moves the slide now
        swipe(-1);
        QTest::qWait(800);
        QCOMPARE(slide(), 0);
        QCOMPARE(m_slides->property("contentX").toInt(), 0);
        // Out again, and on
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_VERIFY(!m_slides->property("zoomed").toBool() && !m_slides->property("zooming").toBool());
        swipe(-1);
        QTRY_COMPARE(slide(), 1);

        // Zoomed, and another chosen in the strip: that isn't, and neither is this one afterwards
        QTest::qWait(600);
        QTest::mouseDClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, tap);
        QTRY_VERIFY(m_slides->property("zoomed").toBool() && !m_slides->property("zooming").toBool());
        QTest::mouseClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, QPoint(50, Screen.height() - 40));
        QTRY_COMPARE(slide(), 0);
        QTRY_VERIFY(!m_slides->property("zoomed").toBool());
        QTest::qWait(600);
        swipe(-1);
        QTRY_COMPARE(slide(), 1);
        QVERIFY(!m_slides->property("zoomed").toBool());
    }

    void tap()
    {
        QTest::mouseClick(m_window.data(), Qt::LeftButton, Qt::NoModifier, QPoint(270, 545));
        QTRY_COMPARE(m_window->rootObject()->property("taps").toInt(), 1);
        swipe(-1);
        QTest::qWait(700);
        QCOMPARE(m_window->rootObject()->property("taps").toInt(), 1);
    }

    void cleanupTestCase()
    {
        m_window.reset();
        QVERIFY(m_document->stop(Timeout));
    }

private:
    int slide() const { return m_slides->property("slide").toInt(); }

    // How far from the left edge the current slide is; the list moves where its contents start
    int shownAt() const
    {
        const QQuickItem *item = m_slides->property("currentItem").value<QQuickItem *>();
        return item ? int(item->x() - m_slides->property("contentX").toDouble()) : -1;
    }

    bool drawn(int page, int width) const
    {
        return std::any_of(m_drawn.begin(), m_drawn.end(), [page, width](const TileKey &tile) {
            return tile.page == page && tile.pageSize.width() == width;
        });
    }

    // direction: -1 to the left
    void swipe(int direction)
    {
        const QPoint start(270 - direction * 130, 545);
        QTest::mousePress(m_window.data(), Qt::LeftButton, Qt::NoModifier, start);
        for (int i = 1; i <= 10; ++i) {
            QTest::mouseMove(m_window.data(), start + QPoint(direction * i * 26, i / 3));
            QTest::qWait(10);
        }
        QTest::mouseRelease(m_window.data(), Qt::LeftButton, Qt::NoModifier, start + QPoint(direction * 260, 3));
    }

    QImage picture(const QString &name)
    {
        QTest::qWait(150); // some frames, for the textures
        const auto result = m_window->rootObject()->grabToImage();
        QSignalSpy ready(result.data(), &QQuickItemGrabResult::ready);
        ready.wait(5000);
        const QString folder = qEnvironmentVariable("PICTURES");
        if (!folder.isEmpty() && !name.isEmpty())
            result->image().save(folder + QLatin1Char('/') + name + QStringLiteral(".png"));
        return result->image();
    }

    QTemporaryDir m_home;
    QScopedPointer<DocumentController> m_document;
    QScopedPointer<QQuickView> m_window;
    QQuickItem *m_slides = nullptr;
    QQuickItem *m_strip = nullptr;
    QVector<TileKey> m_drawn;
    int m_id = 0;
};

QTEST_MAIN(TestSlides)
#include "tst_slides.moc"
