// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// DocumentController with the real engine, as the app uses it. The engine starts once per
// process, so the tests share one controller and run in this order.

#include "engine/DocumentController.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QtTest>

#include <limits>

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
        paths.converter = QStringLiteral(CONVERTER);
        m_temporary = paths.cache + QStringLiteral("/document");
        // As a crash while opening a document leaves them
        QVERIFY(QDir().mkpath(paths.data) && QDir().mkpath(m_temporary));
        QFile marker(paths.marker());
        QVERIFY(marker.open(QIODevice::WriteOnly));
        marker.write("/somewhere/blåbær.docx");
        marker.close();
        m_paths = paths;
        m_document.reset(new DocumentController(paths));
    }

    void afterACrash()
    {
        QCOMPARE(m_document->crashedFile(), QStringLiteral("/somewhere/blåbær.docx"));
        QCOMPARE(m_document->state(), DocumentController::Closed);
        QVERIFY(!QFile::exists(m_paths.marker())); // says so once
        QTRY_VERIFY(!QFile::exists(m_temporary));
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
        QVERIFY(m_document->crashedFile().isEmpty());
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
        QTest::newRow("pdf") << QStringLiteral("sample.pdf") << int(DocumentController::Pdf) << 6;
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

    void finishedPages_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("turned");
        QTest::addColumn<bool>("exact"); // it tells where on the page
        QTest::newRow("pdf") << QStringLiteral("contents.pdf") << 0 << true;
        QTest::newRow("xps") << QStringLiteral("contents.xps") << 0 << false;
        QTest::newRow("djvu") << QStringLiteral("contents.djvu") << 0 << false;
        QTest::newRow("pdf, 90") << QStringLiteral("contents.pdf") << 90 << false;
        QTest::newRow("pdf, 180") << QStringLiteral("contents.pdf") << 180 << false;
        QTest::newRow("pdf, 270") << QStringLiteral("contents.pdf") << 270 << false;
    }

    // The contents list and the links of the same book (engine-test/make-contents.py)
    void finishedPages()
    {
        QFETCH(QString, file);
        QFETCH(int, turned);
        QFETCH(bool, exact);
        QString path = payload("samples/") + file;
        if (turned) {
            QFile book(path);
            QVERIFY(book.open(QIODevice::ReadOnly));
            QByteArray bytes = book.readAll();
            bytes.replace("/MediaBox", "/Rotate " + QByteArray::number(turned) + " /MediaBox"); // its table is wrong now
            path = m_home.filePath(QStringLiteral("turned.pdf"));
            QFile other(path);
            QVERIFY(other.open(QIODevice::WriteOnly) && other.write(bytes) == bytes.size());
        }
        const int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->kind(), DocumentController::Pdf);
        QVERIFY(!m_document->layoutPending());
        QCOMPARE(m_document->pageCount(), 8);
        QVERIFY(qAbs(m_document->pageSize().width() - (turned % 180 ? 297 : 210)) < 1);

        const QVariantList contents = m_document->contents();
        QCOMPARE(contents.size(), 7);
        const QVector<int> pages{2, 3, 3, 5, 5, 6, 8};
        const QVector<int> levels{1, 2, 2, 1, 2, 3, 1};
        const QVector<double> tops{72, 72, 450, 72, 500, 72, 300};
        for (int i = 0; i < contents.size(); ++i) {
            const QVariantMap entry = contents.at(i).toMap();
            QCOMPARE(entry.value(QStringLiteral("page")).toInt(), pages.at(i));
            QCOMPARE(entry.value(QStringLiteral("level")).toInt(), levels.at(i));
            const double place = pages.at(i) - 1 + (exact ? tops.at(i) / 842 : 0);
            QVERIFY(qAbs(entry.value(QStringLiteral("place")).toDouble() - place) < 0.001);
        }
        QCOMPARE(contents.at(2).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("1.2 Blåbær og øyer"));

        QSignalSpy found(m_document.data(), &DocumentController::linkFound);
        for (int i = 0; i <= contents.size(); ++i) {
            const bool web = i == contents.size();
            QPointF at(130 / 595.0, (web ? 446 : 166 + 34 * i) / 842.0);
            if (turned == 90)
                at = QPointF(1 - at.y(), at.x());
            else if (turned == 180)
                at = QPointF(1 - at.x(), 1 - at.y());
            else if (turned == 270)
                at = QPointF(at.y(), 1 - at.x());
            m_document->findLink(0, at.x(), at.y(), 0.005);
            QVERIFY(found.wait(5000));
            const QList<QVariant> link = found.takeFirst();
            QCOMPARE(link.at(0).toInt(), 0);
            QVERIFY(link.at(1).toRectF().adjusted(-0.005, -0.005, 0.005, 0.005).contains(at));
            QCOMPARE(link.at(2).toString(), web ? QStringLiteral("https://example.com/fjord?a=1&b=2") : QString());
            if (!web)
                QVERIFY(qAbs(link.at(3).toDouble() - contents.at(i).toMap().value(QStringLiteral("place")).toDouble()) < 0.001);
        }
        m_document->findLink(0, 0.5, 0.9, 0.02); // nothing there
        m_document->findLink(99, 0.5, 0.5, 0.02);
        QVERIFY(!found.wait(300));
        m_document->close(id);
    }

    void passwords_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("password");
        QTest::addColumn<int>("kind");
        QTest::newRow("docx") << QStringLiteral("password.docx") << QStringLiteral("fjord") << int(DocumentController::Text);
        QTest::newRow("xlsx") << QStringLiteral("password.xlsx") << QStringLiteral("fjord") << int(DocumentController::Spreadsheet);
        QTest::newRow("pdf") << QStringLiteral("password.pdf") << QStringLiteral("fjord") << int(DocumentController::Pdf);
        // Encrypted with a password that every program knows: nobody is asked
        QTest::newRow("write-protected") << QStringLiteral("write-protected.xlsx") << QString() << int(DocumentController::Spreadsheet);
    }

    void passwords()
    {
        QFETCH(QString, file);
        QFETCH(QString, password);
        QFETCH(int, kind);
        const QString path = QStringLiteral(SOURCE_DIR "/files/") + file;
        if (!password.isEmpty()) {
            m_document->open(path);
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Failed, OpenTimeout);
            QCOMPARE(m_document->error(), DocumentController::NeedsPassword);
            m_document->open(path, QStringLiteral("blåbær & <fjell>"));
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Failed, OpenTimeout);
            QCOMPARE(m_document->error(), DocumentController::WrongPassword);
        }
        const int id = m_document->open(path, password);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(int(m_document->kind()), kind);
        QVERIFY(m_document->pageCount() > 0);
        QCOMPARE(m_document->encoding(), -1);
        // The password isn't written anywhere
        if (!password.isEmpty()) {
            QDirIterator files(m_home.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
            while (files.hasNext()) {
                QFile one(files.next());
                if (one.fileName().contains(QLatin1String("/runtime/")) || one.fileName().endsWith(QLatin1String("/turned.pdf"))
                        || !one.open(QIODevice::ReadOnly))
                    continue;
                const QByteArray content = one.readAll();
                QVERIFY2(!content.contains(password.toUtf8()), qPrintable(one.fileName()));
            }
        }
        m_document->close(id);
    }

    void textFiles()
    {
        // Guessed
        int id = m_document->open(QStringLiteral(SOURCE_DIR "/files/semicolon.csv"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->kind(), DocumentController::Spreadsheet);
        QCOMPARE(m_document->encoding(), 44);
        QCOMPARE(m_document->delimiter(), 2);
        // Chosen
        id = m_document->open(QStringLiteral(SOURCE_DIR "/files/semicolon.csv"), QString(), 46, 4);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->encoding(), 46);
        QCOMPARE(m_document->delimiter(), 4);
        id = m_document->open(QStringLiteral(SOURCE_DIR "/files/cyrillic.txt"), QString(), 14);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->kind(), DocumentController::Text);
        QCOMPARE(m_document->encoding(), 14);
        QCOMPARE(m_document->delimiter(), -1);
        QCOMPARE(m_document->pageCount(), 1);
        m_document->close(id);
        QCOMPARE(m_document->encoding(), -1);
    }

    // The first pages come first, and the count grows until all are laid out
    void longDocument()
    {
        const int id = m_document->open(payload("samples/long.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->layoutPending());
        const int first = m_document->pageCount();
        QVERIFY(QFile::exists(m_paths.marker())); // until everything is laid out
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), OpenTimeout);
        qInfo() << first << "pages after" << m_document->openingTime() << "ms, all" << m_document->pageCount()
                << "after" << m_document->layoutTime() << "ms";
        QVERIFY(m_document->pageCount() > 90);
        QVERIFY(first < m_document->pageCount());
        QTRY_VERIFY(!QFile::exists(m_paths.marker()));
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

    void errors_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<int>("error");
        const auto make = [this](const char *name, const QByteArray &content) {
            const QString path = m_home.filePath(QString::fromLatin1(name));
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
                qFatal("can't write %s", name);
            return path;
        };
        const QString files = QStringLiteral(SOURCE_DIR "/files/");
        const QByteArray words("This is not a document");
        // Outside these folders the sandbox hides what there is
        const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        QTest::newRow("missing") << documents + QStringLiteral("/missing 0f1e.docx") << int(DocumentController::NotFound);
        QTest::newRow("card") << QStringLiteral("/run/media/a/missing.docx") << int(DocumentController::NotFound);
        QTest::newRow("hidden") << documents + QStringLiteral("/../missing 0f1e.docx") << int(DocumentController::NoAccess);
        QTest::newRow("folder") << m_home.path() << int(DocumentController::NoAccess);
        QTest::newRow("empty") << make("empty.docx", QByteArray()) << int(DocumentController::Empty);
        QTest::newRow("words") << make("words.docx", words) << int(DocumentController::Damaged);
        QTest::newRow("pdf") << make("words.pdf", words) << int(DocumentController::Damaged);
        QTest::newRow("broken pdf") << make("broken.pdf", "%PDF-1.5\n" + words) << int(DocumentController::Damaged);
        QTest::newRow("password, pdf") << files + QStringLiteral("password.pdf") << int(DocumentController::NeedsPassword);
        QTest::newRow("broken djvu") << make("broken.djvu", "AT&TFORM" + words) << int(DocumentController::Damaged);
        QTest::newRow("broken xps") << make("broken.xps", "PK\3\4" + words) << int(DocumentController::Damaged);
        QTest::newRow("picture") << make("picture.png", QByteArray("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16))
                                 << int(DocumentController::Unsupported);
        QTest::newRow("password") << files + QStringLiteral("password.docx") << int(DocumentController::NeedsPassword);
        // Encrypted and cut off: would fill the memory, in the app
        QTest::newRow("cut") << files + QStringLiteral("cut.xlsx") << int(DocumentController::Damaged);
        QTest::newRow("memory") << files + QStringLiteral("memory.odt") << int(DocumentController::TooLarge);
    }

    void errors()
    {
        QFETCH(QString, path);
        QFETCH(int, error);
        m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Failed, OpenTimeout);
        QCOMPARE(int(m_document->error()), error);
        QVERIFY(!QFile::exists(m_temporary));
        QVERIFY(!QFile::exists(m_paths.marker()));
    }

    // A conversion that never ends
    void cancel()
    {
        const int endless = m_document->open(QStringLiteral(SOURCE_DIR "/files/endless.ods"));
        QTest::qWait(3000);
        QCOMPARE(m_document->state(), DocumentController::Opening);
        QVERIFY(QFile::exists(m_paths.marker()));
        m_document->close(endless);
        QTRY_VERIFY(!QFile::exists(m_paths.marker()));
        QVERIFY(!QFile::exists(m_temporary));
        const int id = m_document->open(payload("samples/sample.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, 10000);
        m_document->close(id);
    }

    // Another controller, which doesn't get as far as the engine
    void noSpace()
    {
        EnginePaths paths = m_paths;
        paths.spareBytes = std::numeric_limits<qint64>::max() / 2;
        DocumentController document(paths);
        document.open(payload("samples/sample.docx"));
        QTRY_COMPARE(document.state(), DocumentController::Failed);
        QCOMPARE(document.error(), DocumentController::NoSpace);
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
    EnginePaths m_paths;
    QString m_temporary;
    QScopedPointer<DocumentController> m_document;
};

QTEST_GUILESS_MAIN(TestDocument)
#include "tst_document.moc"
