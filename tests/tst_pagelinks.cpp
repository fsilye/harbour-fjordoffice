// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/PageLinks.h"

#include <QtTest>

class TestPageLinks : public QObject
{
    Q_OBJECT

private slots:
    void contents()
    {
        DocumentInfo info = book();
        info.readContents("1\t0\t0\tFirst\n2\t1\t148.5\tBl\xc3\xa5b\xc3\xa6r  (half)\n"
                          "1\t2\t999\tBelow the page\n1\t3\t0\tNo such page\n1\t-1\t0\tNor this\n1\t0\t0\t\nnonsense\n");
        QCOMPARE(info.contents.size(), 3);
        QCOMPARE(info.contents.at(0).title, QStringLiteral("First"));
        QCOMPARE(info.contents.at(0).place, 0.0);
        QCOMPARE(info.contents.at(1).title, QString::fromUtf8("Bl\xc3\xa5b\xc3\xa6r (half)"));
        QCOMPARE(info.contents.at(1).level, 2);
        QCOMPARE(info.contents.at(1).place, 1.5);
        QVERIFY(info.contents.at(2).place < 3);
        info.readContents("");
        QVERIFY(info.contents.isEmpty());
    }

    void links()
    {
        const QVector<PageLink> links = PageLinks::read("21\t29.7\t42\t29.7\t2\t148.5\t\n"
                                                        "0\t0\t10\t10\t-1\t0\thttps://example.com/a?b=c\n"
                                                        "0\t0\t10\t10\t-1\t0\tfile:///etc/passwd\n"
                                                        "0\t0\t10\t10\t7\t0\t\nnonsense\n", 0, book());
        QCOMPARE(links.size(), 2);
        QVERIFY(qAbs(links.at(0).area.x() - 0.1) < 1e-9 && qAbs(links.at(0).area.height() - 0.1) < 1e-9);
        QCOMPARE(links.at(0).place, 2.5);
        QVERIFY(links.at(0).address.isEmpty());
        QCOMPARE(links.at(1).address, QStringLiteral("https://example.com/a?b=c"));
        QVERIFY(PageLinks::read("0\t0\t10\t10\t1\t0\t\n", 9, book()).isEmpty());
    }

    void nearest()
    {
        QVector<PageLink> links(2);
        links[0].area = QRectF(0.1, 0.1, 0.2, 0.01);
        links[0].place = 1;
        links[1].area = QRectF(0.1, 0.12, 0.2, 0.01);
        links[1].place = 2;
        const QSizeF size(210, 297);
        const auto at = [&](double x, double y) { return PageLinks::at(links, QPointF(x, y), 0.03, size).place; };
        QCOMPARE(at(0.2, 0.105), 1.0);
        QCOMPARE(at(0.2, 0.114), 1.0);
        QCOMPARE(at(0.2, 0.116), 2.0);
        QCOMPARE(at(0.32, 0.125), 2.0);
        QCOMPARE(at(0.34, 0.125), -1.0);
        QCOMPARE(at(0.2, 0.14), 2.0);
        QCOMPARE(at(0.2, 0.16), -1.0);
    }

    void addresses_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("address");
        const auto row = [](const char *text, const char *address) {
            QTest::newRow(text) << QString::fromUtf8(text) << QString::fromUtf8(address);
        };
        row("https://example.com/a?b=1&c=%C3%A5", "https://example.com/a?b=1&c=%C3%A5");
        row("http://example.com.", "http://example.com");
        row("http://example.com/a),", "http://example.com/a");
        row("http://example.com/a_(b)", "http://example.com/a_(b)");
        row("www.example.com", "http://www.example.com");
        row("HTTPS://example.com", "https://example.com");
        row("mailto:someone@example.com", "mailto:someone@example.com");
        row("http://example.com/bl\xc3\xa5", "http://example.com/bl%C3%A5");
        row("http://", "");
        row("file:///home/me/secret", "");
        row("javascript:alert(1)", "");
        row("tel:112", "");
        row("other.pdf", "");
        row("", "");
    }

    void addresses()
    {
        QFETCH(QString, text);
        QFETCH(QString, address);
        QCOMPARE(PageLinks::address(text), address);
    }

private:
    static DocumentInfo book()
    {
        DocumentInfo info;
        info.pages.fill(QSizeF(210, 297), 3);
        return info;
    }
};

QTEST_APPLESS_MAIN(TestPageLinks)
#include "tst_pagelinks.moc"
