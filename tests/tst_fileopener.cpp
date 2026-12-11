// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What other apps send. The call itself needs a session bus (dbus-run-session); without one that
// part is skipped.

#include "platform/FileOpener.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QtTest>

class TestFileOpener : public QObject
{
    Q_OBJECT

private slots:
    void paths_data()
    {
        QTest::addColumn<QString>("address");
        QTest::addColumn<QString>("path");
        QTest::newRow("address") << QStringLiteral("file:///home/a/Documents/b.docx") << QStringLiteral("/home/a/Documents/b.docx");
        QTest::newRow("encoded") << QStringLiteral("file:///home/a/b%20%23%20100%25%20%C3%A6.pdf") << QString::fromUtf8("/home/a/b # 100% æ.pdf");
        QTest::newRow("not encoded") << QString::fromUtf8("file:///home/a/b æ.pdf") << QString::fromUtf8("/home/a/b æ.pdf");
        QTest::newRow("path") << QString::fromUtf8("/home/a/b # 100%25 æ.pdf") << QString::fromUtf8("/home/a/b # 100%25 æ.pdf");
        QTest::newRow("detour") << QStringLiteral("/home/a/../a//b.pdf") << QStringLiteral("/home/a/b.pdf");
        QTest::newRow("web") << QStringLiteral("https://example.org/b.docx") << QString();
        QTest::newRow("relative") << QStringLiteral("b.docx") << QString();
        QTest::newRow("empty") << QString() << QString();
    }

    void paths()
    {
        QFETCH(QString, address);
        QFETCH(QString, path);
        QCOMPARE(FileOpener::pathOf(address), path);
    }

    // With the names in the .desktop file, as the system does it
    void called()
    {
        if (!QDBusConnection::sessionBus().isConnected())
            QSKIP("No session bus");
        QHash<QString, QString> entries;
        QFile desktop(QStringLiteral(SOURCE_DIR "/../harbour-fjordoffice.desktop"));
        QVERIFY(desktop.open(QIODevice::ReadOnly));
        for (const QString &line : QString::fromUtf8(desktop.readAll()).split(QLatin1Char('\n')))
            entries.insert(line.section(QLatin1Char('='), 0, 0), line.section(QLatin1Char('='), 1));
        const QString service = entries.value(QStringLiteral("X-Maemo-Service"));
        QCOMPARE(service, entries.value(QStringLiteral("OrganizationName")) + QLatin1Char('.')
                 + entries.value(QStringLiteral("ApplicationName")));
        const QString method = entries.value(QStringLiteral("X-Maemo-Method"));

        FileOpener opener;
        QVERIFY(opener.listen());
        QSignalSpy requests(&opener, &FileOpener::requested);
        const auto call = [&](const QStringList &addresses) {
            QDBusMessage message = QDBusMessage::createMethodCall(
                    service, entries.value(QStringLiteral("X-Maemo-Object-Path")),
                    method.section(QLatin1Char('.'), 0, -2), method.section(QLatin1Char('.'), -1));
            message << addresses;
            return QDBusConnection::sessionBus().call(message).type();
        };
        QCOMPARE(call({QStringLiteral("file:///home/a/b.docx")}), QDBusMessage::ReplyMessage);
        QCOMPARE(call({}), QDBusMessage::ReplyMessage); // the icon
        QCOMPARE(requests.size(), 2);
        QCOMPARE(requests.at(0).at(0).toString(), QStringLiteral("/home/a/b.docx"));
        QCOMPARE(requests.at(1).at(0).toString(), QString());
    }
};

QTEST_GUILESS_MAIN(TestFileOpener)
#include "tst_fileopener.moc"
