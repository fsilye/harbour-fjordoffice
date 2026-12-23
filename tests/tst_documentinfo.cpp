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
        QCOMPARE(DocumentInfo::kindOf(QStringLiteral("Scan.DjVu")), DocumentInfo::Pdf);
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
        QVERIFY(info.isSpreadsheet());
        QCOMPARE(info.sheets.at(1).name, QStringLiteral("C"));
        QCOMPARE(info.sheets.at(1).index, 2);
        QCOMPARE(info.sheet, -1); // it doesn't say
    }

    void sheetShown()
    {
        const QByteArray state("{\"layoutPending\": false, \"sheet\": {\"active\": 2, \"frozenCol\": 1, \"frozenRow\": 3,"
                               "\"sheets\": [{\"name\": \"A\", \"hidden\": true}, {\"name\": \"B\"}, {\"name\": \"C\"}]%1}}");
        DocumentInfo info;
        QVERIFY(info.readState(QByteArray(state).replace("%1", ", \"geometry\": {\"cols\": [0, 10.5, 10.5, 30], \"rows\": [0, 5]}")));
        QCOMPARE(info.sheet, 1);
        QCOMPARE(info.columns, (QVector<double>{0, 10.5, 10.5, 30})); // a hidden column
        QCOMPARE(info.rows, (QVector<double>{0, 5}));
        QCOMPARE(info.frozenColumns, 1);
        QCOMPARE(info.frozenRows, 3);
        // As before, or nothing that can be used
        for (const char *geometry : {"", ", \"geometry\": {\"cols\": [0, 9, 5], \"rows\": [0]}", ", \"geometry\": {\"cols\": [0, 0], \"rows\": \"x\"}"}) {
            QVERIFY(info.readState(QByteArray(state).replace("%1", geometry)));
            QVERIFY(info.columns.isEmpty() && info.rows.isEmpty());
        }
    }

    void textOptions()
    {
        DocumentInfo info;
        info.readTextOptions("{\"encoding\": 44, \"delimiter\": 2}");
        QCOMPARE(info.text.encoding, 44);
        QCOMPARE(info.text.delimiter, 2);
        for (const char *json : {"null", "", "{\"encoding\": 4000}", "{}"}) {
            info.readTextOptions(json);
            QVERIFY(info.text == TextOptions());
        }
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

    // The engine calls the sheet it shows page 0; the views know it by its place among the shown ones
    void changedSheet()
    {
        DocumentInfo info;
        QVector<int> pages;
        QVERIFY(info.readState("{\"layoutPending\": false, \"dirtyPages\": {\"0\": true}, \"sheet\": {\"active\": 2,"
                               " \"sheets\": [{\"name\": \"A\"}, {\"name\": \"B\", \"hidden\": true}, {\"name\": \"C\"}]}}", &pages));
        QCOMPARE(info.sheet, 1);
        QCOMPARE(pages, QVector<int>{1});
        pages.clear();
        QVERIFY(info.readState("{\"layoutPending\": false, \"dirtyPages\": {}, \"sheet\": {\"active\": 0,"
                               " \"sheets\": [{\"name\": \"A\"}]}}", &pages));
        QVERIFY(pages.isEmpty());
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
