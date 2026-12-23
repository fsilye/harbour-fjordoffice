// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// DocumentController with the real engine, as the app uses it. The engine starts once per
// process, so the tests share one controller and run in this order.

#include "engine/DocumentController.h"
#include "core/Recovery.h"
#include "view/PreviewImages.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QScopedPointer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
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
        QTest::addColumn<bool>("editor"); // then in the PDF editor
        QTest::newRow("pdf") << QStringLiteral("contents.pdf") << 0 << true << false;
        QTest::newRow("xps") << QStringLiteral("contents.xps") << 0 << false << false;
        QTest::newRow("djvu") << QStringLiteral("contents.djvu") << 0 << false << false;
        QTest::newRow("pdf, 90") << QStringLiteral("contents.pdf") << 90 << false << false;
        QTest::newRow("pdf, 180") << QStringLiteral("contents.pdf") << 180 << false << false;
        QTest::newRow("pdf, 270") << QStringLiteral("contents.pdf") << 270 << false << false;
        QTest::newRow("pdf, editor") << QStringLiteral("contents.pdf") << 0 << true << true;
        QTest::newRow("pdf, 90, editor") << QStringLiteral("contents.pdf") << 90 << false << true;
    }

    // The contents list and the links of the same book (engine-test/make-contents.py)
    void finishedPages()
    {
        QFETCH(QString, file);
        QFETCH(int, turned);
        QFETCH(bool, exact);
        QFETCH(bool, editor);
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
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        if (editor) {
            id = m_document->editPdf();
            QVERIFY(id);
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
            QVERIFY(m_document->pdfEditor());
        }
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

    // Viewing: text can be selected and copied, nothing else
    void selecting()
    {
        const int id = m_document->open(payload("samples/long.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->canEdit());
        QVERIFY(!m_document->editing());
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->layoutPending(), OpenTimeout);
        m_document->selectWords(QPointF(0.3, 0.2), QPointF(0.3, 0.2));
        QTRY_VERIFY(m_document->hasSelection());
        const TextSelection one = m_document->selection();
        QCOMPARE(one.areas.size(), 1);
        QCOMPARE(one.start.page, 0);
        QCOMPARE(one.start.top.y(), one.end.top.y());
        QVERIFY(one.start.top.x() < 0.3 && one.end.top.x() > 0.3);
        QVERIFY(one.start.bottom.y() > one.start.top.y());
        QVERIFY(one.areas.first().rect.contains(QPointF(0.3, (one.start.top.y() + one.start.bottom.y()) / 2)));
        QVERIFY(!one.cursor.isValid());
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        m_document->copy();
        QTRY_COMPARE(copied.size(), 1);
        const QString word = copied.first().first().toString();
        QVERIFY2(!word.isEmpty() && !word.contains(QLatin1Char(' ')), qPrintable(word));

        // Nothing changes, and copying comes after them
        m_document->cut();
        m_document->paste(QStringLiteral("x"));
        m_document->setEditing(false);
        m_document->copy();
        QTRY_COMPARE(copied.size(), 2);
        QCOMPARE(copied.last().first().toString(), word);
        QVERIFY(!m_document->modified());

        // A finger moved: what counts is where it is at last
        for (int i = 0; i <= 40; ++i)
            m_document->selectWords(QPointF(0.2, 0.1), QPointF(0.6, 0.1 + i * 0.01));
        QTRY_VERIFY(qAbs(m_document->selection().end.bottom.y() - 0.5) < 0.03);
        QVERIFY(m_document->selection().start.top.y() < 0.1);
        // A handle: characters, not words
        const TextSelection::Line start = m_document->selection().start;
        m_document->select(QPointF(start.top.x(), (start.top.y() + start.bottom.y()) / 2), QPointF(0.555, 0.3));
        QTRY_VERIFY(qAbs(m_document->selection().end.top.x() - 0.555) < 0.01);
        QCOMPARE(m_document->selection().start, start);
        // Beside the pages
        m_document->select(QPointF(-1, -5), QPointF(3, 500));
        QTRY_COMPARE(m_document->selection().end.page, 93);
        QCOMPARE(m_document->selection().start.page, 0);

        m_document->clearSelection();
        QTRY_VERIFY(!m_document->hasSelection());
        QElapsedTimer time;
        time.start();
        m_document->selectAll();
        QTRY_VERIFY(m_document->selection().areas.size() > 2000);
        qInfo() << "selecting all of" << m_document->pageCount() << "pages:" << time.elapsed() << "ms,"
                << m_document->selection().areas.size() << "areas";
        QCOMPARE(m_document->selection().end.page, 93);
        m_document->copy();
        QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 3, 10000);
        QVERIFY(copied.last().first().toString().size() > 100000);
        m_document->clearSelection();
        QTRY_VERIFY(!m_document->hasSelection());
        QVERIFY(!m_document->hasCursor());
        m_document->close(id);
        QVERIFY(!m_document->hasSelection());
    }

    void editing()
    {
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        const auto text = [this, &copied] {
            m_document->selectAll();
            m_document->copy();
            const int before = copied.size();
            if (!QTest::qWaitFor([&] { return copied.size() > before; }, 5000))
                return QString();
            // With the last paragraph's end
            QString all = copied.last().first().toString();
            if (all.endsWith(QLatin1String("\r\n")))
                all.chop(2);
            return all;
        };
        int id = m_document->open(payload("runtime/empty/new.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QSignalSpy editing(m_document.data(), &DocumentController::editingChanged);
        m_document->setEditing(true);
        QCOMPARE(editing.size(), 1);
        QTRY_VERIFY(m_document->hasCursor());
        QVERIFY(!m_document->modified());
        const QString words = QStringLiteral("Blåbær og \U0001FAD0 «rømme»");
        m_document->paste(words);
        QTRY_VERIFY(m_document->modified());
        QVERIFY(m_document->hasCursor());
        QVERIFY(m_document->selection().cursor.top.x() > 0.3);
        QCOMPARE(text(), words);

        m_document->cut();
        QTRY_VERIFY(!m_document->hasSelection());
        QVERIFY(copied.last().first().toString().startsWith(words));
        QCOMPARE(text(), QString());
        // Twice: copied here, with what the engine keeps of it
        m_document->clearSelection();
        m_document->paste(words);
        m_document->paste(words);
        QCOMPARE(text(), words + words);
        // From another app, on two lines
        m_document->putCursor(QPointF(0.9, 0.01));
        m_document->paste(QStringLiteral("x\ny"));
        QTRY_VERIFY(text().endsWith(QLatin1String("y")));
        QVERIFY(text().contains(QLatin1String("x\r\ny")) || text().contains(QLatin1String("x\ny")));
        QVERIFY2(text().startsWith(words + words + QLatin1Char('x')), qPrintable(text()));

        m_document->setEditing(false);
        QCOMPARE(editing.size(), 2);
        QTRY_VERIFY(!m_document->hasCursor() && !m_document->hasSelection());
        const QString before = text();
        m_document->clearSelection();
        m_document->paste(words);
        m_document->putCursor(QPointF(0.5, 0.5));
        QCOMPARE(text(), before);
        m_document->close(id);
        QCOMPARE(editing.size(), 2);

        // Editing ends with the document
        id = m_document->open(payload("runtime/empty/new.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        m_document->close(id);
        QVERIFY(!m_document->editing());
        QCOMPARE(editing.size(), 4);

        // Not: PDFs (but in the PDF editor)
        for (const char *file : {"samples/sample.pdf"}) {
            id = m_document->open(payload(file));
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
            QVERIFY(!m_document->canEdit());
            m_document->setEditing(true);
            QVERIFY(!m_document->editing());
            m_document->selectWords(QPointF(0.5, 0.5), QPointF(0.5, 0.5));
            QTest::qWait(300);
            QVERIFY(!m_document->hasSelection());
            m_document->close(id);
        }
    }

    // As the keyboard sends it: words composed letter by letter, suggestions, corrections
    void typing()
    {
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        // All of it, and the cursor at the end again
        const auto text = [this, &copied] {
            m_document->selectAll();
            m_document->copy();
            const int before = copied.size();
            if (!QTest::qWaitFor([&] { return copied.size() > before; }, 5000))
                return QString();
            m_document->pressKey(TextEdit::Right);
            QString all = copied.last().first().toString();
            if (all.endsWith(QLatin1String("\r\n")))
                all.chop(2);
            return all;
        };
        const auto type = [this](const QString &done, const QString &compose = QString(), int replaceStart = 0,
                                 int replaceLength = 0, bool dropComposed = false) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = done;
            edit.compose = compose;
            edit.replaceStart = replaceStart;
            edit.replaceLength = replaceLength;
            edit.dropComposed = dropComposed;
            m_document->type(edit);
        };
        const auto composeWord = [&type](const QString &word) {
            for (int i = 1; i <= word.size(); ++i)
                type(QString(), word.left(i));
        };
        const int id = m_document->open(payload("runtime/empty/new.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        // Not while viewing
        type(QStringLiteral("x"));
        m_document->pressKey(TextEdit::Enter);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        QVERIFY(!m_document->modified());
        QCOMPARE(m_document->selection().before, QString());

        // A suggestion taken, and words finished with a space
        composeWord(QStringLiteral("Blåbærsy"));
        type(QStringLiteral("Blåbærsyltetøy "));
        composeWord(QStringLiteral("er"));
        type(QStringLiteral("er "));
        composeWord(QStringLiteral("Hyvä"));
        type(QStringLiteral("Hyvää "));
        composeWord(QStringLiteral("päivää"));
        type(QStringLiteral("päivää"));
        const QString words = QStringLiteral("Blåbærsyltetøy er Hyvää päivää");
        QCOMPARE(text(), words);
        QTRY_COMPARE(m_document->selection().before, words);
        QCOMPARE(m_document->selection().after, QString());

        // While a word is composed, the keyboard doesn't see it around the cursor
        composeWord(QStringLiteral(" og"));
        QTest::qWait(300);
        QCOMPARE(m_document->selection().before, words);
        // The keyboard takes it back
        type(QString(), QString(), 0, 0, true);
        QCOMPARE(text(), words);

        // The keyboard corrects the word before the cursor
        type(QStringLiteral(" ok"));
        type(QStringLiteral("OK"), QString(), -2, 2);
        QCOMPARE(text(), words + QStringLiteral(" OK"));
        // It takes the word up again, and finishes it otherwise; a word in the middle
        type(QString(), QStringLiteral("OK"), -2, 2);
        type(QStringLiteral("Okei"));
        QCOMPARE(text(), words + QStringLiteral(" Okei"));
        type(QStringLiteral("x"), QString(), -5, 1);
        QCOMPARE(text(), words + QStringLiteral("xOkei"));
        m_document->pressKey(TextEdit::End);

        // Keys, and a new line among the text
        type(QStringLiteral("\na"));
        m_document->pressKey(TextEdit::Backspace);
        type(QStringLiteral("b"));
        composeWord(QStringLiteral("cd"));
        m_document->pressKey(TextEdit::Enter); // the word stays
        type(QStringLiteral("e"));
        const QString all = text();
        QVERIFY2(all == words + QStringLiteral("xOkei\r\nbcd\r\ne") || all == words + QStringLiteral("xOkei\nbcd\ne"),
                 qPrintable(all));
        QTRY_COMPARE(m_document->selection().before, QStringLiteral("e"));

        // Over a selection
        m_document->selectAll();
        QTRY_VERIFY(m_document->hasSelection());
        composeWord(QStringLiteral("Ny"));
        type(QStringLiteral("Ny "));
        QCOMPARE(text(), QStringLiteral("Ny "));

        // Many letters quickly, without waiting
        QElapsedTimer time;
        time.start();
        const QString many = QStringLiteral("abcdefghij klmnopqrst uvwxyzæøå ").repeated(5);
        for (const QChar letter : many)
            type(QString(letter));
        QCOMPARE(text(), QStringLiteral("Ny ") + many);
        qInfo() << many.size() << "letters typed in" << time.elapsed() << "ms";
        m_document->close(id);
    }

    // Into the file, safely; undo and redo; the unsaved work kept, and offered again
    void saving()
    {
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const auto text = [this, &copied] {
            m_document->selectAll();
            m_document->copy();
            const int before = copied.size();
            if (!QTest::qWaitFor([&] { return copied.size() > before; }, 5000))
                return QString();
            m_document->pressKey(TextEdit::Right);
            QString all = copied.last().first().toString();
            if (all.endsWith(QLatin1String("\r\n")))
                all.chop(2);
            return all;
        };
        const auto type = [this](const QString &done) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = done;
            m_document->type(edit);
        };
        const auto openReady = [this](const QString &path, bool restore = false) {
            const int id = restore ? m_document->restore(path) : m_document->open(path);
            if (!QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready; }, OpenTimeout))
                return 0;
            m_document->setEditing(true);
            return QTest::qWaitFor([&] { return m_document->hasCursor(); }, 5000) ? id : 0;
        };
        const QString folder = m_home.filePath(QStringLiteral("saving"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/brev.docx");
        QVERIFY(QFile::copy(payload("runtime/empty/new.docx"), path));
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup));

        int id = openReady(path);
        QVERIFY(id);
        QCOMPARE(m_document->filePath(), path);
        QVERIFY(!m_document->canUndo() && !m_document->modified());
        type(QStringLiteral("Hei"));
        QTRY_VERIFY(m_document->canUndo() && m_document->modified());
        type(QStringLiteral(" på deg"));
        m_document->undo();
        QTRY_VERIFY(m_document->canRedo());
        QCOMPARE(text(), QStringLiteral("Hei"));
        m_document->redo();
        QTRY_COMPARE(text(), QStringLiteral("Hei på deg"));
        // Typed, then saved at once: after what was typed
        type(QStringLiteral("!"));
        m_document->save();
        QVERIFY(m_document->saving());
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(saved.last().at(1).toString(), QStringLiteral("brev.docx"));
        QVERIFY(!saved.last().at(2).toBool());
        QVERIFY(!m_document->saving());
        QTRY_VERIFY(!m_document->modified());
        QCOMPARE(QFile::permissions(path) & 0x0FFF, QFileDevice::ReadUser | QFileDevice::WriteUser | QFileDevice::ReadGroup);
        QCOMPARE(QDir(folder).entryList(QDir::Files | QDir::Hidden), QStringList{QStringLiteral("brev.docx")});
        m_document->close(id);
        id = openReady(path);
        QCOMPARE(text(), QStringLiteral("Hei på deg!"));

        // A copy of the work, after a while or when the app goes away; not the file
        QSignalSpy kept(m_document.data(), &DocumentController::recoveryChanged);
        type(QStringLiteral(" Mer."));
        m_document->keepWork();
        QTRY_COMPARE_WITH_TIMEOUT(kept.size(), 1, OpenTimeout);
        QVERIFY(m_document->recoveryTime(path).isValid());
        QCOMPARE(m_document->recoveredFiles(), QStringList{path});
        QTRY_VERIFY(m_document->modified()); // still
        m_document->close(id);
        QVERIFY(m_document->recoveryTime(path).isValid());
        id = openReady(path);
        QCOMPARE(text(), QStringLiteral("Hei på deg!"));
        m_document->close(id);
        // Restored: changed, until it is saved into the file
        id = openReady(path, true);
        QVERIFY(id);
        QCOMPARE(m_document->filePath(), path);
        QCOMPARE(m_document->fileName(), QStringLiteral("brev.docx"));
        QTRY_VERIFY(m_document->modified());
        QCOMPARE(text(), QStringLiteral("Hei på deg! Mer."));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QVERIFY(!m_document->recoveryTime(path).isValid());
        QVERIFY(m_document->recoveredFiles().isEmpty());
        m_document->close(id);

        // Saving as it leaves: done before the document closes
        id = openReady(path);
        type(QStringLiteral(" Sist."));
        m_document->save();
        m_document->close(id);
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        id = openReady(path);
        QCOMPARE(text(), QStringLiteral(" Sist.Hei på deg! Mer.")); // the cursor was at the start
        m_document->close(id);

        // A format the engine can't write: a .docx beside it
        const QString old = folder + QStringLiteral("/gammel.doc");
        QVERIFY(QFile::copy(path, old));
        QVERIFY(QFile::copy(path, folder + QStringLiteral("/gammel.docx")));
        id = openReady(old);
        QVERIFY(id);
        type(QStringLiteral(" Ny."));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(saved.last().at(1).toString(), QStringLiteral("gammel (2).docx"));
        QVERIFY(saved.last().at(2).toBool());
        QCOMPARE(m_document->filePath(), folder + QStringLiteral("/gammel (2).docx"));
        QCOMPARE(m_document->fileName(), QStringLiteral("gammel (2).docx"));
        m_document->close(id);
        QCOMPARE(QFileInfo(old).size(), QFileInfo(path).size()); // as it was
        id = openReady(folder + QStringLiteral("/gammel (2).docx"));
        QVERIFY(text().startsWith(QLatin1String(" Ny.")));
        m_document->close(id);

        // Plain text stays plain text
        const QString notes = folder + QStringLiteral("/notater.txt");
        {
            QFile file(notes);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("Første linje\n");
        }
        id = openReady(notes);
        QVERIFY(id);
        m_document->pressKey(TextEdit::End);
        type(QStringLiteral("æøå"));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        m_document->close(id);
        QFile file(notes);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString written = QString::fromUtf8(file.readAll());
        QVERIFY2(written.contains(QStringLiteral("Første linje")) && written.contains(QStringLiteral("æøå")), qPrintable(written));
        QVERIFY(!written.contains(QLatin1String("PK")));

        // A folder it can't write in: the file stays, the work is kept
        const QString locked = m_home.filePath(QStringLiteral("locked"));
        QVERIFY(QDir().mkpath(locked));
        const QString fixed = locked + QStringLiteral("/fast.docx");
        QVERIFY(QFile::copy(path, fixed));
        QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        id = openReady(fixed);
        type(QStringLiteral("y"));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 6, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::SaveNoAccess));
        QTRY_VERIFY_WITH_TIMEOUT(m_document->recoveryTime(fixed).isValid(), OpenTimeout);
        QVERIFY(m_document->modified());
        m_document->close(id);
        QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        m_document->discardRecovery(fixed);
        QVERIFY(m_document->recoveredFiles().isEmpty());
    }

    // The file menu: a copy in another format, a PDF, a password, a new document (docx and odt)
    void fileMenu()
    {
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copies(m_document.data(), &DocumentController::copySaved);
        const auto text = [this, &copied] {
            m_document->selectAll();
            m_document->copy();
            const int before = copied.size();
            if (!QTest::qWaitFor([&] { return copied.size() > before; }, 5000))
                return QString();
            m_document->pressKey(TextEdit::Right);
            QString all = copied.last().first().toString();
            if (all.endsWith(QLatin1String("\r\n")))
                all.chop(2);
            return all;
        };
        const auto type = [this](const QString &done) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = done;
            m_document->type(edit);
        };
        const auto openReady = [this](const QString &path, const QString &password = QString()) {
            const int id = m_document->open(path, password);
            if (!QTest::qWaitFor([&] { return m_document->state() != DocumentController::Opening
                                              && m_document->state() != DocumentController::Starting; }, OpenTimeout)
                    || m_document->state() != DocumentController::Ready)
                return 0;
            m_document->setEditing(true);
            return QTest::qWaitFor([&] { return m_document->hasCursor(); }, 5000) ? id : 0;
        };

        // New: empty, and never over another file
        const QString folder = m_home.filePath(QStringLiteral("files"));
        QCOMPARE(m_document->newDocument(folder, QStringLiteral("a/b")), QString());
        QCOMPARE(m_document->newDocument(folder, QStringLiteral("  ")), QString());
        const QString path = m_document->newDocument(folder, QStringLiteral(" Notat "));
        QCOMPARE(path, folder + QStringLiteral("/Notat.docx"));
        QCOMPARE(m_document->newDocument(folder, QStringLiteral("Notat")), folder + QStringLiteral("/Notat (2).docx"));
        QVERIFY(QFileInfo(path).isWritable());
        int id = openReady(path);
        QVERIFY(id);
        QCOMPARE(text(), QString());
        QVERIFY(!m_document->hasPassword());
        QVERIFY(m_document->canSetPassword());
        type(QStringLiteral("Kopier meg"));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);

        // Copies: the document stays as it is, changed or not
        type(QStringLiteral(" nå"));
        QTRY_VERIFY(m_document->modified());
        const QString elsewhere = m_home.filePath(QStringLiteral("copies"));
        QVERIFY(QDir().mkpath(elsewhere));
        for (const char *format : {"odt", "rtf", "txt", "docx"})
            m_document->saveCopy(elsewhere, QStringLiteral("Kopi"), QLatin1String(format));
        m_document->exportPdf();
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 5, OpenTimeout);
        for (const QList<QVariant> &copy : copies)
            QCOMPARE(copy.at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(copies.last().at(1).toString(), QStringLiteral("Notat.pdf"));
        QVERIFY(m_document->modified());
        QCOMPARE(m_document->filePath(), path);
        QCOMPARE(saved.size(), 1);
        QVERIFY(QFileInfo(folder + QStringLiteral("/Notat.pdf")).size() > 1000);
        QFile pdf(folder + QStringLiteral("/Notat.pdf"));
        QVERIFY(pdf.open(QIODevice::ReadOnly) && pdf.read(5) == "%PDF-");
        m_document->saveCopy(elsewhere, QStringLiteral("Kopi"), QStringLiteral("odt"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 6, OpenTimeout);
        QCOMPARE(copies.last().at(1).toString(), QStringLiteral("Kopi (2).odt"));
        QStringList names = QDir(elsewhere).entryList(QDir::Files);
        QCOMPARE(names, QStringList({QStringLiteral("Kopi (2).odt"), QStringLiteral("Kopi.docx"), QStringLiteral("Kopi.odt"),
                                     QStringLiteral("Kopi.rtf"), QStringLiteral("Kopi.txt")}));
        // Not saved: the last words aren't in the file
        m_document->close(id);
        id = openReady(path);
        QCOMPARE(text(), QStringLiteral("Kopier meg"));
        m_document->close(id);
        for (const char *name : {"Kopi.odt", "Kopi.rtf", "Kopi.docx"}) {
            id = openReady(elsewhere + QLatin1Char('/') + QLatin1String(name));
            QVERIFY2(id, name);
            QCOMPARE(text(), QStringLiteral("Kopier meg nå"));
            m_document->close(id);
        }
        QFile plain(elsewhere + QStringLiteral("/Kopi.txt"));
        QVERIFY(plain.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(plain.readAll()).contains(QStringLiteral("Kopier meg nå")));

        // A password, from the next saving on; and away again
        id = openReady(path);
        QVERIFY(!m_document->modified());
        m_document->setPassword(QStringLiteral("blåbær"));
        QVERIFY(m_document->hasPassword());
        QTRY_VERIFY(m_document->modified());
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QTRY_VERIFY(!m_document->modified());
        // A copy keeps it
        m_document->saveCopy(elsewhere, QStringLiteral("Låst"), QStringLiteral("docx"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 7, OpenTimeout);
        m_document->close(id);
        for (const QString &locked : {path, elsewhere + QStringLiteral("/Låst.docx")}) {
            m_document->open(locked);
            QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Failed, OpenTimeout);
            QCOMPARE(m_document->error(), DocumentController::NeedsPassword);
        }
        id = openReady(path, QStringLiteral("blåbær"));
        QVERIFY(id);
        QVERIFY(m_document->hasPassword());
        QCOMPARE(text(), QStringLiteral("Kopier meg"));
        m_document->setPassword(QString());
        QVERIFY(!m_document->hasPassword());
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, OpenTimeout);
        m_document->close(id);
        id = openReady(path);
        QVERIFY(id);
        m_document->close(id);

        // Not for other formats
        const QString odt = elsewhere + QStringLiteral("/Kopi.odt");
        id = openReady(odt);
        QVERIFY(!m_document->canSetPassword());
        m_document->setPassword(QStringLiteral("x"));
        QVERIFY(!m_document->hasPassword());
        m_document->close(id);

        // A new document as ODT: Euro-Office's empty one, A4; written in and saved as ODT again
        QCOMPARE(m_document->newDocument(folder, QStringLiteral("Brev"), QStringLiteral("pdf")), QString());
        const QString letter = m_document->newDocument(folder, QStringLiteral(" Brev "), QStringLiteral("odt"));
        QCOMPARE(letter, folder + QStringLiteral("/Brev.odt"));
        QCOMPARE(m_document->newDocument(folder, QStringLiteral("Brev"), QStringLiteral("odt")), folder + QStringLiteral("/Brev (2).odt"));
        id = openReady(letter);
        QVERIFY(id);
        QCOMPARE(text(), QString());
        QVERIFY(qAbs(m_document->pageSize().width() - 210) < 1 && qAbs(m_document->pageSize().height() - 297) < 1);
        type(QStringLiteral("Kjære fjord"));
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(saved.last().at(1).toString(), QStringLiteral("Brev.odt"));
        QCOMPARE(m_document->filePath(), letter);
        m_document->close(id);
        QFile saved_odt(letter);
        QVERIFY(saved_odt.open(QIODevice::ReadOnly));
        QVERIFY(saved_odt.read(80).contains("mimetypeapplication/vnd.oasis.opendocument.text"));
        saved_odt.close();
        QVERIFY(!QFile::exists(folder + QStringLiteral("/Brev.docx")));
        id = openReady(letter);
        QVERIFY(id);
        QCOMPARE(text(), QStringLiteral("Kjære fjord"));
        m_document->close(id);
    }

    void textFormat()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const auto type = [this](const QString &done) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = done;
            m_document->type(edit);
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto openReady = [this](const QString &path) {
            const int id = m_document->open(path);
            if (!QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready
                                              || m_document->state() == DocumentController::Failed; }, OpenTimeout)
                    || m_document->state() != DocumentController::Ready)
                return 0;
            m_document->setEditing(true);
            return QTest::qWaitFor([&] { return m_document->hasCursor(); }, 5000) ? id : 0;
        };
        // Into the first line, after that many letters
        const auto cursorAfter = [this](int letters) {
            m_document->pressKey(TextEdit::Up);
            m_document->pressKey(TextEdit::Up);
            m_document->pressKey(TextEdit::Home);
            for (int i = 0; i < letters; ++i)
                m_document->pressKey(TextEdit::Right);
        };

        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Format"));
        int id = openReady(path);
        QVERIFY(id);
        QTRY_VERIFY(format("known").toBool());
        QTRY_VERIFY(!m_document->fonts().isEmpty());
        qInfo() << m_document->fonts().size() << "fonts, the document's:" << m_document->documentFonts();
        const QString font = format("font").toString();
        const qreal size = format("size").toReal();
        QVERIFY(!font.isEmpty());
        QVERIFY(size > 0);
        QVERIFY(!format("bold").toBool());
        QCOMPARE(format("color").toString(), QString());
        QCOMPARE(format("highlight").toString(), QString());
        QVERIFY(!m_document->modified());

        // For what comes next at the cursor
        run("bold", true);
        type(QStringLiteral("Fet"));
        QTRY_VERIFY(format("bold").toBool());
        QVERIFY(m_document->modified());
        run("bold", false);
        run("italic", true);
        type(QStringLiteral(" kursiv"));
        QTRY_VERIFY(format("italic").toBool());
        QVERIFY(!format("bold").toBool());
        run("italic", false);
        m_document->pressKey(TextEdit::Enter);
        type(QStringLiteral("Andre linje"));
        QTRY_VERIFY(!format("italic").toBool());

        // The toolbar follows the cursor
        cursorAfter(2);
        QTRY_VERIFY(format("bold").toBool());
        QVERIFY(!format("italic").toBool());
        cursorAfter(7);
        QTRY_VERIFY(format("italic").toBool());
        QVERIFY(!format("bold").toBool());

        // The selected text: the second line
        m_document->pressKey(TextEdit::Down);
        m_document->pressKey(TextEdit::Home);
        m_document->pressKey(TextEdit::End, true);
        QTRY_VERIFY(m_document->hasSelection());
        QString other;
        for (const QString &name : m_document->fonts()) {
            if (name != font && name.startsWith(QLatin1String("Liberation"))) {
                other = name;
                break;
            }
        }
        QVERIFY(!other.isEmpty());
        run("font", other);
        run("size", 18);
        run("underline", true);
        run("strikeout", true);
        run("textColor", QStringLiteral("c00000"));
        run("highlight", QStringLiteral("FFFF00"));
        run("superscript", true);
        QTRY_COMPARE(format("baseline").toInt(), int(DocumentController::Superscript));
        QCOMPARE(format("font").toString(), other);
        QCOMPARE(format("size").toReal(), 18.0);
        QVERIFY(format("underline").toBool());
        QVERIFY(format("strikeout").toBool());
        QCOMPARE(format("color").toString(), QStringLiteral("C00000"));
        QCOMPARE(format("highlight").toString(), QStringLiteral("FFFF00"));
        // Nonsense changes nothing
        run("size", 0);
        run("textColor", QStringLiteral("red\"); x("));
        run("font", QStringLiteral("  "));
        run("superscript", false);
        QTRY_COMPARE(format("baseline").toInt(), int(DocumentController::Normal));
        QCOMPARE(format("size").toReal(), 18.0);
        QCOMPARE(format("color").toString(), QStringLiteral("C00000"));
        QCOMPARE(format("font").toString(), other);

        // Undone, and again
        m_document->undo();
        QTRY_COMPARE(format("baseline").toInt(), int(DocumentController::Superscript));
        m_document->redo();
        QTRY_COMPARE(format("baseline").toInt(), int(DocumentController::Normal));

        // All of it: more than one font and size
        m_document->selectAll();
        QTRY_COMPARE(format("font").toString(), QString());
        QCOMPARE(format("size").toReal(), 0.0);
        m_document->pressKey(TextEdit::Right);
        QTRY_VERIFY(!m_document->hasSelection());

        // Kept in the file
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        m_document->close(id);
        id = openReady(path);
        QVERIFY(id);
        QTRY_VERIFY(m_document->documentFonts().contains(other));
        cursorAfter(2);
        QTRY_VERIFY(format("bold").toBool());
        m_document->pressKey(TextEdit::Down);
        m_document->pressKey(TextEdit::End);
        QTRY_COMPARE(format("color").toString(), QStringLiteral("C00000"));
        QCOMPARE(format("size").toReal(), 18.0);
        QCOMPARE(format("highlight").toString(), QStringLiteral("FFFF00"));
        QVERIFY(format("underline").toBool());

        // Cleared: as the style has it
        m_document->selectAll();
        run("clearFormat");
        // Not underline: a selection with and without it has none either
        QTRY_COMPARE(format("font").toString(), font);
        QVERIFY(!format("underline").toBool());
        QCOMPARE(format("color").toString(), QString());
        QCOMPARE(format("highlight").toString(), QString());
        QCOMPARE(format("size").toReal(), size);

        // Not after editing
        m_document->setEditing(false);
        QTRY_VERIFY(!format("known").toBool());
        run("bold", true);
        QTest::qWait(500);
        m_document->setEditing(true);
        QTRY_VERIFY(format("known").toBool());
        m_document->pressKey(TextEdit::Home);
        QTRY_VERIFY(!format("bold").toBool());
        m_document->close(id);
    }

    // Each of the ribbon's commands in a paragraph of its own: the ribbon shows it, it can be undone
    // and done again, and it is kept in the file
    void everyCommand()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        const auto openReady = [this](const QString &path) {
            const int id = m_document->open(path);
            if (!QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready
                                              || m_document->state() == DocumentController::Failed; }, OpenTimeout)
                    || m_document->state() != DocumentController::Ready)
                return 0;
            m_document->setEditing(true);
            return QTest::qWaitFor([&] { return m_document->hasCursor(); }, 5000) ? id : 0;
        };
        const auto state = [this](const QString &command, const char *what) {
            return m_document->commandState().value(command).toMap().value(QLatin1String(what));
        };
        // Selects a paragraph of one line
        const auto selectLine = [this](int number) {
            // Not all and Left: that goes to the end after a line from right to left
            m_document->putCursor(QPointF(0.2, 0.01));
            for (int i = 0; i < number; ++i)
                m_document->pressKey(TextEdit::Down);
            m_document->pressKey(TextEdit::Home);
            m_document->pressKey(TextEdit::End, true);
            return QTest::qWaitFor([&] { return m_document->hasSelection(); }, 5000);
        };
        const auto selectedText = [this, &copied] {
            const int before = copied.size();
            m_document->copy();
            return QTest::qWaitFor([&] { return copied.size() > before; }, 5000) ? copied.last().first().toString().trimmed() : QString();
        };

        const QMap<QString, QVariant> values = {
            {QStringLiteral("font"), QStringLiteral("Liberation Mono")},
            {QStringLiteral("size"), 9.0},
            {QStringLiteral("textColor"), QStringLiteral("C00000")},
            {QStringLiteral("highlight"), QStringLiteral("00FF00")},
            {QStringLiteral("textCase"), 2.0},
            {QStringLiteral("style"), QStringLiteral("Heading 2")},
            {QStringLiteral("list"), QStringLiteral("a.")},
            {QStringLiteral("lineSpacing"), 1.5},
            {QStringLiteral("shading"), QStringLiteral("FFFF00")},
            {QStringLiteral("spaceBefore"), 18.0},
            {QStringLiteral("spaceAfter"), 24.0},
            {QStringLiteral("firstLine"), 12.5}
        };
        // Not alone: paragraphs() has the numbering's, copiedFormat() the format's; without a
        // format there is nothing to clear, and left is where the text is
        const QStringList elsewhere = {QStringLiteral("restartNumbering"), QStringLiteral("continueNumbering"), QStringLiteral("copyFormat"),
                                       QStringLiteral("pasteFormat"), QStringLiteral("clearFormat"), QStringLiteral("alignLeft"),
                                       QStringLiteral("indentLess"), QStringLiteral("indentMore"),
                                       QStringLiteral("find")}; // findAndView()
        QVector<const Command *> commands;
        for (const Command &command : Command::all()) {
            // Tables: tables()
            if (elsewhere.contains(QLatin1String(command.name)) || qstrcmp(command.tab, "home") != 0)
                continue;
            const bool needsValue = command.type == Command::Choice || command.type == Command::Stepper || command.type == Command::Color;
            QCOMPARE(values.contains(QLatin1String(command.name)), needsValue);
            commands.append(&command);
        }
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Alt"));
        int id = openReady(path);
        QVERIFY(id);
        TextEdit edit;
        edit.action = TextEdit::Type;
        for (int i = 0; i < commands.size(); ++i)
            edit.text += (i ? QStringLiteral("\n") : QString()) + QStringLiteral("Ord ") + QLatin1String(commands.at(i)->name);
        m_document->type(edit);

        const auto shows = [&](const Command *command) {
            const QString name = QLatin1String(command->name);
            if (command->type == Command::Toggle)
                return state(name, "on").toBool();
            if (command->property == TextEdit::List)
                return m_document->format().value(QStringLiteral("list")).toInt() == TextFormat::Numbers;
            return state(name, "value") == values.value(name);
        };
        for (int i = 0; i < commands.size(); ++i) {
            const Command *command = commands.at(i);
            const QString name = QLatin1String(command->name);
            QVERIFY2(selectLine(i), command->name);
            QTRY_VERIFY2(state(name, "enabled").toBool(), command->name);
            const QString text = QStringLiteral("Ord ") + name;
            QTRY_COMPARE(selectedText(), text);
            if (command->property == TextEdit::TextCase) {
                QVERIFY(m_document->run(name, values.value(name)));
                QTRY_COMPARE(selectedText(), text.toUpper());
                m_document->undo();
                QTRY_COMPARE(selectedText(), text);
                m_document->redo();
                QTRY_COMPARE(selectedText(), text.toUpper());
                continue;
            }
            QVERIFY2(!shows(command), command->name);
            QVERIFY2(m_document->run(name, command->type == Command::Toggle ? QVariant(true) : values.value(name)), command->name);
            QTRY_VERIFY2(shows(command), command->name);
            m_document->undo();
            QTRY_VERIFY2(!shows(command), command->name);
            m_document->redo();
            QTRY_VERIFY2(shows(command), command->name);
            if (command->type == Command::Toggle) {
                QVERIFY(m_document->run(name, false));
                QTRY_VERIFY2(!shows(command), command->name);
                QVERIFY(m_document->run(name, true));
                QTRY_VERIFY2(shows(command), command->name);
            }
        }
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        m_document->close(id);
        id = openReady(path);
        QVERIFY(id);
        for (int i = 0; i < commands.size(); ++i) {
            QVERIFY2(selectLine(i), commands.at(i)->name);
            if (commands.at(i)->property == TextEdit::TextCase)
                QTRY_COMPARE(selectedText(), QStringLiteral("ORD TEXTCASE"));
            else
                QTRY_VERIFY2(shows(commands.at(i)), commands.at(i)->name);
        }

        // The document's own colours: the ribbon shows the one it is
        QTRY_VERIFY(!m_document->themeColors().isEmpty());
        qInfo() << m_document->themeColors().size() << "colours:" << m_document->themeColors().mid(0, 20);
        QCOMPARE(m_document->themeColors().size() % 10, 0);
        QVERIFY(selectLine(0));
        for (const int number : {4, 15, 28}) {
            QVERIFY(m_document->run(QStringLiteral("textColor"), QStringLiteral("theme:%1").arg(number)));
            QTRY_COMPARE(state(QStringLiteral("textColor"), "value").toString(), m_document->themeColors().at(number));
        }
        m_document->close(id);
    }

    // A table inserted from the ribbon, changed, given a style, kept in the file
    void tables()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Tabell"));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto size = [&] { return QSize(format("columns").toInt(), format("rows").toInt()); };
        TextEdit edit;
        edit.action = TextEdit::Type;
        edit.text = QStringLiteral("Før");
        m_document->type(edit);
        QTRY_VERIFY(m_document->canUndo());
        QVERIFY(!format("inTable").toBool());
        QVERIFY(!state("rowBelow", "enabled").toBool());
        QVERIFY(state("insertTable", "enabled").toBool());

        QVERIFY(m_document->run(QStringLiteral("insertTable"), QStringLiteral("3x2")));
        QTRY_VERIFY(format("inTable").toBool());
        QCOMPARE(size(), QSize(3, 2));
        QVERIFY(state("rowBelow", "enabled").toBool());
        QVERIFY(!state("merge", "enabled").toBool()); // one cell
        QVERIFY(state("split", "enabled").toBool());
        edit.text = QStringLiteral("A1");
        m_document->type(edit);
        // sdkjs selects what it added, and the cursor leaves the table when its last row goes:
        // each step starts in the first cell of the second row, below the paragraph before
        const auto inSecondRow = [&] {
            m_document->putCursor(QPointF(0.2, 0.01));
            m_document->pressKey(TextEdit::Down);
            m_document->pressKey(TextEdit::Down);
            m_document->pressKey(TextEdit::Home);
            QTest::qWait(400); // the keys answered
            return QTest::qWaitFor([&] { return m_document->hasCursor() && !m_document->hasSelection() && format("inTable").toBool(); }, 5000);
        };
        QVERIFY(inSecondRow());
        const QList<QPair<const char *, QSize>> steps = {
            {"rowBelow", QSize(3, 3)}, {"rowAbove", QSize(3, 4)}, {"columnRight", QSize(4, 4)}, {"columnLeft", QSize(5, 4)},
            {"deleteRow", QSize(5, 3)}, {"deleteColumn", QSize(4, 3)}, {"split", QSize(5, 3)}
        };
        for (const auto &step : steps) {
            const QSize before = size();
            QVERIFY(m_document->run(QLatin1String(step.first)));
            QTRY_COMPARE(size(), step.second);
            m_document->undo();
            QTRY_COMPARE(size(), before);
            m_document->redo();
            QTRY_COMPARE(size(), step.second);
            QVERIFY(inSecondRow());
        }
        // All of it selected, made one cell
        QVERIFY(m_document->run(QStringLiteral("selectTable")));
        QTRY_VERIFY(state("merge", "enabled").toBool());
        QVERIFY(m_document->hasSelection());
        QVERIFY(m_document->run(QStringLiteral("merge")));
        QTRY_VERIFY(!state("merge", "enabled").toBool());
        QTRY_COMPARE(format("rows").toInt(), 1);
        m_document->undo();
        QTRY_COMPARE(size(), QSize(5, 3));

        // The styles, as pictures
        QElapsedTimer time;
        time.start();
        m_document->askPreviews(QStringLiteral("tableStyles"), 160);
        QTRY_VERIFY(!m_document->previews().value(QStringLiteral("tableStyles")).toList().isEmpty());
        const QVariantList styles = m_document->previews().value(QStringLiteral("tableStyles")).toList();
        QVERIFY(styles.size() > 10);
        QTRY_VERIFY_WITH_TIMEOUT(!m_document->previews().value(QStringLiteral("tableStyles")).toList().last().toMap()
                                 .value(QStringLiteral("source")).toString().isEmpty(), 30000);
        qInfo() << styles.size() << "table styles drawn in" << time.elapsed() << "ms";
        const QVariantMap first = m_document->previews().value(QStringLiteral("tableStyles")).toList().first().toMap();
        PreviewImages images;
        QSize pictureSize;
        const QImage picture = images.requestImage(first.value(QStringLiteral("source")).toString().mid(int(strlen("image://previews/"))),
                                                   &pictureSize, QSize());
        QCOMPARE(picture.width(), 160);
        // Drawn: mostly paper, with lines
        int white = 0, dark = 0;
        for (int y = 0; y < picture.height(); ++y) {
            for (int x = 0; x < picture.width(); ++x) {
                const int grey = qGray(picture.pixel(x, y));
                white += grey > 240;
                dark += grey < 100;
            }
        }
        QVERIFY2(white > picture.width() * picture.height() / 2 && dark > 100, qPrintable(QStringLiteral("%1 %2").arg(white).arg(dark)));
        const QVariantMap chosen = styles.at(styles.size() / 2).toMap();
        QVERIFY(chosen.value(QStringLiteral("id")) != state("tableStyle", "value"));
        QVERIFY(m_document->run(QStringLiteral("tableStyle"), chosen.value(QStringLiteral("id"))));
        QTRY_COMPARE(state("tableStyle", "value"), chosen.value(QStringLiteral("id")));
        QCOMPARE(state("tableStyle", "text"), chosen.value(QStringLiteral("name")));
        qInfo() << "style" << chosen.value(QStringLiteral("name"));
        // Again: the same pictures until the new ones are there
        m_document->askPreviews(QStringLiteral("tableStyles"), 160);
        QTRY_VERIFY(m_document->previews().value(QStringLiteral("tableStyles")).toList().first().toMap()
                    .value(QStringLiteral("source")) != first.value(QStringLiteral("source")));

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        m_document->close(id);
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        m_document->pressKey(TextEdit::Down);
        QTRY_VERIFY(format("inTable").toBool());
        QCOMPARE(size(), QSize(5, 3));
        QCOMPARE(state("tableStyle", "text"), chosen.value(QStringLiteral("name")));
        QVERIFY(m_document->run(QStringLiteral("deleteTable")));
        QTRY_VERIFY(!format("inTable").toBool());
        m_document->undo();
        QTRY_VERIFY(format("inTable").toBool());
        m_document->close(id);
    }

    // Pictures from a file, moved and resized and wrapped; links; symbols
    void pictures()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Bilde"));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto drawing = [this] {
            const QVector<TextSelection::Drawing> &drawings = m_document->selection().drawings;
            if (drawings.isEmpty())
                return QRectF();
            QPolygonF corners;
            for (const QPointF &corner : drawings.first().corners)
                corners << corner;
            return corners.boundingRect();
        };
        TextEdit edit;
        edit.action = TextEdit::Type;
        edit.text = QStringLiteral("Før bildet ");
        m_document->type(edit);
        QTRY_VERIFY(m_document->canUndo());
        QVERIFY(!state("wrap", "enabled").toBool());
        QVERIFY(!state("removeLink", "enabled").toBool());

        // Larger than the app keeps, from a phone's camera: 3:2
        QImage big(3600, 2400, QImage::Format_RGB32);
        for (int y = 0; y < big.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(big.scanLine(y));
            for (int x = 0; x < big.width(); ++x)
                line[x] = qRgb(x * 255 / big.width(), y * 255 / big.height(), 128);
        }
        const QString file = m_home.filePath(QStringLiteral("files/foto.jpg"));
        QVERIFY(big.save(file, "JPEG", 85));
        m_document->insertPicture(QUrl::fromLocalFile(file).toString());
        QTRY_VERIFY_WITH_TIMEOUT(format("picture").toBool(), 10000);
        QTRY_VERIFY(!drawing().isEmpty());
        QRectF frame = drawing();
        qInfo() << "picture" << frame << "wrap" << format("wrap") << m_document->selection().drawings.first().canMove
                << m_document->selection().drawings.first().canResize;
        // Inside the page, as wide as it can be, and still 3:2 on an A4 or Letter page
        QVERIFY(frame.left() >= 0 && frame.right() <= 1 && frame.bottom() <= 1);
        const QSizeF page = m_document->pageSize();
        QVERIFY2(qAbs(frame.width() * page.width() / (frame.height() * page.height()) - 1.5) < 0.02, qPrintable(QString::number(frame.width())));
        QVERIFY(state("wrap", "enabled").toBool());
        QCOMPARE(state("wrap", "value").toInt(), 0); // in line with the text

        // Wrapped: square, then back
        QVERIFY(m_document->run(QStringLiteral("wrap"), 1));
        QTRY_COMPARE(format("wrap").toInt(), 1);
        QVERIFY(!m_document->run(QStringLiteral("wrap"), QStringLiteral("square")));

        // Smaller, from its lower right corner, then moved
        frame = drawing(); // a little higher
        const QPointF corner(frame.right(), frame.bottom());
        m_document->dragDrawing(corner, corner - QPointF(frame.width() / 2, frame.height() / 2));
        QTRY_VERIFY(!drawing().isEmpty() && drawing().width() < frame.width() * 0.75);
        const QRectF smaller = drawing();
        qInfo() << "smaller" << smaller;
        m_document->dragDrawing(smaller.center(), smaller.center() + QPointF(0.1, 0.1));
        QTRY_VERIFY(drawing().left() > smaller.left() + 0.05);
        QVERIFY(qAbs(drawing().width() - smaller.width()) < 0.01);
        qInfo() << "moved" << drawing();
        // As large as the file again; the page limits it
        QVERIFY(m_document->run(QStringLiteral("originalSize")));
        QTRY_VERIFY(drawing().width() > smaller.width() * 1.2);
        qInfo() << "original size" << drawing();
        QVERIFY(m_document->run(QStringLiteral("wrap"), 0));
        QTRY_COMPARE(format("wrap").toInt(), 0);

        // Deleted, and back
        QVERIFY(m_document->run(QStringLiteral("deletePicture")));
        QTRY_VERIFY(!format("picture").toBool());
        QVERIFY(m_document->selection().drawings.isEmpty());
        m_document->undo();
        QTRY_VERIFY(!drawing().isEmpty());

        // A link, typed after the picture
        m_document->putCursor(QPointF(0.9, 0.95));
        QTRY_VERIFY(m_document->hasCursor() && !format("picture").toBool());
        m_document->pressKey(TextEdit::End);
        m_document->pressKey(TextEdit::Enter);
        edit.text = QStringLiteral("Se ");
        m_document->type(edit);
        QTRY_COMPARE(m_document->selection().before, QStringLiteral("Se "));
        QVERIFY(!m_document->run(QStringLiteral("link"), QStringLiteral("javascript:alert(1)")));
        QVERIFY(m_document->run(QStringLiteral("link"), QStringLiteral("https://example.org/")));
        // The cursor is after it: in it, one back
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("example.org/")));
        m_document->pressKey(TextEdit::Left);
        QTRY_COMPARE(format("link").toString(), QStringLiteral("https://example.org/"));
        QVERIFY(state("removeLink", "enabled").toBool());
        QVERIFY(m_document->run(QStringLiteral("link"), QStringLiteral("https://example.com/")));
        // Its text was its address, and changes with it; the cursor is after it again
        QTRY_COMPARE(m_document->selection().before, QStringLiteral("Se https://example.com/"));
        m_document->pressKey(TextEdit::Left);
        QTRY_COMPARE(format("link").toString(), QStringLiteral("https://example.com/"));
        QVERIFY(m_document->run(QStringLiteral("removeLink")));
        QTRY_VERIFY(format("link").toString().isEmpty());
        m_document->undo();
        QTRY_COMPARE(format("link").toString(), QStringLiteral("https://example.com/"));
        m_document->pressKey(TextEdit::End);
        // A symbol, at the cursor; a word isn't one
        QVERIFY(!m_document->run(QStringLiteral("symbol"), QStringLiteral("abc")));
        QVERIFY(m_document->run(QStringLiteral("symbol"), QStringLiteral("\u00a9")));
        QTRY_VERIFY(m_document->selection().before.endsWith(QChar(0xa9)));
        // The camera's photo goes once it is in the document; no other file does
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        QVERIFY(QDir().mkpath(cache));
        const QString photo = cache + QStringLiteral("/photo-1.jpg");
        QVERIFY(QFile::copy(file, photo));
        m_document->insertPicture(file, true);
        m_document->insertPicture(photo, true);
        QTRY_VERIFY(!QFile::exists(photo));
        QVERIFY(QFile::exists(file));
        QTRY_COMPARE(m_document->selection().drawings.size(), 1);

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        m_document->close(id);
        QFile docx(path);
        QVERIFY(docx.open(QIODevice::ReadOnly));
        const QByteArray bytes = docx.readAll();
        QVERIFY(bytes.contains("word/media/"));
        qInfo() << "saved" << bytes.size() << "bytes";
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        m_document->putCursor(QPointF(frame.center().x(), frame.center().y()));
        QTRY_VERIFY(format("picture").toBool());
        m_document->close(id);
    }

    // A report with a title page of its own: no header there, the header and page numbers after it;
    // and the page's size, orientation, margins, columns and watermark
    void layout()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Rapport"));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        TextEdit edit;
        edit.action = TextEdit::Type;
        edit.text = QStringLiteral("Tittelside");
        m_document->type(edit);
        QTRY_VERIFY(m_document->canUndo());
        QTRY_VERIFY(format("pageWidth").toDouble() > 0);
        qInfo() << "new document:" << format("pageSize") << format("pageWidth") << format("pageHeight") << "margins"
                << format("margins") << "columns" << format("pageColumns") << "orientation" << format("orientation");
        QCOMPARE(format("orientation").toInt(), 0);
        // A4, from tools/a4-template.py; Word's normal margins
        QCOMPARE(format("pageSize").toString(), QStringLiteral("A4"));
        QCOMPARE(format("margins").toString(), QStringLiteral("normal"));
        QVERIFY(state("portrait", "on").toBool());
        QVERIFY(!state("landscape", "on").toBool());
        QVERIFY(state("header", "enabled").toBool());
        QVERIFY(!state("closeHeader", "enabled").toBool());

        QVERIFY(m_document->run(QStringLiteral("pageBreak")));
        edit.text = QStringLiteral("Innhold");
        m_document->type(edit);
        QTRY_COMPARE(m_document->pageCount(), 2);

        // The header, from the second page; then none on the first
        QTRY_COMPARE(m_document->selection().cursor.page, 1);
        QVERIFY(m_document->run(QStringLiteral("header")));
        QTRY_VERIFY(format("inHeaderFooter").toBool());
        QVERIFY(state("closeHeader", "enabled").toBool());
        QVERIFY(!state("pageBreak", "enabled").toBool());
        edit.text = QStringLiteral("Årsrapport 2026");
        m_document->type(edit);
        QTRY_COMPARE(m_document->selection().before, QStringLiteral("Årsrapport 2026"));
        QVERIFY(m_document->run(QStringLiteral("differentFirst"), true));
        QTRY_VERIFY(format("differentFirst").toBool());
        QVERIFY(m_document->run(QStringLiteral("closeHeader")));
        QTRY_VERIFY(!format("inHeaderFooter").toBool());
        // Page numbers, at the bottom in the middle: from the second page, as the first has its own
        m_document->putCursor(QPointF(0.5, 1.5));
        QTRY_COMPARE(m_document->selection().cursor.page, 1);
        QVERIFY(m_document->run(QStringLiteral("pageNumber"), QStringLiteral("footer-center")));
        QTRY_VERIFY(!format("inHeaderFooter").toBool());

        // The page, and back
        QVERIFY(m_document->run(QStringLiteral("margins"), QStringLiteral("narrow")));
        QTRY_COMPARE(format("margins").toString(), QStringLiteral("narrow"));
        QVERIFY(m_document->run(QStringLiteral("landscape"), true));
        QTRY_COMPARE(format("orientation").toInt(), 1);
        QVERIFY(format("pageWidth").toDouble() > format("pageHeight").toDouble());
        QTRY_VERIFY(m_document->pageSize().width() > m_document->pageSize().height());
        QVERIFY(state("landscape", "on").toBool());
        QVERIFY(m_document->run(QStringLiteral("portrait"), true));
        QTRY_COMPARE(format("orientation").toInt(), 0);
        QVERIFY(m_document->run(QStringLiteral("pageSize"), QStringLiteral("A5")));
        QTRY_COMPARE(format("pageSize").toString(), QStringLiteral("A5"));
        QVERIFY(qAbs(format("pageWidth").toDouble() - 148) < 1);
        QVERIFY(m_document->run(QStringLiteral("pageSize"), QStringLiteral("A4")));
        QTRY_COMPARE(format("pageSize").toString(), QStringLiteral("A4"));
        QVERIFY(m_document->run(QStringLiteral("columns"), 2));
        QTRY_COMPARE(format("pageColumns").toInt(), 2);
        QVERIFY(m_document->run(QStringLiteral("columns"), 1));
        QTRY_COMPARE(format("pageColumns").toInt(), 1);
        QVERIFY(m_document->run(QStringLiteral("watermark"), QStringLiteral("UTKAST")));
        QTRY_COMPARE(format("watermark").toString(), QStringLiteral("UTKAST"));
        QVERIFY(m_document->run(QStringLiteral("watermark"), QString()));
        QTRY_VERIFY(format("watermark").toString().isEmpty());
        m_document->undo();
        QTRY_COMPARE(format("watermark").toString(), QStringLiteral("UTKAST"));
        QVERIFY(!m_document->run(QStringLiteral("pageSize"), QStringLiteral("A9")));
        QVERIFY(!m_document->run(QStringLiteral("margins"), 3));

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        m_document->close(id);
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->pageCount(), 2);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        QTRY_COMPARE(format("margins").toString(), QStringLiteral("narrow"));
        QCOMPARE(format("watermark").toString(), QStringLiteral("UTKAST"));
        // The second page's header has the text, the first page's not
        m_document->putCursor(QPointF(0.5, 1.5));
        QTRY_COMPARE(m_document->selection().cursor.page, 1);
        QVERIFY(m_document->run(QStringLiteral("header")));
        QTRY_VERIFY(format("inHeaderFooter").toBool());
        // Beside the watermark's drawing
        QTRY_VERIFY2(m_document->selection().after.startsWith(QStringLiteral("Årsrapport 2026")),
                     qPrintable(m_document->selection().before + QLatin1Char('|') + m_document->selection().after
                                + QStringLiteral(" page %1 drawings %2").arg(m_document->selection().cursor.page).arg(m_document->selection().drawings.size())));
        QVERIFY(format("differentFirst").toBool());
        QVERIFY(m_document->run(QStringLiteral("closeHeader")));
        QTRY_VERIFY(!format("inHeaderFooter").toBool());
        m_document->putCursor(QPointF(0.5, 0.5));
        QTRY_COMPARE(m_document->selection().cursor.page, 0);
        QVERIFY(m_document->run(QStringLiteral("header")));
        QTRY_VERIFY(format("inHeaderFooter").toBool());
        QTest::qWait(300);
        qInfo() << "first page's header:" << m_document->selection().before << m_document->selection().after;
        QVERIFY(!m_document->selection().after.contains(QStringLiteral("Årsrapport")));
        // The footer of the second page has its number
        QVERIFY(m_document->run(QStringLiteral("closeHeader")));
        QTRY_VERIFY(!format("inHeaderFooter").toBool());
        m_document->putCursor(QPointF(0.5, 1.5));
        QTRY_COMPARE(m_document->selection().cursor.page, 1);
        QVERIFY(m_document->run(QStringLiteral("footer")));
        QTRY_VERIFY(format("inHeaderFooter").toBool());
        QTest::qWait(300);
        // Its page number is a field, which the text around the cursor leaves out; the rest is read
        QTRY_VERIFY(format("pageWidth").toDouble() > 0);
        edit.text = QStringLiteral("Side ");
        m_document->type(edit);
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("Side ")));
        m_document->close(id);
    }

    void findAndView()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy counted(m_document.data(), &DocumentController::wordsCounted);
        QSignalSpy navigated(m_document.data(), &DocumentController::navigated);
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Søk"));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        QTRY_VERIFY(!m_document->styles().isEmpty());
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto search = [this](const char *name) { return m_document->search().value(QLatin1String(name)).toInt(); };
        const auto type = [this](const QString &text) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = text;
            m_document->type(edit);
        };
        QCOMPARE(search("count"), -1);
        type(QStringLiteral("Fjorder"));
        run("style", QStringLiteral("Heading 1"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        type(QStringLiteral("\nFjord og fjell. FJORD er fint.\nVestlandet"));
        run("style", QStringLiteral("Heading 2"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 2"));
        type(QStringLiteral("\nFjorden er dyp."));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("dyp.")));

        // Any case, in words too: Fjorder, Fjord, FJORD, Fjorden
        m_document->find(QStringLiteral("fjord"), false, false);
        QTRY_COMPARE(search("count"), 4);
        QVERIFY(m_document->hasSelection());
        const int first = search("current");
        QVERIFY2(first >= 0 && first < 4, qPrintable(QString::number(first)));
        m_document->find(QStringLiteral("fjord"), false, false);
        QTRY_COMPARE(search("current"), (first + 1) % 4);
        m_document->find(QStringLiteral("fjord"), false, false, false);
        QTRY_COMPARE(search("current"), first);
        // Past the last one: the first again, and back
        for (int i = 0; i < 4 && search("current") != 3; ++i) {
            const int was = search("current");
            m_document->find(QStringLiteral("fjord"), false, false);
            QTRY_VERIFY(search("current") != was);
        }
        QCOMPARE(search("current"), 3);
        m_document->find(QStringLiteral("fjord"), false, false);
        QTRY_COMPARE(search("current"), 0);
        m_document->find(QStringLiteral("fjord"), false, false, false);
        QTRY_COMPARE(search("current"), 3);
        m_document->find(QStringLiteral("Fjord"), true, false);
        QTRY_COMPARE(search("count"), 3);
        m_document->find(QStringLiteral("fjord"), false, true);
        QTRY_COMPARE(search("count"), 2);
        m_document->find(QStringLiteral("havet"), false, false);
        QTRY_COMPARE(search("count"), 0);
        QCOMPARE(search("current"), -1);

        // The one selected, then the rest
        m_document->find(QStringLiteral("fjord"), false, true);
        QTRY_COMPARE(search("count"), 2);
        m_document->replace(QStringLiteral("fjord"), QStringLiteral("vik"), false, true, false);
        QTRY_COMPARE(search("count"), 1);
        QVERIFY(m_document->canUndo());
        m_document->replace(QStringLiteral("fjord"), QStringLiteral("vik"), false, true, true);
        QTRY_COMPARE(search("count"), 0);
        QCOMPARE(search("replaced"), 1);
        m_document->find(QStringLiteral("vik"), false, true);
        QTRY_COMPARE(search("count"), 2);
        m_document->undo();
        m_document->find(QStringLiteral("vik"), false, true);
        QTRY_COMPARE(search("count"), 1);
        m_document->replace(QStringLiteral("fjord"), QStringLiteral("vik"), false, false, true);
        QTRY_COMPARE(search("replaced"), 3);
        m_document->undo();
        m_document->endFind();
        QTRY_COMPARE(search("count"), -1);

        // The headings, and where they are
        QSignalSpy changed(m_document.data(), &DocumentController::changed);
        m_document->askHeadings();
        QTRY_COMPARE(m_document->contents().size(), 2);
        const QVariantMap heading = m_document->contents().at(1).toMap();
        qInfo() << "headings:" << m_document->contents();
        QCOMPARE(m_document->contents().at(0).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Fjorder"));
        QCOMPARE(m_document->contents().at(0).toMap().value(QStringLiteral("level")).toInt(), 1);
        QCOMPARE(heading.value(QStringLiteral("title")).toString(), QStringLiteral("Vestlandet"));
        QCOMPARE(heading.value(QStringLiteral("level")).toInt(), 2);
        QCOMPARE(heading.value(QStringLiteral("page")).toInt(), 1);
        QVERIFY(heading.value(QStringLiteral("place")).toDouble() > m_document->contents().at(0).toMap().value(QStringLiteral("place")).toDouble());

        m_document->countWords();
        QTRY_COMPARE(counted.size(), 1);
        qInfo() << "counted:" << counted.last().first();
        QVariantMap counts = counted.last().first().toMap();
        // Fjorder / Fjord og fjell. FJORD er fint. / Vestlandet / Fjorden er dyp.
        QCOMPARE(counts.value(QStringLiteral("words")).toInt(), 11);
        QCOMPARE(counts.value(QStringLiteral("paragraphs")).toInt(), 4);
        QCOMPARE(counts.value(QStringLiteral("pages")).toInt(), 1);

        // Mobile view: narrow pages, the same text
        const QSizeF a4 = m_document->pageSize();
        m_document->setMobileView(true, 30, 25, 1, 0.2);
        QVERIFY(m_document->mobileView());
        QVERIFY(format("mobileView").toBool());
        QTRY_VERIFY(m_document->pageSize().width() < 40);
        QTRY_VERIFY2(m_document->pageCount() > 1, qPrintable(QString::number(m_document->pageCount())));
        qInfo() << "mobile view:" << m_document->pageSize() << m_document->pageCount() << "pages";
        QTRY_COMPARE(navigated.size(), 1);
        QVERIFY(navigated.last().first().toDouble() >= 0);
        // At the end: undoing left the replaced words selected
        m_document->selectAll();
        m_document->pressKey(TextEdit::Right);
        QTRY_VERIFY(!m_document->hasSelection());
        type(QStringLiteral(" Sjø."));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("Sjø.")));
        m_document->find(QStringLiteral("vestlandet"), false, false);
        QTRY_COMPARE(search("count"), 1);
        m_document->endFind();
        m_document->countWords();
        QTRY_COMPARE(counted.size(), 2);
        counts = counted.last().first().toMap();
        QCOMPARE(counts.value(QStringLiteral("words")).toInt(), 12);
        QCOMPARE(counts.value(QStringLiteral("pages")).toInt(), -1);
        // Saving has the document's pages
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QVERIFY(m_document->mobileView());
        m_document->setMobileView(false, 0, 0, 1, -1);
        QVERIFY(!m_document->mobileView());
        QTRY_COMPARE(m_document->pageSize(), a4);
        QTRY_COMPARE(m_document->pageCount(), 1);

        // Finding while viewing; replacing is only for editing
        m_document->close(id);
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->pageSize(), a4);
        QVERIFY(!m_document->editing());
        m_document->find(QStringLiteral("sjø"), false, false);
        QTRY_COMPARE(search("count"), 1);
        QTRY_VERIFY(m_document->hasSelection());
        m_document->replace(QStringLiteral("sjø"), QStringLiteral("hav"), false, false, true);
        QTest::qWait(300);
        QCOMPARE(search("count"), 1);
        QVERIFY(!m_document->modified());
        m_document->setMobileView(true, 30, 25, 1, -1);
        QTRY_VERIFY(m_document->pageSize().width() < 40);
        m_document->close(id);
        QVERIFY(!m_document->mobileView());
    }

    void references()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy found(m_document.data(), &DocumentController::linkFound);
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Referanser"));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        QTRY_VERIFY(!m_document->styles().isEmpty());
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto type = [this](const QString &text) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = text;
            m_document->type(edit);
        };
        // A new search, its answer
        const auto search = [this](const QString &text) {
            const auto count = [this] { return m_document->search().value(QStringLiteral("count")).toInt(); };
            m_document->endFind();
            if (!QTest::qWaitFor([&] { return count() == -1; }, 5000))
                return -2;
            m_document->find(text, true, false);
            return QTest::qWaitFor([&] { return count() >= 0; }, 5000) ? count() : -1;
        };
        type(QStringLiteral("Innledning"));
        run("style", QStringLiteral("Heading 1"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        type(QStringLiteral("\nTekst med en fotnote"));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("fotnote")));
        QVERIFY(state("footnote", "enabled").toBool());
        QVERIFY(!state("backToText", "enabled").toBool());

        // A footnote: written in at once, then back to the text
        QVERIFY(m_document->run(QStringLiteral("footnote")));
        QTRY_VERIFY(format("inNote").toBool());
        QVERIFY(state("backToText", "enabled").toBool());
        QVERIFY(!state("footnote", "enabled").toBool());
        QVERIFY(!state("pageBreak", "enabled").toBool());
        type(QStringLiteral("Kilde: Snorre."));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("Snorre.")));
        QVERIFY(m_document->run(QStringLiteral("backToText")));
        QTRY_VERIFY(!format("inNote").toBool());
        QTRY_VERIFY2(m_document->selection().before.contains(QStringLiteral("fotnote")), qPrintable(m_document->selection().before));
        type(QStringLiteral(" og en sluttnote"));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("sluttnote")));
        QVERIFY(m_document->run(QStringLiteral("endnote")));
        QTRY_VERIFY(format("inNote").toBool());
        type(QStringLiteral("Se også sagaene."));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("sagaene.")));
        QVERIFY(m_document->run(QStringLiteral("backToText")));
        QTRY_VERIFY(!format("inNote").toBool());
        QVERIFY(m_document->run(QStringLiteral("footnoteFormat"), QStringLiteral("lowerRoman")));
        QVERIFY(m_document->run(QStringLiteral("endnoteFormat"), QStringLiteral("upperLetter")));
        QVERIFY(!m_document->run(QStringLiteral("footnoteFormat"), QStringLiteral("x\"); y(")));
        m_document->pressKey(TextEdit::End);
        type(QStringLiteral("."));
        QVERIFY(m_document->run(QStringLiteral("pageBreak")));
        type(QStringLiteral("Fjorder"));
        run("style", QStringLiteral("Heading 1"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        type(QStringLiteral("\nOm fjorder."));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("fjorder.")));
        QTRY_COMPARE(m_document->pageCount(), 2);
        QCOMPARE(search(QStringLiteral("Snorre")), 1);
        QCOMPARE(search(QStringLiteral("sagaene")), 1);
        m_document->endFind();

        // The table of contents, at the start: before the first heading
        m_document->putCursor(QPointF(0.2, 0.1));
        m_document->pressKey(TextEdit::Home);
        QTRY_VERIFY(m_document->hasCursor() && !m_document->hasSelection());
        QTRY_COMPARE(m_document->selection().cursor.page, 0);
        QVERIFY(state("insertContents", "enabled").toBool());
        QVERIFY(m_document->run(QStringLiteral("insertContents")));
        QTRY_COMPARE(search(QStringLiteral("Fjorder")), 2);
        // Its entry leads to the heading on the second page: found from the top
        m_document->endFind();
        m_document->putCursor(QPointF(0.5, 0.02));
        QTRY_COMPARE(m_document->selection().cursor.page, 0);
        QCOMPARE(search(QStringLiteral("Fjorder")), 2);
        QTRY_VERIFY(m_document->hasSelection());
        QTRY_COMPARE(m_document->selection().start.page, 0);
        const TextSelection::Line entry = m_document->selection().start;
        qInfo() << "entry" << entry.page << entry.top << entry.bottom;
        QCOMPARE(entry.page, 0);
        m_document->endFind();
        m_document->setEditing(false);
        m_document->findLink(entry.page, entry.top.x() + 0.01, (entry.top.y() + entry.bottom.y()) / 2, 0.01);
        QTRY_COMPARE(found.size(), 1);
        qInfo() << "followed" << found.last();
        QVERIFY(found.last().at(2).toString().isEmpty());
        QVERIFY(found.last().at(3).toDouble() >= 1);
        // Beside the text, above the footnote: no link
        m_document->findLink(0, 0.5, 0.6, 0.01);
        QTest::qWait(500);
        QCOMPARE(found.size(), 1);

        // A new heading, in the contents once they are updated
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        m_document->selectAll();
        m_document->pressKey(TextEdit::Right);
        type(QStringLiteral("\nSagaer"));
        run("style", QStringLiteral("Heading 1"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        QCOMPARE(search(QStringLiteral("Sagaer")), 1);
        m_document->endFind();
        QVERIFY(m_document->run(QStringLiteral("updateContents")));
        QTRY_COMPARE(search(QStringLiteral("Sagaer")), 2);
        m_document->endFind();

        // A web link, opened while editing; at the end, not on the match
        m_document->selectAll();
        m_document->pressKey(TextEdit::Right);
        QTRY_VERIFY(!m_document->hasSelection());
        type(QStringLiteral("\nSe "));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("Se ")));
        QVERIFY(m_document->run(QStringLiteral("link"), QStringLiteral("https://example.org/")));
        QTRY_VERIFY(m_document->selection().before.endsWith(QStringLiteral("example.org/")));
        m_document->pressKey(TextEdit::Left);
        QTRY_VERIFY(state("openLink", "enabled").toBool());
        m_document->openLinkAtCursor();
        QTRY_COMPARE(found.size(), 2);
        QCOMPARE(found.last().at(2).toString(), QStringLiteral("https://example.org/"));

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        m_document->close(id);
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->pageCount(), 2);
        QCOMPARE(search(QStringLiteral("Snorre")), 1);
        QCOMPARE(search(QStringLiteral("sagaene")), 1);
        QCOMPARE(search(QStringLiteral("Fjorder")), 2);
        QCOMPARE(search(QStringLiteral("Sagaer")), 2);
        m_document->endFind();
        m_document->close(id);
    }

    // A PDF opened again in the PDF editor: marks, ink and a text box, saved into the file
    void pdfAnnotations()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copies(m_document.data(), &DocumentController::copySaved);
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)).toBool(); };
        const auto fileHas = [](const QString &file, const char *what) {
            QFile pdf(file);
            return pdf.open(QIODevice::ReadOnly) && pdf.readAll().contains(what);
        };
        const QString folder = m_home.filePath(QStringLiteral("pdf"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/merknader.pdf");
        QVERIFY(QFile::copy(payload("samples/contents.pdf"), path));
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        const qint64 before = QFileInfo(path).size();

        // Viewed first, as always
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->info().finished && !m_document->pdfEditor());
        QVERIFY(m_document->canEditPdf() && !m_document->canEdit());
        const int pages = m_document->pageCount();
        QCOMPARE(pages, 8);
        id = m_document->editPdf();
        QVERIFY(id);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->pdfEditor() && !m_document->info().finished);
        QCOMPARE(m_document->kind(), DocumentController::Pdf);
        QCOMPARE(m_document->pageCount(), pages);
        QVERIFY(m_document->canEdit() && !m_document->canEditPdf());
        QCOMPARE(m_document->editPdf(), 0);
        m_document->setEditing(true);
        QTRY_VERIFY(format("pdf"));
        QVERIFY(!m_document->modified());

        // "water bridge" on the second page, in mm
        const QSizeF size = m_document->pages().at(1);
        const auto at = [size](double x, double y) { return QPointF(x / size.width(), 1 + y / size.height()); };
        QVERIFY(!state("markHighlight", "enabled").toBool());
        m_document->select(at(26, 43.4), at(46, 43.4));
        QTRY_VERIFY(m_document->hasSelection());
        // Handles from the selected areas
        QVERIFY(m_document->selection().start.isValid() && m_document->selection().end.isValid());
        QCOMPARE(m_document->selection().start.page, 1);
        QVERIFY(m_document->selection().start.top.x() < m_document->selection().end.top.x());
        QVERIFY(state("markHighlight", "enabled").toBool());
        QVERIFY(!state("deleteAnnotation", "enabled").toBool());
        QVERIFY(m_document->run(QStringLiteral("markHighlight"), QStringLiteral("FFEB3B")));
        QTRY_VERIFY(m_document->modified() && m_document->canUndo());
        QVERIFY(!m_document->run(QStringLiteral("markUnderline"), QStringLiteral("red")));
        QVERIFY(!m_document->run(QStringLiteral("markUnderline"), QString()));
        m_document->clearSelection();
        QTRY_VERIFY(!m_document->hasSelection());
        m_document->select(at(26, 49.8), at(46, 49.8));
        QTRY_VERIFY(m_document->hasSelection());
        QVERIFY(m_document->run(QStringLiteral("markStrikeout"), QStringLiteral("E53935")));
        m_document->clearSelection();
        QTRY_VERIFY(!m_document->hasSelection());

        // The pen, in its colour; then the eraser instead
        QVERIFY(m_document->run(QStringLiteral("penColor"), QStringLiteral("1e88e5")));
        QCOMPARE(m_document->format().value(QStringLiteral("penColor")).toString(), QStringLiteral("1E88E5"));
        QVERIFY(!m_document->run(QStringLiteral("penWidth"), 0));
        QVERIFY(m_document->run(QStringLiteral("penWidth"), 2));
        QCOMPARE(m_document->format().value(QStringLiteral("penWidth")).toDouble(), 2.0);
        QVERIFY(m_document->run(QStringLiteral("pen"), true));
        QTRY_VERIFY(format("pen"));
        QVERIFY(state("pen", "on").toBool());
        QVariantList stroke;
        for (int i = 0; i <= 10; ++i)
            stroke.append(at(50 + 5 * i, 150 + 2 * i));
        m_document->drawInk(stroke);
        QVERIFY(m_document->run(QStringLiteral("eraser"), true));
        QTRY_VERIFY(format("eraser") && !format("pen"));
        QVERIFY(m_document->run(QStringLiteral("eraser"), false));
        QTRY_VERIFY(!format("eraser") && !format("pen"));
        // Without the pen a finger doesn't draw
        m_document->drawInk(stroke);

        // A text box, written in; a tap elsewhere ends it
        m_document->addTextBox(at(100, 250));
        QTRY_VERIFY(format("textBox"));
        TextEdit edit;
        edit.action = TextEdit::Type;
        edit.text = QStringLiteral("Fjordnotat");
        m_document->type(edit);
        m_document->putCursor(at(180, 288));
        QTRY_VERIFY(!format("textBox"));

        // The ink, tapped: selected, deleted, back again
        m_document->putCursor(at(75, 160));
        QTRY_VERIFY(format("annotation"));
        QVERIFY(state("deleteAnnotation", "enabled").toBool());
        QVERIFY(m_document->run(QStringLiteral("deleteAnnotation")));
        QTRY_VERIFY(!format("annotation"));
        m_document->saveCopy(folder, QStringLiteral("uten blekk"), QStringLiteral("pdf"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 1, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        const QString copy = folder + QStringLiteral("/uten blekk.pdf");
        QVERIFY(fileHas(copy, "/Highlight") && !fileHas(copy, "/Ink"));
        m_document->undo();

        // Into the file: another PDF reader sees them as annotations
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(saved.last().at(1).toString(), QStringLiteral("merknader.pdf"));
        QTRY_VERIFY(!m_document->modified());
        for (const char *kind : {"/Highlight", "/StrikeOut", "/Ink", "/FreeText"})
            QVERIFY2(fileHas(path, kind), kind);
        QVERIFY(QFileInfo(path).size() > before);
        QCOMPARE(QDir(folder).entryList(QDir::Files | QDir::Hidden).size(), 2);

        // The work kept as a PDF, offered again in the PDF editor
        QVERIFY(m_document->run(QStringLiteral("pen"), true));
        QTRY_VERIFY(format("pen"));
        m_document->drawInk(stroke);
        QTRY_VERIFY(m_document->modified());
        QSignalSpy kept(m_document.data(), &DocumentController::recoveryChanged);
        m_document->keepWork();
        QTRY_COMPARE_WITH_TIMEOUT(kept.size(), 1, OpenTimeout);
        QVERIFY(m_document->recoveryTime(path).isValid());
        m_document->close(id);
        id = m_document->restore(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->pdfEditor());
        QCOMPARE(m_document->filePath(), path);
        QTRY_VERIFY(m_document->modified());
        m_document->close(id);
        m_document->discardRecovery(path);

        // Viewed again: the same pages
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->info().finished);
        QCOMPARE(m_document->pageCount(), pages);
        m_document->close(id);
    }

    // A form filled in, in the PDF editor (engine-test/make-form.py): text fields, a check box,
    // radio buttons, a combo box and a list box; a required field that is empty, and a signature
    void pdfForms()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto enabled = [this](const char *command) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QStringLiteral("enabled")).toBool();
        };
        const QString folder = m_home.filePath(QStringLiteral("forms"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/skjema.pdf");
        QVERIFY(QFile::copy(payload("samples/form.pdf"), path));
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->emptyRequiredFields(), 0); // only seen in the editor
        id = m_document->editPdf();
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->pdfEditor());
        m_document->setEditing(true);
        QTRY_VERIFY(format("pdf").toBool());

        // The fields, each place of them; the email must be filled in
        const QVector<DocumentInfo::Field> fields = m_document->info().fields;
        QStringList names;
        for (const DocumentInfo::Field &field : fields)
            names.append(field.name + QLatin1Char(':') + field.type);
        QCOMPARE(names, QStringLiteral("name:text email:text agree:checkBox size:radioButton size:radioButton"
                                                 " colour:comboBox fruit:listBox").split(QLatin1Char(' ')));
        for (const DocumentInfo::Field &field : fields)
            QVERIFY(field.empty && field.page == 0 && field.required == (field.name == QLatin1String("email")));
        // [180 168 460 192] in points from the top of a page of 595 by 842
        QVERIFY(qAbs(fields.at(1).area.x() - 180 / 595.0) < 0.002 && qAbs(fields.at(1).area.y() - 168 / 842.0) < 0.002);
        QVERIFY(qAbs(fields.at(1).area.width() - 280 / 595.0) < 0.002 && qAbs(fields.at(1).area.height() - 24 / 842.0) < 0.002);
        QCOMPARE(m_document->emptyRequiredFields(), 1);
        QCOMPARE(m_document->requiredFields().size(), 1);
        QCOMPARE(m_document->requiredFields().at(0).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("email"));
        QVERIFY(enabled("nextField"));
        QVERIFY(qAbs(m_document->nextRequiredField(0) - 168 / 842.0) < 0.002);
        QVERIFY(qAbs(m_document->nextRequiredField(0.5) - 168 / 842.0) < 0.002); // the first again
        QVERIFY(enabled("signature"));

        const QSizeF size = m_document->pages().at(0);
        const auto at = [size](double x, double y) { return QPointF(x / size.width(), y / size.height()); };
        const auto write = [this](const char *text) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = QString::fromUtf8(text);
            m_document->type(edit);
        };
        m_document->putCursor(at(100, 46));
        QTRY_VERIFY(format("textBox").toBool());
        write("Kari Nordmann");
        m_document->putCursor(at(100, 63.5));
        QTRY_VERIFY(format("textBox").toBool());
        write("kari@example.com");
        const auto filled = [this](const char *name) {
            for (const DocumentInfo::Field &field : m_document->info().fields)
                if (field.name == QLatin1String(name))
                    return !field.empty;
            return false;
        };
        QTRY_VERIFY(filled("name"));
        m_document->putCursor(at(56, 82)); // agree
        QTRY_VERIFY(filled("agree"));
        m_document->putCursor(at(95, 99.5)); // Large
        QTRY_VERIFY(filled("size"));
        QTRY_COMPARE(m_document->emptyRequiredFields(), 0);
        QVERIFY(!enabled("nextField"));
        QCOMPARE(m_document->nextRequiredField(0), -1.0);
        QTRY_VERIFY(m_document->modified());

        // A combo box: its options, one chosen
        QVERIFY(format("fieldType").toString().isEmpty());
        m_document->putCursor(at(90, 117));
        QTRY_COMPARE(format("fieldType").toString(), QStringLiteral("comboBox"));
        QCOMPARE(format("fieldOptions").toStringList(), QStringLiteral("Red Green Blue").split(QLatin1Char(' ')));
        m_document->chooseFieldOption(7); // not there
        m_document->chooseFieldOption(2);
        QTRY_COMPARE(format("fieldChosen").toList(), QVariantList({2}));
        // A list box
        m_document->putCursor(at(90, 140));
        QTRY_COMPARE(format("fieldType").toString(), QStringLiteral("listBox"));
        QCOMPARE(format("fieldOptions").toStringList(), QStringLiteral("Apple Pear Plum").split(QLatin1Char(' ')));
        m_document->chooseFieldOption(1);
        QTRY_COMPARE(format("fieldChosen").toList(), QVariantList({1}));
        m_document->putCursor(at(150, 280));
        QTRY_VERIFY(format("fieldType").toString().isEmpty());

        // A signature, drawn: only the part with the line, on the page, selected then
        const QString signature = m_document->signatureFile();
        QImage drawn(300, 120, QImage::Format_ARGB32);
        drawn.fill(Qt::transparent);
        for (int x = 40; x < 260; ++x)
            for (int width = -2; width <= 2; ++width)
                drawn.setPixel(x, 60 + int(20 * std::sin(x / 15.0)) + width, qRgba(0, 0, 128, 255));
        QVERIFY(drawn.save(signature, "PNG"));
        QVERIFY(!m_document->addSignature(signature, QRectF(), at(105, 185), 50));
        QVERIFY(!QFile::exists(signature));
        QVERIFY(drawn.save(signature, "PNG"));
        QVERIFY(m_document->addSignature(signature, QRectF(40, 38, 220, 44), at(105, 185), 50));
        QTRY_VERIFY(!m_document->selection().drawings.isEmpty());
        QVERIFY(!QFile::exists(signature));
        const TextSelection::Drawing picture = m_document->selection().drawings.first();
        qreal left = 1, right = 0;
        for (const QPointF &corner : picture.corners)
            left = qMin(left, corner.x()), right = qMax(right, corner.x());
        QVERIFY(qAbs((right - left) * size.width() - 50) < 1);
        QVERIFY(qAbs((left + right) / 2 * size.width() - 105) < 1);

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QFile pdf(path);
        QVERIFY(pdf.open(QIODevice::ReadOnly));
        QVERIFY(pdf.readAll().contains("/Image"));
        pdf.close();
        m_document->close(id);

        // Opened again: all of it filled in
        id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        id = m_document->editPdf();
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QVERIFY(m_document->pdfEditor());
        QCOMPARE(m_document->info().fields.size(), 7);
        for (const DocumentInfo::Field &field : m_document->info().fields)
            QVERIFY2(!field.empty, qPrintable(field.name));
        QCOMPARE(m_document->emptyRequiredFields(), 0);
        m_document->close(id);
    }

    void copiedFormat()
    {
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Kopiert"));
        const int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        const auto enabled = [this](const char *command) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QStringLiteral("enabled")).toBool();
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        QVERIFY(!m_document->run(QStringLiteral("bold"), true)); // not editing
        m_document->setEditing(true);
        QTRY_VERIFY(m_document->hasCursor());
        QTRY_VERIFY(enabled("copyFormat"));
        QVERIFY(!enabled("pasteFormat"));
        QVERIFY(!enabled("highlight")); // without a selection
        QVERIFY(!enabled("restartNumbering"));
        QVERIFY(!m_document->run(QStringLiteral("nothing")));
        QVERIFY(!m_document->run(QStringLiteral("bold"), 1));

        TextEdit edit;
        edit.action = TextEdit::Type;
        run("italic", true);
        run("size", 20);
        edit.text = QStringLiteral("Fra");
        m_document->type(edit);
        run("copyFormat");
        QTRY_VERIFY(enabled("pasteFormat"));
        QCOMPARE(format("size").toReal(), 20.0);
        run("italic", false);
        run("size", 10);
        edit.text = QStringLiteral(" til");
        m_document->type(edit);
        QTRY_VERIFY(!format("italic").toBool());
        for (int i = 0; i < 3; ++i)
            m_document->pressKey(TextEdit::Left, true);
        QTRY_VERIFY(enabled("highlight"));
        QCOMPARE(format("size").toReal(), 10.0);
        run("pasteFormat");
        QTRY_VERIFY(format("italic").toBool());
        QCOMPARE(format("size").toReal(), 20.0);
        m_document->undo();
        QTRY_VERIFY(!format("italic").toBool());
        QCOMPARE(format("size").toReal(), 10.0);
        // Clearing it
        run("bold", true);
        QTRY_VERIFY(format("bold").toBool());
        run("clearFormat");
        QTRY_VERIFY(!format("bold").toBool());
        // More indent and less: in a list, its level; else where the paragraph starts
        run("indentMore");
        run("indentLess");
        run("numbers", true);
        QTRY_VERIFY(enabled("restartNumbering"));
        m_document->close(id);
    }

    void paragraphs()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        const auto type = [this](const QString &done) {
            TextEdit edit;
            edit.action = TextEdit::Type;
            edit.text = done;
            m_document->type(edit);
        };
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto openReady = [this](const QString &path) {
            const int id = m_document->open(path);
            if (!QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready
                                              || m_document->state() == DocumentController::Failed; }, OpenTimeout)
                    || m_document->state() != DocumentController::Ready)
                return 0;
            m_document->setEditing(true);
            return QTest::qWaitFor([&] { return m_document->hasCursor(); }, 5000) ? id : 0;
        };
        // The text of the document, with the lists' numbers
        const auto text = [this, &copied] {
            m_document->selectAll();
            m_document->copy();
            const int before = copied.size();
            if (!QTest::qWaitFor([&] { return copied.size() > before; }, 5000))
                return QString();
            m_document->pressKey(TextEdit::Right);
            return copied.last().first().toString();
        };
        const auto line = [this](int number) {
            m_document->selectAll();
            m_document->pressKey(TextEdit::Left);
            for (int i = 0; i < number; ++i)
                m_document->pressKey(TextEdit::Down);
        };

        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Avsnitt"));
        int id = openReady(path);
        QVERIFY(id);
        QTRY_VERIFY(!m_document->styles().isEmpty());
        qInfo() << "styles:" << m_document->styles();
        QVERIFY(m_document->styles().contains(QStringLiteral("Heading 1")));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Normal"));
        QCOMPARE(format("list").toInt(), int(DocumentController::NoList));
        QCOMPARE(format("align").toInt(), int(DocumentController::AlignLeft));
        QVERIFY(!format("rtl").toBool());
        qInfo() << "the paragraph:" << format("lineSpacing") << format("spaceBefore") << format("spaceAfter") << format("firstLine");

        // A heading, and the paragraph after it as the style has it
        type(QStringLiteral("Innhold"));
        run("style", QStringLiteral("Heading 1"));
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        m_document->pressKey(TextEdit::Enter);
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Normal"));

        // A list of two levels: the second one by indenting
        run("list", QStringLiteral("1.1."));
        QTRY_COMPARE(format("list").toInt(), int(DocumentController::Numbers));
        type(QStringLiteral("Første"));
        m_document->pressKey(TextEdit::Enter);
        run("indentMore");
        type(QStringLiteral("Under"));
        m_document->pressKey(TextEdit::Enter);
        run("indentLess");
        type(QStringLiteral("Andre"));
        QTRY_VERIFY(text().contains(QStringLiteral("1.1.")));
        QString all = text();
        qInfo() << "the list:" << all;
        QVERIFY(all.contains(QStringLiteral("2.")));
        // Out of the list, and bullets
        m_document->pressKey(TextEdit::Enter);
        run("list", QStringLiteral("none"));
        QTRY_COMPARE(format("list").toInt(), int(DocumentController::NoList));
        // Only that paragraph
        QCOMPARE(text(), all + QStringLiteral("\r\n"));
        run("list", QStringLiteral("dot"));
        QTRY_COMPARE(format("list").toInt(), int(DocumentController::Bullets));
        type(QStringLiteral("Punkt"));
        m_document->pressKey(TextEdit::Enter);
        m_document->pressKey(TextEdit::Enter); // an empty item ends the list
        QTRY_COMPARE(format("list").toInt(), int(DocumentController::NoList));

        // The paragraph's layout
        type(QStringLiteral("Slutt"));
        run("alignCenter", true);
        run("lineSpacing", 1.5);
        run("spaceBefore", 12);
        run("spaceAfter", 6);
        run("firstLine", 12.5);
        run("rtl", true);
        QTRY_VERIFY(format("rtl").toBool());
        QCOMPARE(format("align").toInt(), int(DocumentController::AlignCenter));
        QCOMPARE(format("lineSpacing").toReal(), 1.5);
        QCOMPARE(format("spaceBefore").toReal(), 12.0);
        QCOMPARE(format("spaceAfter").toReal(), 6.0);
        QCOMPARE(format("firstLine").toReal(), 12.5);
        run("rtl", false);
        // Nonsense changes nothing
        run("list", QStringLiteral("x"));
        run("lineSpacing", 0);
        run("style", QStringLiteral(" "));
        run("spaceBefore", -3);
        QTRY_VERIFY(!format("rtl").toBool());
        QCOMPARE(format("align").toInt(), int(DocumentController::AlignCenter));
        QCOMPARE(format("lineSpacing").toReal(), 1.5);
        QCOMPARE(format("spaceBefore").toReal(), 12.0);
        QCOMPARE(format("list").toInt(), int(DocumentController::NoList));
        QCOMPARE(format("style").toString(), QStringLiteral("Normal"));
        m_document->undo();
        QTRY_VERIFY(format("rtl").toBool());
        m_document->redo();
        QTRY_VERIFY(!format("rtl").toBool());

        // Kept in the file
        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        m_document->close(id);
        id = openReady(path);
        QVERIFY(id);
        QTRY_COMPARE(format("style").toString(), QStringLiteral("Heading 1"));
        line(2);
        QTRY_COMPARE(format("list").toInt(), int(DocumentController::Numbers));
        line(6);
        QTRY_COMPARE(format("align").toInt(), int(DocumentController::AlignCenter));
        QCOMPARE(format("lineSpacing").toReal(), 1.5);
        QCOMPARE(format("firstLine").toReal(), 12.5);
        QCOMPARE(text(), all.left(all.lastIndexOf(QStringLiteral("Andre")) + 5) + QStringLiteral("\r\n\u00B7\tPunkt\r\nSlutt\r\n"));

        // Numbering from 1 again, and on
        line(3);
        run("restartNumbering");
        QTRY_VERIFY(text().contains(QStringLiteral("1. Andre")) || text().contains(QStringLiteral("1.\tAndre")));
        line(3); // text() put the cursor at the end
        run("continueNumbering");
        QTRY_VERIFY(text().contains(QStringLiteral("2. Andre")) || text().contains(QStringLiteral("2.\tAndre")));
        m_document->close(id);
    }

    // Stage 30: a presentation's text, its slides and their layouts; saved as a pptx
    void presentations()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        QSignalSpy navigated(m_document.data(), &DocumentController::navigated);
        const auto format = [this](const char *name) { return m_document->format().value(QLatin1String(name)); };
        const auto state = [this](const char *command, const char *what) {
            return m_document->commandState().value(QLatin1String(command)).toMap().value(QLatin1String(what));
        };
        const auto copiedText = [this, &copied] {
            const int before = copied.size();
            m_document->copy();
            return QTest::qWaitFor([&] { return copied.size() > before; }, 5000) ? copied.last().first().toString().trimmed() : QString();
        };
        const auto openReady = [this](const QString &path) {
            const int id = m_document->open(path);
            return QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready
                                              || m_document->state() == DocumentController::Failed; }, OpenTimeout)
                    && m_document->state() == DocumentController::Ready ? id : 0;
        };
        // The title placeholder of Euro-Office's empty presentation, on a slide
        const auto title = [](int slide) { return QPointF(0.5, slide + 0.45); };

        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.pptx")), QStringLiteral("pptx"));
        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.odp")), QStringLiteral("pptx"));
        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.docx")), QStringLiteral("docx"));
        QVERIFY(m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Bad"), QStringLiteral("ppt")).isEmpty());
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Lysbilder"), QStringLiteral("pptx"));
        QVERIFY(path.endsWith(QLatin1String("/Lysbilder.pptx")));
        int id = openReady(path);
        QVERIFY(id);
        QCOMPARE(m_document->kind(), DocumentController::Presentation);
        QCOMPARE(m_document->pageCount(), 1);
        QVERIFY(m_document->canEdit());
        // The ribbon: the tab Slides, and no pages, notes or styles
        const auto names = [this](const QString &tab) {
            QStringList list;
            for (const QVariant &command : m_document->commands(tab))
                list.append(command.toMap().value(QStringLiteral("name")).toString());
            return list;
        };
        QVERIFY(names(QStringLiteral("slides")).contains(QStringLiteral("addSlide")));
        QVERIFY(names(QStringLiteral("insert")).contains(QStringLiteral("insertTextBox")));
        QVERIFY(!names(QString()).contains(QStringLiteral("pageBreak")));
        QVERIFY(!names(QString()).contains(QStringLiteral("style")));
        QVERIFY(!names(QString()).contains(QStringLiteral("markHighlight")));
        QVERIFY(names(QStringLiteral("references")).isEmpty());

        m_document->setEditing(true);
        QVERIFY(m_document->editing());
        QTRY_COMPARE(format("slide").toInt(), 0);
        QTRY_COMPARE(format("slideCount").toInt(), 1);
        QVERIFY(!state("deleteSlide", "enabled").toBool());
        QVERIFY(state("addSlide", "enabled").toBool());

        // Text in the title
        m_document->putCursor(title(0));
        QTRY_VERIFY(m_document->hasCursor());
        QCOMPARE(m_document->selection().cursor.page, 0);
        m_document->paste(QStringLiteral("Fjordtittel"));
        QTRY_VERIFY(m_document->modified());
        QTRY_VERIFY(m_document->selection().before.endsWith(QLatin1String("Fjordtittel")));
        const TextSelection::Line cursor = m_document->selection().cursor;
        QVERIFY2(cursor.top.x() > 0.5 && cursor.top.x() < 0.9 && cursor.top.y() > 0.1 && cursor.bottom.y() < 0.6,
                 qPrintable(QStringLiteral("%1 %2").arg(cursor.top.x()).arg(cursor.top.y())));
        m_document->selectAll();
        QTRY_VERIFY(m_document->hasSelection());
        QCOMPARE(copiedText(), QStringLiteral("Fjordtittel"));
        // The handles are at the selection's ends, on the slide
        const TextSelection selection = m_document->selection();
        QVERIFY(selection.start.isValid() && selection.end.isValid());
        QCOMPARE(selection.start.page, 0);
        QVERIFY(std::abs(selection.start.top.x() - selection.areas.first().rect.left()) < 0.02);
        QVERIFY(std::abs(selection.end.top.x() - selection.areas.last().rect.right()) < 0.02);
        // A format, from the ribbon
        QVERIFY(m_document->run(QStringLiteral("bold"), true));
        QTRY_VERIFY(state("bold", "on").toBool());
        QVERIFY(m_document->run(QStringLiteral("textColor"), QStringLiteral("C00000")));
        QTRY_COMPARE(state("textColor", "value").toString(), QStringLiteral("C00000"));
        QVERIFY(m_document->run(QStringLiteral("alignRight"), true));
        QTRY_VERIFY(state("alignRight", "on").toBool());

        // Slides: each new one is current, and shown
        navigated.clear();
        QVERIFY(m_document->run(QStringLiteral("addSlide"), QVariant()));
        QTRY_COMPARE(m_document->pageCount(), 2);
        QTRY_COMPARE(format("slide").toInt(), 1);
        QTRY_VERIFY(!navigated.isEmpty());
        QCOMPARE(navigated.last().first().toDouble(), 1.0);
        QVERIFY(state("deleteSlide", "enabled").toBool());
        QVERIFY(state("slideEarlier", "enabled").toBool());
        QVERIFY(!state("slideLater", "enabled").toBool());
        QVERIFY(m_document->run(QStringLiteral("duplicateSlide"), QVariant()));
        QTRY_COMPARE(m_document->pageCount(), 3);
        QTRY_COMPARE(format("slide").toInt(), 2);
        QVERIFY(m_document->run(QStringLiteral("slideEarlier"), QVariant()));
        QTRY_COMPARE(format("slide").toInt(), 1);
        QVERIFY(m_document->run(QStringLiteral("slideLater"), QVariant()));
        QTRY_COMPARE(format("slide").toInt(), 2);
        QVERIFY(m_document->run(QStringLiteral("hideSlide"), true));
        QTRY_VERIFY(state("hideSlide", "on").toBool());
        QVERIFY(m_document->run(QStringLiteral("hideSlide"), false));
        QTRY_VERIFY(!state("hideSlide", "on").toBool());
        QVERIFY(m_document->run(QStringLiteral("hideSlide"), true));
        QTRY_VERIFY(state("hideSlide", "on").toBool());

        // The first one moved down, and back
        m_document->goToSlide(0);
        QTRY_COMPARE(format("slide").toInt(), 0);
        QVERIFY(m_document->run(QStringLiteral("slideLater"), QVariant()));
        QTRY_COMPARE(format("slide").toInt(), 1);
        m_document->putCursor(title(1));
        QTRY_VERIFY(m_document->hasCursor());
        QCOMPARE(m_document->selection().cursor.page, 1);
        QTRY_COMPARE(m_document->selection().before + m_document->selection().after, QStringLiteral("Fjordtittel"));
        QVERIFY(m_document->run(QStringLiteral("slideEarlier"), QVariant()));
        QTRY_COMPARE(format("slide").toInt(), 0);

        // Layouts, as pictures; another for the second slide
        m_document->goToSlide(1);
        QTRY_COMPARE(format("slide").toInt(), 1);
        m_document->askPreviews(QStringLiteral("layouts"), 120);
        QTRY_VERIFY(m_document->previews().value(QStringLiteral("layouts")).toList().size() > 3);
        const QVariantList layouts = m_document->previews().value(QStringLiteral("layouts")).toList();
        QTRY_VERIFY(format("layout").toInt() >= 0);
        const int layout = format("layout").toInt();
        int other = -1;
        for (const QVariant &one : layouts)
            if (one.toMap().value(QStringLiteral("id")).toInt() != layout && other < 0)
                other = one.toMap().value(QStringLiteral("id")).toInt();
        QVERIFY(other >= 0);
        QVERIFY(m_document->run(QStringLiteral("slideLayout"), other));
        QTRY_COMPARE(format("layout").toInt(), other);
        QTRY_VERIFY(!layouts.first().toMap().value(QStringLiteral("source")).toString().isEmpty()
                    || !m_document->previews().value(QStringLiteral("layouts")).toList().first().toMap().value(QStringLiteral("source")).toString().isEmpty());

        // A text box in the middle of the slide, with the cursor in it
        m_document->addTextBox(QPointF(0.5, 1.5));
        QTRY_VERIFY(m_document->hasCursor());
        m_document->paste(QStringLiteral("Boks"));
        QTRY_VERIFY(m_document->selection().before.endsWith(QLatin1String("Boks")));
        QCOMPARE(m_document->selection().cursor.page, 1);

        // The hidden third goes; not the last one
        m_document->goToSlide(2);
        QTRY_COMPARE(format("slide").toInt(), 2);
        QVERIFY(m_document->run(QStringLiteral("deleteSlide"), QVariant()));
        QTRY_COMPARE(m_document->pageCount(), 2);

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(m_document->filePath(), path);
        // Copies as OpenDocument and PDF
        QSignalSpy copies(m_document.data(), &DocumentController::copySaved);
        const QString folder = m_home.filePath(QStringLiteral("files"));
        m_document->saveCopy(folder, QStringLiteral("Kopi"), QStringLiteral("odp"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 1, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        QVERIFY(QFileInfo(folder + QStringLiteral("/Kopi.odp")).size() > 1000);
        m_document->exportPdf();
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 2, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        QVERIFY(QFileInfo(folder + QStringLiteral("/Lysbilder.pdf")).size() > 1000);
        QVERIFY(!m_document->modified());
        m_document->close(id);

        id = openReady(path);
        QVERIFY(id);
        QCOMPARE(m_document->pageCount(), 2);
        m_document->setEditing(true);
        m_document->putCursor(title(0));
        QTRY_VERIFY(m_document->hasCursor());
        m_document->selectAll();
        QTRY_VERIFY(m_document->hasSelection());
        QCOMPARE(copiedText(), QStringLiteral("Fjordtittel"));
        QTRY_VERIFY(state("bold", "on").toBool());
        m_document->goToSlide(1);
        QTRY_COMPARE(format("slide").toInt(), 1);
        QTRY_VERIFY(!state("hideSlide", "on").toBool());
        QCOMPARE(format("layout").toInt(), other);

        // Unsaved work is kept as a pptx, and comes back
        m_document->putCursor(title(0));
        QTRY_VERIFY(m_document->hasCursor());
        m_document->paste(QStringLiteral(" igjen"));
        QTRY_VERIFY(m_document->modified());
        m_document->keepWork();
        QTRY_VERIFY_WITH_TIMEOUT(m_document->recoveryTime(path).isValid(), OpenTimeout);
        m_document->close(id);
        id = m_document->restore(path, QString());
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(m_document->pageCount(), 2);
        QTRY_VERIFY(m_document->modified());
        m_document->discardRecovery(path);
        m_document->close(id);
    }

    // Cells: values and formulas typed in, worked out, saved and opened again
    void spreadsheets()
    {
        QSignalSpy saved(m_document.data(), &DocumentController::saved);
        QSignalSpy copied(m_document.data(), &DocumentController::copied);
        const auto cell = [this](const char *what) { return m_document->cells().value(QLatin1String(what)); };
        const auto openReady = [this](const QString &path) {
            const int id = m_document->open(path);
            return QTest::qWaitFor([&] { return m_document->state() == DocumentController::Ready
                                              || m_document->state() == DocumentController::Failed; }, OpenTimeout)
                    && m_document->state() == DocumentController::Ready ? id : 0;
        };
        // What a cell shows: its value, as copied
        const auto shown = [this, &copied](int column, int row) {
            m_document->selectCells(column, row, column, row);
            const int before = copied.size();
            m_document->copy();
            return QTest::qWaitFor([&] { return copied.size() > before; }, 5000) ? copied.last().first().toString().trimmed() : QString();
        };

        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.xlsx")), QStringLiteral("xlsx"));
        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.ods")), QStringLiteral("xlsx"));
        QCOMPARE(Recovery::formatFor(QStringLiteral("/a/b.csv")), QStringLiteral("xlsx"));
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Regneark"), QStringLiteral("xlsx"));
        QVERIFY(path.endsWith(QLatin1String("/Regneark.xlsx")));
        int id = openReady(path);
        QVERIFY(id);
        QCOMPARE(m_document->kind(), DocumentController::Spreadsheet);
        QVERIFY(m_document->canEdit());
        QVERIFY(m_document->cells().isEmpty()); // not while viewing
        m_document->selectCells(1, 1, 1, 1);
        QTest::qWait(300);
        QVERIFY(m_document->cells().isEmpty());

        QSignalSpy functions(m_document.data(), &DocumentController::functionsChanged);
        m_document->setEditing(true);
        QVERIFY(m_document->editing());
        QTRY_VERIFY(!m_document->functions().isEmpty());
        QVERIFY(m_document->functions().contains(QStringLiteral("SUM")));
        QVERIFY(m_document->functions().contains(QStringLiteral("AVERAGE")));
        QStringList sorted = m_document->functions();
        std::sort(sorted.begin(), sorted.end());
        QCOMPARE(m_document->functions(), sorted);

        // Two numbers and their sum
        m_document->selectCells(0, 0, 0, 0);
        QTRY_COMPARE(cell("name").toString(), QStringLiteral("A1"));
        m_document->setCellText(QStringLiteral("12"));
        m_document->selectCells(0, 1, 0, 1);
        m_document->setCellText(QStringLiteral("30"));
        m_document->selectCells(0, 2, 0, 2);
        m_document->setCellText(QStringLiteral("=SUM(A1:A2)"));
        m_document->selectCells(1, 0, 1, 0);
        m_document->setCellText(QStringLiteral("Fjord"));
        QTRY_VERIFY(m_document->modified());
        QTRY_VERIFY(m_document->canUndo());
        QTRY_COMPARE(cell("name").toString(), QStringLiteral("B1"));
        QCOMPARE(cell("text").toString(), QStringLiteral("Fjord"));
        m_document->selectCells(0, 2, 0, 2);
        QTRY_COMPARE(cell("name").toString(), QStringLiteral("A3"));
        QCOMPARE(cell("text").toString(), QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(cell("col").toInt(), 0);
        QCOMPARE(cell("row").toInt(), 2);
        QCOMPARE(shown(0, 2), QStringLiteral("42"));
        // Worked out again
        m_document->selectCells(0, 0, 0, 0);
        m_document->setCellText(QStringLiteral("100"));
        QCOMPARE(shown(0, 2), QStringLiteral("130"));
        // A range, the active cell first
        m_document->selectCells(0, 1, 2, 3);
        QTRY_COMPARE(cell("c2").toInt(), 2);
        QCOMPARE(cell("c1").toInt(), 0);
        QCOMPARE(cell("r1").toInt(), 1);
        QCOMPARE(cell("r2").toInt(), 3);
        QCOMPARE(cell("name").toString(), QStringLiteral("A2"));
        // Emptied, and back
        m_document->selectCells(1, 0, 1, 0);
        m_document->clearCells();
        QTRY_COMPARE(cell("text").toString(), QString());
        m_document->undo();
        QTRY_COMPARE(cell("text").toString(), QStringLiteral("Fjord"));
        // Text that looks like a formula's start, and quotes
        m_document->selectCells(2, 0, 2, 0);
        m_document->setCellText(QStringLiteral("Bob's \"bok\""));
        QTRY_COMPARE(cell("text").toString(), QStringLiteral("Bob's \"bok\""));

        m_document->save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, OpenTimeout);
        QCOMPARE(saved.last().at(0).toInt(), int(DocumentController::Saved));
        QCOMPARE(m_document->filePath(), path);
        QVERIFY(!m_document->modified());
        // Copies as OpenDocument and csv
        QSignalSpy copies(m_document.data(), &DocumentController::copySaved);
        const QString folder = m_home.filePath(QStringLiteral("files"));
        m_document->saveCopy(folder, QStringLiteral("Kopi"), QStringLiteral("ods"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 1, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        QVERIFY(QFileInfo(folder + QStringLiteral("/Kopi.ods")).size() > 1000);
        m_document->saveCopy(folder, QStringLiteral("Kopi"), QStringLiteral("csv"));
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 2, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        QFile csv(folder + QStringLiteral("/Kopi.csv"));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        const QString lines = QString::fromUtf8(csv.readAll());
        QVERIFY2(lines.contains(QLatin1String("100")) && lines.contains(QLatin1String("130")) && lines.contains(QLatin1String("Fjord")),
                 qPrintable(lines));
        m_document->exportPdf();
        QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 3, OpenTimeout);
        QCOMPARE(copies.last().at(0).toInt(), int(DocumentController::Saved));
        QVERIFY(QFileInfo(folder + QStringLiteral("/Regneark.pdf")).size() > 1000);
        QVERIFY(!m_document->modified());
        m_document->close(id);

        id = openReady(path);
        QVERIFY(id);
        m_document->setEditing(true);
        m_document->selectCells(0, 2, 0, 2);
        QTRY_COMPARE(cell("text").toString(), QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(shown(0, 2), QStringLiteral("130"));
        QCOMPARE(shown(1, 0), QStringLiteral("Fjord"));

        // Unsaved work is kept as an xlsx, and comes back
        m_document->selectCells(0, 1, 0, 1);
        m_document->setCellText(QStringLiteral("1"));
        QTRY_VERIFY(m_document->modified());
        m_document->keepWork();
        QTRY_VERIFY_WITH_TIMEOUT(m_document->recoveryTime(path).isValid(), OpenTimeout);
        // A copy, not saved
        m_document->selectCells(5, 5, 5, 5);
        QTRY_COMPARE(cell("name").toString(), QStringLiteral("F6"));
        QVERIFY(m_document->modified());
        m_document->close(id);
        id = m_document->restore(path, QString());
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        QTRY_VERIFY(m_document->modified());
        m_document->setEditing(true);
        QCOMPARE(shown(0, 2), QStringLiteral("101"));
        m_document->discardRecovery(path);
        m_document->close(id);
    }

    // The commands of the ribbon a presentation has, on text in a slide: each one does something
    void presentationCommands()
    {
        const auto state = [this](const QString &command, const char *what) {
            return m_document->commandState().value(command).toMap().value(QLatin1String(what));
        };
        const QMap<QString, QVariant> values = {
            {QStringLiteral("font"), QStringLiteral("Liberation Mono")},
            {QStringLiteral("size"), 9.0},
            {QStringLiteral("textColor"), QStringLiteral("C00000")},
            {QStringLiteral("highlight"), QStringLiteral("00FF00")},
            {QStringLiteral("lineSpacing"), 1.5}
        };
        // Not alone, or nothing to show
        const QStringList elsewhere = {QStringLiteral("textCase"), QStringLiteral("clearFormat"), QStringLiteral("indentLess"),
                                       QStringLiteral("indentMore"), QStringLiteral("alignLeft")};
        const QString path = m_document->newDocument(m_home.filePath(QStringLiteral("files")), QStringLiteral("Kommandoer"), QStringLiteral("pptx"));
        const int id = m_document->open(path);
        QTRY_COMPARE_WITH_TIMEOUT(m_document->state(), DocumentController::Ready, OpenTimeout);
        m_document->setEditing(true);
        m_document->putCursor(QPointF(0.5, 0.45));
        QTRY_VERIFY(m_document->hasCursor());
        m_document->paste(QStringLiteral("Ord"));
        QTRY_VERIFY(m_document->modified());
        for (const QVariant &item : m_document->commands(QStringLiteral("home"))) {
            const QString name = item.toMap().value(QStringLiteral("name")).toString();
            const Command *command = Command::find(name);
            if (elsewhere.contains(name))
                continue;
            m_document->selectAll();
            QTRY_VERIFY2(m_document->hasSelection(), qPrintable(name));
            QTRY_VERIFY2(state(name, "enabled").toBool(), qPrintable(name));
            const bool toggle = command->type == Command::Toggle;
            QVERIFY2(toggle || values.contains(name), qPrintable(name));
            QVERIFY2(m_document->run(name, toggle ? QVariant(true) : values.value(name)), qPrintable(name));
            if (command->property == TextEdit::List)
                QTRY_VERIFY2(m_document->format().value(QStringLiteral("list")).toInt() != TextFormat::NoList, qPrintable(name));
            else if (toggle)
                QTRY_VERIFY2(state(name, "on").toBool(), qPrintable(name));
            else
                QTRY_COMPARE(state(name, "value"), values.value(name));
            m_document->undo();
        }

        // A table, and its tab's commands
        m_document->addTextBox(QPointF(0.5, 0.8));
        QTRY_VERIFY(m_document->hasCursor());
        QVERIFY(m_document->run(QStringLiteral("insertTable"), QStringLiteral("3x2")));
        QTRY_VERIFY(m_document->format().value(QStringLiteral("inTable")).toBool());
        QTRY_COMPARE(m_document->format().value(QStringLiteral("rows")).toInt(), 2);
        QCOMPARE(m_document->format().value(QStringLiteral("columns")).toInt(), 3);
        QTRY_VERIFY(m_document->hasCursor());
        const TextSelection::Line cell = m_document->selection().cursor;
        QVERIFY(m_document->run(QStringLiteral("rowBelow"), QVariant()));
        QTRY_COMPARE(m_document->format().value(QStringLiteral("rows")).toInt(), 3);
        // sdkjs selects the new row: into the first cell again, as a finger does
        m_document->putCursor(QPointF(cell.top.x() + 0.05, cell.page + (cell.top.y() + cell.bottom.y()) / 2));
        QTest::qWait(500);
        QTRY_VERIFY(m_document->hasCursor());
        QVERIFY(m_document->run(QStringLiteral("deleteColumn"), QVariant()));
        QTRY_COMPARE(m_document->format().value(QStringLiteral("columns")).toInt(), 2);
        QVERIFY(m_document->run(QStringLiteral("deleteTable"), QVariant()));
        QTRY_VERIFY(!m_document->format().value(QStringLiteral("inTable")).toBool());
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
    // As the ribbon does
    void run(const char *command, const QVariant &value = QVariant())
    {
        m_document->run(QLatin1String(command), value);
    }

    QTemporaryDir m_home;
    EnginePaths m_paths;
    QString m_temporary;
    QScopedPointer<DocumentController> m_document;
};

QTEST_GUILESS_MAIN(TestDocument)
#include "tst_document.moc"
