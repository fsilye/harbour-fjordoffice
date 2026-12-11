// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// DocumentController with the real engine, as the app uses it. The engine starts once per
// process, so the tests share one controller and run in this order.

#include "engine/DocumentController.h"

#include <QFile>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QtTest>

namespace
{
    const int OpenTimeout = 60000;

    QString payload(const char *path)
    {
        return QStringLiteral(PAYLOAD_DIR "/") + QLatin1String(path);
    }

    long residentMb()
    {
        QFile status(QStringLiteral("/proc/self/status"));
        status.open(QIODevice::ReadOnly);
        for (const QByteArray &row : status.readAll().split('\n'))
            if (row.startsWith("VmRSS:"))
                return row.mid(6).simplified().split(' ').first().toLong() / 1024;
        return 0;
    }
}

class TestDocument : public QObject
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
        m_temporary = paths.cache + QStringLiteral("/document");
        m_document.reset(new DocumentController(paths));
    }

    // The engine starts with the first document, and the main thread keeps running
    void interfaceKeepsRunning()
    {
        int turns = 0;
        qint64 longest = 0;
        QElapsedTimer turn;
        QTimer timer;
        connect(&timer, &QTimer::timeout, [&] {
            longest = qMax(longest, turn.restart());
            ++turns;
        });
        QCOMPARE(m_document->state(), DocumentController::Closed);
        const int id = m_document->open(payload("samples/sample.docx"));
        QCOMPARE(m_document->state(), DocumentController::Starting);
        QCOMPARE(m_document->fileName(), QStringLiteral("sample.docx"));
        turn.start();
        timer.start(10);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->kind(), DocumentController::Text);
        QCOMPARE(m_document->pageCount(), 1);
        QVERIFY(m_document->pageSize().width() > 200);
        QVERIFY(turns > 10);
        QVERIFY2(longest < 250, qPrintable(QString::number(longest)));
        m_document->close(id);
        QCOMPARE(m_document->state(), DocumentController::Closed);
    }

    void samples_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("pages");
        QTest::newRow("xlsx") << QStringLiteral("sample.xlsx") << int(DocumentController::Spreadsheet) << 0;
        QTest::newRow("pptx") << QStringLiteral("sample.pptx") << int(DocumentController::Presentation) << 7;
        QTest::newRow("pdf") << QStringLiteral("sample.pdf") << int(DocumentController::Pdf) << 1;
    }

    void samples()
    {
        QFETCH(QString, file);
        QFETCH(int, kind);
        QFETCH(int, pages);
        const int id = m_document->open(payload("samples/") + file);
        QCOMPARE(m_document->state(), DocumentController::Opening);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(int(m_document->kind()), kind);
        qInfo() << m_document->pageCount() << "pages or sheets";
        QVERIFY(pages ? m_document->pageCount() == pages : m_document->pageCount() > 0);
        m_document->close(id);
    }

    // The first pages come first, and the count grows until all are laid out
    void longDocument()
    {
        const int id = m_document->open(payload("samples/long.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->layoutPending());
        const int first = m_document->pageCount();
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), OpenTimeout);
        qInfo() << first << "pages after" << m_document->openingTime() << "ms, all" << m_document->pageCount()
                << "after" << m_document->layoutTime() << "ms";
        QVERIFY(m_document->pageCount() > 90);
        QVERIFY(first < m_document->pageCount());
        m_document->close(id);
    }

    // Leaving the page while the document opens, and tapping another one at once
    void closedWhileOpening()
    {
        const int first = m_document->open(payload("samples/long.docx"));
        m_document->close(first);
        QCOMPARE(m_document->state(), DocumentController::Closed);
        const int second = m_document->open(payload("samples/sample.pptx"));
        m_document->close(first); // late, from the page that goes away
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->fileName(), QStringLiteral("sample.pptx"));
        QCOMPARE(m_document->pageCount(), 7);
        m_document->close(second);
    }

    void unreadableFiles()
    {
        const QString broken = m_home.filePath(QStringLiteral("broken.docx"));
        QFile file(broken);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("This is not a document");
        file.close();
        for (const QString &path : {broken, m_home.filePath(QStringLiteral("missing.docx"))}) {
            m_document->open(path);
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Failed, OpenTimeout);
            QCOMPARE(m_document->error(), DocumentController::CannotOpen);
        }
        QVERIFY(!QFile::exists(m_temporary));
        // The engine goes on
        const int id = m_document->open(payload("samples/sample.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->close(id);
    }

    void memoryDoesNotGrow()
    {
        long afterFive = 0;
        for (int i = 1; i <= 20; ++i) {
            const int id = m_document->open(payload("samples/sample.docx"));
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
            m_document->close(id);
            if (i == 5)
                afterFive = residentMb();
        }
        const long afterAll = residentMb();
        qInfo() << afterFive << "MB after 5 openings," << afterAll << "MB after 20";
        QVERIFY(afterAll - afterFive < 100);
        QTRY_VERIFY(!QFile::exists(m_temporary));
    }

    // Closing the app while a document is open
    void stops()
    {
        m_document->open(payload("samples/long.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->stop(5000));
        QVERIFY(!QFile::exists(m_temporary));
    }

private:
    QTemporaryDir m_home;
    QString m_temporary;
    QScopedPointer<DocumentController> m_document;
};

QTEST_GUILESS_MAIN(TestDocument)
#include "tst_document.moc"
