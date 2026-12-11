// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "core/DocumentInfo.h"

#include <QtTest>

class TestDocumentInfo : public QObject
{
    Q_OBJECT

private slots:
    void kinds()
    {
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("Letter.DOCX")), DocumentInfo::Text);
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("budget.2026.ods")), DocumentInfo::Spreadsheet);
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("slides.pptx")), DocumentInfo::Presentation);
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("form.pdf")), DocumentInfo::Pdf);
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("docx")), DocumentInfo::Unknown);
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("picture.png")), DocumentInfo::Unknown);
    }

    void textState()
    {
        DocumentInfo info;
        info.pageCount = 12;
        QVERIFY(info.readState("{\"layoutPending\": true, \"currentPage\": -1}"));
        QVERIFY(info.layoutPending);
        QCOMPARE(info.pageCount, 12);
        QVERIFY(info.readState("{\"layoutPending\": false}"));
        QVERIFY(!info.layoutPending);
    }

    void sheetsWithoutHiddenOnes()
    {
        DocumentInfo info;
        info.pageCount = 1;
        QVERIFY(info.readState("{\"layoutPending\": false, \"sheet\": {\"sheets\": ["
                               "{\"name\": \"A\", \"hidden\": false}, {\"name\": \"B\", \"hidden\": true},"
                               "{\"name\": \"C\", \"hidden\": false}]}}"));
        QCOMPARE(info.pageCount, 2);
    }

    void pageSizes()
    {
        DocumentInfo info;
        info.readPages("[210.5, 297, 297, 210]");
        QCOMPARE(info.pageCount, 2);
        QCOMPARE(info.pages, (QVector<QSizeF>{{210.5, 297}, {297, 210}}));
        info.readPages("nonsense");
        QCOMPARE(info.pageCount, 0);
    }

    void changedPages()
    {
        DocumentInfo info;
        QVector<int> pages;
        QVERIFY(info.readState("{\"layoutPending\": true, \"dirtyPages\": {\"3\": true, \"12\": true}}", &pages));
        std::sort(pages.begin(), pages.end());
        QCOMPARE(pages, (QVector<int>{3, 12}));
    }

    void notAState()
    {
        DocumentInfo info;
        info.pageCount = 3;
        info.layoutPending = true;
        const DocumentInfo before = info;
        for (const char *json : {"", "[]", "{}", "{\"layoutPending\"", "undefined"})
            QVERIFY(!info.readState(json));
        QVERIFY(info == before);
    }
};

QTEST_APPLESS_MAIN(TestDocumentInfo)
#include "tst_documentinfo.moc"
