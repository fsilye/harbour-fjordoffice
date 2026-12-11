// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Opens damaged and odd files one after the other, as a user of the app would: each is opened and
// its first pages drawn, refused, or can be cancelled, and the engine goes on. A crash ends the test.
// The files are made from the samples, or come from the directory in $BAD_FILES.

#include "engine/DocumentController.h"

#include <QDir>
#include <QMetaEnum>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include <unistd.h>

namespace
{
    const int OpenTimeout = 30000; // then it is cancelled
    const int CloseTimeout = 10000;

    long residentMb()
    {
        QFile statm(QStringLiteral("/proc/self/statm"));
        return statm.open(QIODevice::ReadOnly) ? statm.readAll().split(' ').value(1).toLong() * sysconf(_SC_PAGE_SIZE) / 1048576 : 0;
    }
}

class TestBadFiles : public QObject
{
    Q_OBJECT

private slots:
    void badFiles()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        QString directory = QString::fromLocal8Bit(qgetenv("BAD_FILES"));
        if (directory.isEmpty()) {
            directory = home.filePath(QStringLiteral("files"));
            QCOMPARE(QProcess::execute(QStringLiteral("python3"),
                                       {QStringLiteral(SOURCE_DIR "/make-bad-files.py"),
                                        QStringLiteral(PAYLOAD_DIR "/samples"), directory, QStringLiteral("6")}), 0);
        }
        EnginePaths paths;
        paths.install = QStringLiteral(PAYLOAD_DIR);
        paths.data = home.filePath(QStringLiteral("data"));
        paths.cache = home.filePath(QStringLiteral("cache"));
        paths.buildId = QStringLiteral("test");
        paths.converter = QStringLiteral(CONVERTER);
        DocumentController document(paths);

        QMap<QByteArray, int> results;
        const QMetaEnum errors = QMetaEnum::fromType<DocumentController::Error>();
        const QFileInfoList files = QDir(directory).entryInfoList(QDir::Files, QDir::Name);
        QVERIFY(files.size() > 50);
        for (const QFileInfo &file : files) {
            QElapsedTimer time;
            time.start();
            fprintf(stderr, "%s\n", qPrintable(file.fileName())); // if the next is the end
            const int id = document.open(file.filePath());
            const bool ended = QTest::qWaitFor([&] {
                return document.state() == DocumentController::Failed
                        || (document.state() == DocumentController::Ready && !document.layoutPending());
            }, OpenTimeout);
            // Its first pages, as the app draws them
            if (ended && document.state() == DocumentController::Ready) {
                PageLayout layout;
                layout.set(document.pages().mid(0, 3), 1080, 0);
                const QVector<TileKey> tiles = layout.tiles(QRectF(0, 0, 1080, layout.height())).mid(0, 6);
                int drawn = 0;
                const auto count = connect(&document, &DocumentController::tileDrawn, this, [&drawn] { ++drawn; });
                document.draw(this, 0, tiles);
                for (int page = 0; page < 3; ++page)
                    document.findLink(page, 0.5, 0.5, 1);
                const bool all = QTest::qWaitFor([&] { return drawn == tiles.size(); }, OpenTimeout);
                disconnect(count);
                if (!all)
                    ++results["still drawing"];
            }
            QByteArray result = "cancelled";
            if (document.state() == DocumentController::Ready)
                result = ended ? "opened" : "still counting";
            else if (document.state() == DocumentController::Failed)
                result = errors.valueToKey(document.error());
            ++results[result];
            fprintf(stderr, "%-40s %s, %lld ms, %ld MB\n", qPrintable(file.fileName()), result.constData(),
                    time.elapsed(), residentMb());
            document.close(id);
            // The marker goes when the engine is free again
            QVERIFY2(QTest::qWaitFor([&] { return !QFile::exists(paths.marker()); }, CloseTimeout), qPrintable(file.fileName()));
        }
        qInfo() << results;
        QVERIFY(results.value("opened") > 0);
        QVERIFY(results.value("Damaged") > 0);

        const int id = document.open(QStringLiteral(PAYLOAD_DIR "/samples/sample.docx"));
        QTRY_COMPARE_WITH_TIMEOUT(document.state(), DocumentController::Ready, OpenTimeout);
        QCOMPARE(document.pageCount(), 1);
        document.close(id);
    }
};

int main(int argc, char *argv[])
{
    qputenv("QTEST_FUNCTION_TIMEOUT", "3600000"); // all the files are one function
    QCoreApplication app(argc, argv);
    TestBadFiles test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_badfiles.moc"
