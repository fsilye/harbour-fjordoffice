// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// DocumentView in a Flickable, as on the app's page but without Silica: opens documents with the
// engine, scrolls, and looks at the picture. With $PICTURES set, keeps the pictures there.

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

    const char Page[] = R"(
import QtQuick 2.6
import FjordOffice 1.0

Flickable {
    id: flickable
    objectName: "flickable"
    width: 540; height: 1170
    contentHeight: content.height
    Rectangle { width: parent.width; height: content.height; color: "yellow" } // as light as paper: not ink
    Column {
        id: content
        width: parent.width
        Item { width: 1; height: 100 }
        DocumentView {
            objectName: "view"
            width: parent.width
            document: openDocument
            spacing: 12
            visibleTop: flickable.contentY - y
            visibleHeight: flickable.height
            onMoved: if (flickable.contentY > y) flickable.contentY = Math.round(y + top)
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
        m_window.reset(new QQuickView);
        m_window->rootContext()->setContextProperty(QStringLiteral("openDocument"), m_document.data());
        QQmlComponent *component = new QQmlComponent(m_window->engine(), m_window.data());
        component->setData(Page, QUrl());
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

    // From Apache POI's test files: curves of 70 km, some without a length. Core would divide them for ever
    void endlessCurves()
    {
        m_id = m_document->open(QStringLiteral(SOURCE_DIR "/files/missing-moveto.ppt"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
        QTRY_VERIFY_WITH_TIMEOUT(m_drawn.size() >= 3, 10000);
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
    void open(const QString &file)
    {
        m_id = m_document->open(QStringLiteral(PAYLOAD_DIR "/samples/") + file);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, Timeout);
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
