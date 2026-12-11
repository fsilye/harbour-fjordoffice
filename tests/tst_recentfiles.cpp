// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/RecentFiles.h"

#include <QAbstractItemModelTester>
#include <QTemporaryDir>
#include <QtTest>

namespace
{
    QStringList list(const QList<QByteArray> &names)
    {
        QStringList result;
        for (const QByteArray &name : names)
            result.append(QString::fromUtf8(name));
        return result;
    }
}

class TestRecentFiles : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_home.reset(new QTemporaryDir);
        QVERIFY(m_home->isValid());
        // As /tmp may be a link
        m_folder = QFileInfo(m_home->path()).canonicalFilePath();
        qputenv("HOME", m_folder.toLocal8Bit());
    }

    void newestFirst()
    {
        RecentFiles files(store());
        QAbstractItemModelTester tester(&files);
        const QString a = make("a.docx"), b = make("b.XLSX"), c = make("c.pdf");
        files.add(a);
        files.add(b);
        files.add(c);
        QCOMPARE(names(files), list({"c.pdf", "b.XLSX", "a.docx"}));
        files.add(a);
        QCOMPARE(names(files), list({"a.docx", "c.pdf", "b.XLSX"}));
        // The same file by another way
        files.add(m_folder + QStringLiteral("/./c.pdf"));
        QVERIFY(QFile::link(b, m_folder + QStringLiteral("/link.xlsx")));
        files.add(m_folder + QStringLiteral("/link.xlsx"));
        QCOMPARE(names(files), list({"b.XLSX", "c.pdf", "a.docx"}));
        QCOMPARE(value(files, 0, RecentFiles::KindRole).toString(), QStringLiteral("spreadsheet"));
        QCOMPARE(value(files, 1, RecentFiles::KindRole).toString(), QStringLiteral("pdf"));
        QVERIFY(qAbs(value(files, 0, RecentFiles::OpenedRole).toDateTime().secsTo(QDateTime::currentDateTime())) < 5);
    }

    void kept()
    {
        const QString a = make("a.docx"), b = make("b # 100% æøå.odt");
        {
            RecentFiles files(store());
            files.add(a);
            files.add(b);
            files.setPlace(a, 12.25);
            files.setPlace(QStringLiteral("/not/in/the/list.docx"), 3);
            files.setPlace(b, -1);
            files.setTextOptions(b, 14, 2);
            files.setTextOptions(b, 99, 2);
            files.setTextOptions(QStringLiteral("/not/in/the/list.csv"), 14, 2);
        }
        RecentFiles files(store());
        QCOMPARE(names(files), list({"b # 100% æøå.odt", "a.docx"}));
        QCOMPARE(files.place(a), 12.25);
        QCOMPARE(files.place(b), 0.0);
        QCOMPARE(files.encoding(b), 14);
        QCOMPARE(files.delimiter(b), 2);
        QCOMPARE(files.encoding(a), -1);
        QCOMPARE(files.delimiter(QStringLiteral("/not/in/the/list.csv")), -1);
        QCOMPARE(files.place(QStringLiteral("/not/in/the/list.docx")), 0.0);
        QVERIFY(value(files, 0, RecentFiles::OpenedRole).toDateTime().isValid());
        // Opening it again doesn't forget the place
        files.add(a);
        QCOMPARE(files.place(a), 12.25);
    }

    void removing()
    {
        const QString a = make("a.docx"), b = make("b.docx"), c = make("c.docx");
        RecentFiles files(store());
        QAbstractItemModelTester tester(&files);
        files.add(a);
        files.add(b);
        files.add(c);
        files.remove(b);
        files.remove(b);
        QCOMPARE(names(files), list({"c.docx", "a.docx"}));
        QSignalSpy counts(&files, &RecentFiles::countChanged);
        files.clear();
        QCOMPARE(counts.size(), 1);
        QCOMPARE(files.count(), 0);
        QCOMPARE(RecentFiles(store()).count(), 0);
        // Never the documents themselves
        QVERIFY(QFile::exists(a) && QFile::exists(b) && QFile::exists(c));
    }

    void missing()
    {
        const QString a = make("a.docx");
        RecentFiles files(store());
        files.add(a);
        QVERIFY(!value(files, 0, RecentFiles::MissingRole).toBool());
        QVERIFY(QFile::rename(a, a + QStringLiteral(".away")));
        files.refresh();
        QVERIFY(value(files, 0, RecentFiles::MissingRole).toBool());
        QVERIFY(value(RecentFiles(store()), 0, RecentFiles::MissingRole).toBool());
        QVERIFY(QFile::rename(a + QStringLiteral(".away"), a));
        files.refresh();
        QVERIFY(!value(files, 0, RecentFiles::MissingRole).toBool());
    }

    void limit()
    {
        RecentFiles files(store());
        QAbstractItemModelTester tester(&files);
        for (int i = 0; i < RecentFiles::Limit + 3; ++i)
            files.add(QStringLiteral("/nowhere/%1.docx").arg(i));
        QCOMPARE(files.count(), int(RecentFiles::Limit));
        QCOMPARE(names(files).first(), QStringLiteral("%1.docx").arg(RecentFiles::Limit + 2));
        QCOMPARE(names(files).last(), QStringLiteral("3.docx"));
    }

    void damagedStore_data()
    {
        QTest::addColumn<QByteArray>("contents");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("cut") << QByteArray("[{\"path\": \"/a.doc");
        QTest::newRow("object") << QByteArray("{\"path\": \"/a.docx\"}");
        QTest::newRow("entries") << QByteArray("[1, null, {}, {\"path\": \"relative.docx\"}, {\"path\": 5}]");
    }

    void damagedStore()
    {
        QFETCH(QByteArray, contents);
        QFile file(store());
        QVERIFY(QDir().mkpath(QFileInfo(store()).path()));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size());
        file.close();
        RecentFiles files(store());
        QCOMPARE(files.count(), 0);
        files.add(make("a.docx"));
        QCOMPARE(RecentFiles(store()).count(), 1);
    }

    void folders()
    {
        QCOMPARE(RecentFiles::folderOf(m_folder + QStringLiteral("/Documents/Work/a.docx")), QStringLiteral("Documents/Work"));
        QCOMPARE(RecentFiles::folderOf(QStringLiteral("/run/media/someone/CARD/a.docx")), QStringLiteral("CARD"));
        QCOMPARE(RecentFiles::folderOf(QStringLiteral("/run/media/someone/CARD/Work/a.docx")), QStringLiteral("CARD/Work"));
        QCOMPARE(RecentFiles::folderOf(QStringLiteral("/srv/a.docx")), QStringLiteral("/srv"));
    }

private:
    QString store() const { return m_folder + QStringLiteral("/data/recent.json"); }

    QString make(const char *name) const
    {
        const QString path = m_folder + QLatin1Char('/') + QString::fromUtf8(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Can't write %s", name);
        return path;
    }

    static QVariant value(const RecentFiles &files, int row, int role) { return files.data(files.index(row), role); }

    static QStringList names(const RecentFiles &files)
    {
        QStringList result;
        for (int row = 0; row < files.count(); ++row)
            result.append(value(files, row, RecentFiles::NameRole).toString());
        return result;
    }

    QScopedPointer<QTemporaryDir> m_home;
    QString m_folder;
};

QTEST_GUILESS_MAIN(TestRecentFiles)
#include "tst_recentfiles.moc"
