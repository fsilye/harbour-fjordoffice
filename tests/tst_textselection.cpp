// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// TextSelection: reading what the engine says, and TextEdit: what it is asked.

#include "core/TextSelection.h"

#include <QtTest>

namespace
{
    DocumentInfo twoPages()
    {
        DocumentInfo info;
        info.pages = {QSizeF(200, 300), QSizeF(200, 300)};
        info.pageCount = 2;
        return info;
    }

    // An area as the engine has it: four corners in mm
    QByteArray area(int page, double x, double y, double width, double height)
    {
        return QStringLiteral("{\"page\":%1,\"points\":[%2,%3,%4,%3,%4,%5,%2,%5]}")
                .arg(page).arg(x).arg(y).arg(x + width).arg(y + height).toUtf8();
    }

    QByteArray state(const QList<QByteArray> &areas, const QByteArray &cursor = "null", bool modified = false)
    {
        QByteArray list;
        for (const QByteArray &one : areas)
            list += (list.isEmpty() ? "" : ",") + one;
        return "{\"cursor\":" + cursor + ",\"selection\":[" + list + "],\"modified\":" + (modified ? "true" : "false") + "}";
    }
}

class TestTextSelection : public QObject
{
    Q_OBJECT

private slots:
    void areas()
    {
        TextSelection selection;
        selection.read(state({area(0, 20, 30, 40, 6), area(0, 60, 30, 20, 6), // one line, two parts
                              area(0, 20, 36, 100, 6),
                              area(0, -50, -100, 300, 150), // a picture beyond the page
                              area(5, 20, 30, 40, 6), area(1, 20, 30, 0, 6)}), // no page, no width
                       QByteArray(), twoPages(), false);
        QCOMPARE(selection.areas.size(), 3);
        QCOMPARE(selection.areas.at(0).page, 0);
        QCOMPARE(selection.areas.at(0).rect, QRectF(0.1, 0.1, 0.3, 0.02));
        QCOMPARE(selection.areas.at(1).rect, QRectF(0.1, 0.12, 0.5, 0.02));
        QCOMPARE(selection.areas.at(2).rect, QRectF(0, 0, 1, 0.5 / 3 * 1)); // to y 50 of 300
        QVERIFY(!selection.start.isValid()); // without its bounds
        QVERIFY(!selection.modified);
    }

    void lines()
    {
        const QByteArray bounds = "{\"start\":{\"page\":0,\"x1\":20,\"y1\":30,\"x2\":20,\"y2\":36},"
                                  "\"end\":{\"page\":1,\"x1\":100,\"y1\":60,\"x2\":100,\"y2\":66}}";
        const QByteArray cursor = "{\"page\":1,\"x1\":50,\"y1\":150,\"x2\":50,\"y2\":156}";
        TextSelection selection;
        selection.read(state({area(0, 20, 30, 40, 6)}, cursor, true), bounds, twoPages(), true);
        QVERIFY(selection.modified);
        QCOMPARE(selection.start.page, 0);
        QCOMPARE(selection.start.top, QPointF(0.1, 0.1));
        QCOMPARE(selection.start.bottom, QPointF(0.1, 0.12));
        QCOMPARE(selection.end.page, 1);
        QCOMPARE(selection.end.bottom, QPointF(0.5, 0.22));
        QVERIFY(!selection.cursor.isValid()); // with a selection

        selection.read(state({}, cursor), bounds, twoPages(), true);
        QVERIFY(selection.isEmpty());
        QVERIFY(!selection.start.isValid());
        QCOMPARE(selection.cursor.page, 1);
        QCOMPARE(selection.cursor.top, QPointF(0.25, 0.5));
        selection.read(state({}, cursor), bounds, twoPages(), false); // viewing
        QVERIFY(!selection.cursor.isValid());
        selection.read(state({}, "{\"page\":2,\"x1\":1,\"y1\":1,\"x2\":1,\"y2\":2}"), bounds, twoPages(), true);
        QVERIFY(!selection.cursor.isValid());
        selection.read("not json", "", twoPages(), true);
        QVERIFY(selection == TextSelection());
    }

    void scripts()
    {
        TextEdit edit;
        edit.action = TextEdit::Select;
        edit.from = QPointF(-0.5, 1.25); // beside the second page
        edit.to = QPointF(0.5, 7.5); // beyond the last
        const QByteArray select = edit.script(twoPages().pages);
        QVERIFY2(select.contains("eoEngine.select(1, 0.000, 75.000, 1, 100.000, 300.000);"), select.constData());
        QVERIFY(select.contains("try {"));
        QVERIFY(edit.replaceable());

        edit.action = TextEdit::Paste;
        edit.text = QStringLiteral("\"quoted\" \\ new\nline \u2028 </script> blå");
        edit.internal = QStringLiteral("docData;DOCY");
        const QString paste = QString::fromUtf8(edit.script(twoPages().pages));
        QVERIFY2(paste.contains(QStringLiteral("eoEngine.paste(\"\\\"quoted\\\" \\\\ new\\nline \\u2028 </script> blå\", \"docData;DOCY\");")),
                 qPrintable(paste));
        QVERIFY(!edit.replaceable());

        edit.action = TextEdit::Edit;
        edit.on = true;
        QVERIFY(edit.script(twoPages().pages).contains("c_oAscRestrictionType.None"));
        edit.on = false;
        QVERIFY(edit.script(twoPages().pages).contains("c_oAscRestrictionType.View"));
        QVERIFY(edit.script(QVector<QSizeF>()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestTextSelection)
#include "tst_textselection.moc"
