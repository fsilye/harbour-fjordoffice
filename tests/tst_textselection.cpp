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
        // A PDF's form fields are filled
        QVERIFY(edit.script(twoPages().pages).contains("asc_setRestriction(pdf ? types.OnlyForms : types.None)"));
        edit.on = false;
        QVERIFY(edit.script(twoPages().pages).contains("asc_setRestriction(types.View)"));
        QVERIFY(edit.script(QVector<QSizeF>()).isEmpty());

        // Typing: what was composed goes, the replaced text, then the new
        TextEdit type;
        type.action = TextEdit::Type;
        type.compose = QStringLiteral("blå");
        QVERIFY(type.composesOnly());
        QVERIFY(!type.script(twoPages().pages).contains("keyDown") && !type.script(twoPages().pages).contains("commitText"));
        QVERIFY(type.script(twoPages().pages).contains("eoEngine.setComposingText(\"blå\");"));
        type.text = QStringLiteral("a\nb");
        type.replaceStart = -3;
        type.replaceLength = 2;
        type.dropComposed = true;
        QVERIFY(!type.composesOnly());
        const QString typed = QString::fromUtf8(type.script(twoPages().pages));
        const QStringList steps = {
            QStringLiteral("eoEngine.setComposingText(\"\"); eoEngine.finishComposingText();"),
            QStringLiteral("for (var i = 0; i < 1; ++i) eoEngine.keyDown(37, false, false);"),
            QStringLiteral("for (var i = 0; i < 2; ++i) eoEngine.keyDown(8, false, false);"),
            QStringLiteral("eoEngine.commitText(\"a\");"),
            QStringLiteral("for (var i = 0; i < 1; ++i) eoEngine.keyDown(13, false, false);"),
            QStringLiteral("eoEngine.commitText(\"b\");"),
            QStringLiteral("eoEngine.setComposingText(\"blå\");")
        };
        int at = 0;
        for (const QString &step : steps) {
            const int found = typed.indexOf(step, at);
            QVERIFY2(found >= at, qPrintable(step + QStringLiteral(" in ") + typed));
            at = found + step.size();
        }
        // Replaced after the cursor: right first
        type.replaceStart = 1;
        type.replaceLength = 1;
        QVERIFY(type.script(twoPages().pages).contains("i < 2; ++i) eoEngine.keyDown(39,"));
        TextEdit key;
        key.action = TextEdit::Key;
        key.key = TextEdit::Left;
        key.shift = true;
        QVERIFY(key.script(twoPages().pages).contains("eoEngine.keyDown(37, true, false);"));
        QVERIFY(!key.composesOnly() && !key.replaceable());
    }

    // The text the keyboard composes isn't there yet for it
    // A spreadsheet's: the cells within Excel's, text quoted, nothing for what isn't the cells'
    void sheetScripts()
    {
        TextEdit edit;
        edit.action = TextEdit::SelectCells;
        edit.from = QPointF(2, 5);
        edit.to = QPointF(-3, 2000000);
        QVERIFY(edit.sheetScript().contains("eoEngine.selectCells(2, 5, 0, 1048575);"));
        QVERIFY(!edit.changes());
        QVERIFY(edit.replaceable());
        edit.action = TextEdit::CellText;
        edit.text = QStringLiteral("=\"a\"&\"b\"\n");
        const QString text = QString::fromUtf8(edit.sheetScript());
        QVERIFY2(text.contains(QLatin1String("eoEngine.setCellText(\"=\\\"a\\\"&\\\"b\\\"\\n\");")), qPrintable(text));
        QVERIFY(edit.changes());
        QVERIFY(edit.script(twoPages().pages).isEmpty());
        edit.action = TextEdit::ClearCells;
        QVERIFY(edit.sheetScript().contains("eoEngine.clearCells();"));
        QVERIFY(edit.changes());
        edit.action = TextEdit::Modified;
        QVERIFY(edit.sheetScript().contains("AscCommon.History.ForceSave = true;"));
        edit.action = TextEdit::Undo;
        QVERIFY(edit.sheetScript().contains("eoEngine.undo();"));
        edit.action = TextEdit::Copy;
        QCOMPARE(edit.sheetScript(), QByteArray("eoEngine.copy()"));
        for (TextEdit::Action other : {TextEdit::Edit, TextEdit::PutCursor, TextEdit::Type, TextEdit::Format, TextEdit::Save}) {
            edit.action = other;
            QVERIFY(edit.sheetScript().isEmpty());
        }
    }

    void around()
    {
        TextSelection selection;
        selection.read("{\"cursor\": {\"page\": 0, \"x1\": 10, \"y1\": 10, \"x2\": 10, \"y2\": 15}}",
                       "{\"before\": \"Hei på\", \"after\": \" deg\"}", twoPages(), true);
        QCOMPARE(selection.before, QStringLiteral("Hei på"));
        QCOMPARE(selection.after, QStringLiteral(" deg"));
        selection.leaveOut(QStringLiteral("på"));
        QCOMPARE(selection.before, QStringLiteral("Hei "));
        selection.leaveOut(QStringLiteral("x"));
        QCOMPARE(selection.before, QStringLiteral("Hei "));
        // Only with the cursor
        selection.read("{\"cursor\": {\"page\": 0, \"x1\": 10, \"y1\": 10, \"x2\": 10, \"y2\": 15}}",
                       "{\"before\": \"Hei\"}", twoPages(), false);
        QVERIFY(selection.before.isEmpty());
    }

    void format()
    {
        const QByteArray state = "{\"interface\": {\"Bold\": true, \"Italic\": false, \"Underline\": true},"
                                 " \"format\": {\"FontName\": \"Liberation Serif\", \"FontSize\": 10.5, \"Strikeout\": true,"
                                 " \"VertAlign\": 2, \"Color\": \"C00000\", \"Highlight\": \"\"}}";
        TextSelection selection;
        selection.read(state, "{}", twoPages(), true);
        const TextFormat &format = selection.format;
        QVERIFY(format.known);
        QVERIFY(format.bold && !format.italic && format.underline && format.strikeout);
        QCOMPARE(format.baseline, int(TextFormat::Superscript));
        QCOMPARE(format.font, QStringLiteral("Liberation Serif"));
        QCOMPARE(format.size, 10.5);
        QCOMPARE(format.color, QStringLiteral("C00000"));
        QCOMPARE(format.highlight, QString());
        // Only while editing, and only when the engine says
        selection.read(state, "{}", twoPages(), false);
        QVERIFY(!selection.format.known);
        selection.read("{\"interface\": {\"Bold\": true}}", "{}", twoPages(), true);
        QVERIFY(!selection.format.known && !selection.format.bold);

        TextEdit edit;
        edit.action = TextEdit::Format;
        QVERIFY(edit.changes());
        const auto script = [&edit](int property, bool on, double value, const QString &text) {
            edit.property = property;
            edit.on = on;
            edit.value = value;
            edit.text = text;
            return QString::fromUtf8(edit.script(twoPages().pages));
        };
        QVERIFY(script(TextEdit::Bold, true, 0, QString()).contains(QLatin1String("eoEngine.finishComposingText(); eoEngine.setBold(true);")));
        QVERIFY(script(TextEdit::Size, false, 10.4, QString()).contains(QLatin1String("eoEngine.setFontSize(10.5);")));
        QVERIFY(script(TextEdit::Baseline, false, 7, QString()).contains(QLatin1String("eoEngine.setBaseline(2);")));
        QVERIFY(script(TextEdit::Font, false, 0, QStringLiteral(" Ein \"skrift\" ")).contains(QLatin1String("eoEngine.setFontName(\"Ein \\\"skrift\\\"\");")));
        QVERIFY(script(TextEdit::Color, false, 0, QStringLiteral("c00000")).contains(QLatin1String("eoEngine.setTextColor(\"C00000\");")));
        QVERIFY(script(TextEdit::Highlight, false, 0, QString()).contains(QLatin1String("eoEngine.setHighlight(\"\");")));
        QVERIFY(script(TextEdit::ClearFormat, false, 0, QString()).contains(QLatin1String("eoEngine.clearFormatting();")));
        // Nothing for nonsense
        for (const QString &bad : {QStringLiteral("red"), QStringLiteral("C00000\"); x(\""), QStringLiteral("C0000")})
            QVERIFY(!script(TextEdit::Color, false, 0, bad).contains(QLatin1String("setTextColor")));
        QVERIFY(!script(TextEdit::Size, false, 0, QString()).contains(QLatin1String("setFontSize")));
        QVERIFY(!script(TextEdit::Size, false, 301, QString()).contains(QLatin1String("setFontSize")));
        QVERIFY(!script(TextEdit::Font, false, 0, QStringLiteral("  ")).contains(QLatin1String("setFontName")));

        // Paragraphs
        QVERIFY(script(TextEdit::Style, false, 0, QStringLiteral("Heading 1")).contains(QLatin1String("eoEngine.setStyle(\"Heading 1\");")));
        QVERIFY(script(TextEdit::Align, false, TextFormat::AlignJustify, QString()).contains(QLatin1String("eoEngine.setAlign(3);")));
        QVERIFY(!script(TextEdit::Align, false, 4, QString()).contains(QLatin1String("setAlign")));
        QVERIFY(script(TextEdit::List, false, 0, QStringLiteral("i.")).contains(QLatin1String("eoEngine.setList(1, 7);")));
        QVERIFY(script(TextEdit::List, false, 0, QStringLiteral("1.1.")).contains(QLatin1String("eoEngine.setListPreset(\"multilevel\", 1);")));
        QVERIFY(script(TextEdit::List, false, 0, QStringLiteral("none")).contains(QLatin1String("RemoveNumPr")));
        QVERIFY(!script(TextEdit::List, false, 0, QStringLiteral("x")).contains(QLatin1String("List")));
        QCOMPARE(TextEdit::listKinds().size(), 14);
        QVERIFY(script(TextEdit::Indent, true, 0, QString()).contains(QLatin1String("eoEngine.indent(true);")));
        QVERIFY(script(TextEdit::LineSpacing, false, 1.15, QString()).contains(QLatin1String("eoEngine.setLineSpacing(1, 1.15);")));
        QVERIFY(script(TextEdit::SpaceAfter, false, 4.2333, QString()).contains(QLatin1String("put_LineSpacingBeforeAfter(1, 4.23);")));
        QVERIFY(script(TextEdit::FirstLine, false, -6.35, QString()).contains(QLatin1String("eoEngine.setFirstLineIndent(-6.35);")));
        QVERIFY(script(TextEdit::Rtl, true, 0, QString()).contains(QLatin1String("eoEngine.setRtl(true);")));
        QVERIFY(!script(TextEdit::LineSpacing, false, 0, QString()).contains(QLatin1String("setLineSpacing")));
        QVERIFY(!script(TextEdit::SpaceBefore, false, -1, QString()).contains(QLatin1String("put_LineSpacing")));

        selection.read("{\"interface\": {\"PrAlign\": 2}, \"format\": {\"FontSize\": 11, \"Style\": \"Title\", \"List\": 1,"
                       " \"LineRule\": 1, \"Line\": 1.5, \"SpacingBefore\": 4.2, \"SpacingAfter\": 2.1, \"FirstLine\": -6.35, \"Rtl\": true}}",
                       "{}", twoPages(), true);
        QCOMPARE(selection.format.style, QStringLiteral("Title"));
        QCOMPARE(selection.format.align, int(TextFormat::AlignCenter));
        QCOMPARE(selection.format.list, int(TextFormat::Numbers));
        QCOMPARE(selection.format.line, 1.5);
        QCOMPARE(selection.format.spaceBefore, 4.2);
        QCOMPARE(selection.format.firstLine, -6.35);
        QVERIFY(selection.format.rtl);
        // Paragraphs with more than one alignment
        selection.read("{\"interface\": {}, \"format\": {\"FontSize\": 11}}", "{}", twoPages(), true);
        QCOMPARE(selection.format.align, int(TextFormat::AlignUnknown));
        QCOMPARE(selection.format.list, int(TextFormat::NoList));
    }
};

QTEST_GUILESS_MAIN(TestTextSelection)
#include "tst_textselection.moc"
