// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The ribbon's command list: that it is complete, and what its values become. tst_document runs
// every command in the engine.

#include "core/Commands.h"

#include <QtTest>

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QXmlStreamReader>

namespace
{
    const char App[] = SOURCE_DIR "/..";

    // The texts translated in a language, of the commands
    QSet<QString> translated(const QString &path)
    {
        QSet<QString> texts;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return texts;
        QXmlStreamReader xml(&file);
        QString context, source;
        while (!xml.atEnd()) {
            if (xml.readNext() != QXmlStreamReader::StartElement)
                continue;
            if (xml.name() == QLatin1String("name"))
                context = xml.readElementText();
            else if (xml.name() == QLatin1String("source"))
                source = xml.readElementText();
            else if (xml.name() == QLatin1String("translation") && context == QLatin1String("Commands")
                     && !xml.readElementText().isEmpty())
                texts.insert(source);
        }
        return texts;
    }

    QByteArray script(const QString &name, const QVariant &value = QVariant())
    {
        const Command *command = Command::find(name);
        TextEdit edit;
        return command && command->edit(value, &edit) ? edit.script({QSizeF(200, 300)}) : QByteArray();
    }
}

class TestCommands : public QObject
{
    Q_OBJECT

private slots:
    void list()
    {
        QSet<QString> names;
        QStringList groups;
        for (const Command &command : Command::all()) {
            const QString name = QLatin1String(command.name);
            QVERIFY2(!names.contains(name), command.name);
            names.insert(name);
            QCOMPARE(Command::find(name), &command);
            QVERIFY2(command.columns >= 1 && command.columns <= 8, command.name);
            // One column has room only for an icon
            QVERIFY2(command.columns > 1 || *command.icon, command.name);
            if (*command.icon)
                QVERIFY2(QFileInfo(QStringLiteral("%1/qml/icons/%2.png").arg(QLatin1String(App), QLatin1String(command.icon))).isFile(),
                         command.icon);
            // An action the engine knows
            if (command.property == TextEdit::TableAction)
                QVERIFY2(TextEdit::tableActions().contains(QLatin1String(command.option)), command.name);
            // Groups are in one piece
            const QString group = QLatin1String(command.tab) + QLatin1Char('/') + QLatin1String(command.group);
            if (groups.isEmpty() || groups.last() != group) {
                QVERIFY2(!groups.contains(group), command.name);
                groups.append(group);
            }
        }
        QVERIFY(!Command::find(QStringLiteral("nothing")));
    }

    void translations()
    {
        const QFileInfoList files = QDir(QStringLiteral("%1/translations").arg(QLatin1String(App)))
                .entryInfoList({QStringLiteral("*.ts")});
        QCOMPARE(files.size(), 8);
        for (const QFileInfo &file : files) {
            const QSet<QString> texts = translated(file.filePath());
            for (const Command &command : Command::all()) {
                QVERIFY2(texts.contains(QLatin1String(command.text)), qPrintable(file.fileName() + QLatin1String(command.text)));
                QVERIFY2(texts.contains(QLatin1String(command.group)), qPrintable(file.fileName() + QLatin1String(command.group)));
            }
        }
    }

    void values()
    {
        QVERIFY(script(QStringLiteral("bold"), true).contains("eoEngine.setBold(true);"));
        QVERIFY(script(QStringLiteral("bold"), false).contains("eoEngine.setBold(false);"));
        QVERIFY(script(QStringLiteral("subscript"), true).contains("eoEngine.setBaseline(1);"));
        QVERIFY(script(QStringLiteral("superscript"), true).contains("eoEngine.setBaseline(2);"));
        QVERIFY(script(QStringLiteral("superscript"), false).contains("eoEngine.setBaseline(0);"));
        QVERIFY(script(QStringLiteral("bullets"), true).contains("eoEngine.setList(0, 1);"));
        QVERIFY(script(QStringLiteral("bullets"), false).contains("RemoveNumPr"));
        QVERIFY(script(QStringLiteral("alignRight"), true).contains("eoEngine.setAlign(0);"));
        QVERIFY(script(QStringLiteral("alignRight"), false).contains("eoEngine.setAlign(1);"));
        QVERIFY(script(QStringLiteral("indentMore")).contains("eoEngine.indent(true);"));
        QVERIFY(script(QStringLiteral("indentLess")).contains("eoEngine.indent(false);"));
        // Points, as mm for the engine
        QVERIFY(script(QStringLiteral("spaceBefore"), 72).contains("(0, 25.40);"));
        QVERIFY(script(QStringLiteral("textColor"), QStringLiteral("c00000")).contains("(\"C00000\");"));
        QVERIFY(script(QStringLiteral("textColor"), QStringLiteral("theme:14")).contains("(\"theme:14\");"));
        QVERIFY(script(QStringLiteral("shading"), QStringLiteral("")).contains("(\"\");"));
        QVERIFY(script(QStringLiteral("textCase"), 2).contains("asc_ChangeTextCase(2);"));
        QVERIFY(script(QStringLiteral("insertTable"), QStringLiteral("3x2")).contains("eoEngine.insertTable(3, 2);"));
        QVERIFY(script(QStringLiteral("insertTable"), QStringLiteral("63x200")).contains("eoEngine.insertTable(63, 200);"));
        QVERIFY(script(QStringLiteral("rowAbove")).contains("eoEngine.tableAction(\"rowAbove\");"));
        QVERIFY(script(QStringLiteral("deleteTable")).contains("eoEngine.tableAction(\"deleteTable\");"));
        QVERIFY(script(QStringLiteral("tableStyle"), QStringLiteral("a\"b")).contains("eoEngine.setTableStyle(\"a\\\"b\");"));
        QVERIFY(script(QStringLiteral("wrap"), 1).contains("put_WrappingStyle(1);"));
        QVERIFY(script(QStringLiteral("wrap"), 6).contains("put_WrappingStyle(6);"));
        QVERIFY(script(QStringLiteral("originalSize")).contains("get_OriginalSizeImage()"));
        QVERIFY(script(QStringLiteral("deletePicture")).contains("eoEngine.keyDown(46"));
        QVERIFY(script(QStringLiteral("link"), QStringLiteral("https://example.org/a?b=\"c\"")).contains("var address = \"https://example.org/a?b=\\\"c\\\"\""));
        QVERIFY(script(QStringLiteral("link"), QStringLiteral("mailto:a@example.org")).contains("add_Hyperlink"));
        QVERIFY(script(QStringLiteral("removeLink")).contains("remove_Hyperlink"));
        QVERIFY(script(QStringLiteral("symbol"), QStringLiteral("\u00a9")).contains(QStringLiteral("\u00a9").toUtf8()));
        QVERIFY(script(QStringLiteral("symbol"), QStringLiteral("\U0001F600")).contains(QStringLiteral("\U0001F600").toUtf8()));
        // The page
        QVERIFY(script(QStringLiteral("pageSize"), QStringLiteral("A5")).contains("eoEngine.setPageSetup({ width: 148.000, height: 210.000 });"));
        QVERIFY(script(QStringLiteral("pageSize"), QStringLiteral("Letter")).contains("width: 215.900, height: 279.400"));
        QVERIFY(script(QStringLiteral("landscape"), true).contains("eoEngine.setPageSetup({ landscape: true });"));
        QVERIFY(script(QStringLiteral("landscape"), false).contains("eoEngine.setPageSetup({ landscape: false });"));
        QVERIFY(script(QStringLiteral("portrait"), true).contains("eoEngine.setPageSetup({ landscape: false });"));
        QVERIFY(script(QStringLiteral("margins"), QStringLiteral("narrow")).contains("left: 12.700, top: 12.700, right: 12.700, bottom: 12.700"));
        QVERIFY(script(QStringLiteral("columns"), 2).contains("eoEngine.setPageSetup({ columns: 2 });"));
        QVERIFY(script(QStringLiteral("watermark"), QStringLiteral("UTKAST")).contains("mark.put_Text(\"UTKAST\")"));
        QVERIFY(script(QStringLiteral("watermark"), QStringLiteral("")).contains("asc_WatermarkRemove()"));
        QVERIFY(script(QStringLiteral("pageBreak")).contains("eoEngine.insertBreak(\"page\");"));
        QVERIFY(script(QStringLiteral("sectionBreak")).contains("eoEngine.insertBreak(\"sectionNextPage\");"));
        QVERIFY(script(QStringLiteral("header")).contains("eoEngine.editHeaderFooter(0, false);"));
        QVERIFY(script(QStringLiteral("footer")).contains("eoEngine.editHeaderFooter(0, true);"));
        QVERIFY(script(QStringLiteral("closeHeader")).contains("eoEngine.endHeaderFooter();"));
        QVERIFY(script(QStringLiteral("differentFirst"), true).contains("setHeaderFooterOption(\"differentFirst\", true);"));
        QVERIFY(script(QStringLiteral("differentOddEven"), false).contains("setHeaderFooterOption(\"differentOddEven\", false);"));
        QVERIFY(script(QStringLiteral("pageNumber"), QStringLiteral("footer-center")).contains("eoEngine.insertPageNumber(2, 2);"));
        QVERIFY(script(QStringLiteral("pageNumber"), QStringLiteral("header-right")).contains("eoEngine.insertPageNumber(1, 0);"));
        QVERIFY(script(QStringLiteral("pageNumberHere")).contains("eoEngine.insertPageNumber(-1, 0);"));
        QCOMPARE(TextEdit::pageSizeName(297, 210), QStringLiteral("A4"));
        QCOMPARE(TextEdit::pageSizeName(216, 279.4), QStringLiteral("Letter"));
        QVERIFY(TextEdit::pageSizeName(200, 300).isEmpty());
        QCOMPARE(TextEdit::marginSetName(QMarginsF(19.05, 25.4, 19.05, 25.4)), QStringLiteral("moderate"));
        QVERIFY(TextEdit::marginSetName(QMarginsF(20, 25.4, 19.05, 25.4)).isEmpty());
        // A page of their own; the app inserts what they give
        QVERIFY(script(QStringLiteral("insertPicture"), QStringLiteral("/home/a.jpg")).isEmpty());
        QVERIFY(script(QStringLiteral("insertPhoto")).isEmpty());
        QVERIFY(script(QStringLiteral("footnote")).contains("eoEngine.addFootnote();"));
        QVERIFY(script(QStringLiteral("endnote")).contains("eoEngine.addEndnote();"));
        QVERIFY(script(QStringLiteral("backToText")).contains("eoEngine.endNoteEditing();"));
        QVERIFY(script(QStringLiteral("footnoteFormat"), QStringLiteral("lowerRoman")).contains("eoEngine.getNoteSettings(false)); notes.format = \"lowerRoman\";"));
        QVERIFY(script(QStringLiteral("endnoteFormat"), QStringLiteral("upperLetter")).contains("eoEngine.setNoteSettings(true, notes);"));
        QVERIFY(script(QStringLiteral("insertContents")).contains("eoEngine.addTableOfContents();"));
        QVERIFY(script(QStringLiteral("updateContents")).contains("eoEngine.updateTableOfContents();"));
        QVERIFY(script(QStringLiteral("openLink")).isEmpty());
        QVERIFY(script(QStringLiteral("find")).isEmpty());
        QVERIFY(script(QStringLiteral("headings")).isEmpty());
        QVERIFY(script(QStringLiteral("wordCount")).isEmpty());
        // The ribbon gives the screen's size: nothing without it
        QVERIFY(!script(QStringLiteral("mobileView"), true).contains("setMobileView"));
    }

    // Finding and the mobile view, as DocumentController asks for them
    void findAndView()
    {
        const QVector<QSizeF> pages = {QSizeF(210, 297), QSizeF(210, 297)};
        TextEdit edit;
        edit.action = TextEdit::Format;
        edit.property = TextEdit::Find;
        edit.text = QStringLiteral("a\"b");
        edit.value = TextEdit::WholeWords;
        edit.on = true;
        QVERIFY(edit.script(pages).contains("eoEngine.find(\"a\\\"b\", false, true, true);"));
        QVERIFY(!edit.changes());
        edit.text.clear();
        QVERIFY(!edit.script(pages).contains("eoEngine.find"));
        edit.property = TextEdit::Replace;
        edit.text = QStringLiteral("fjord");
        edit.replacement = QStringLiteral("vik");
        edit.value = TextEdit::MatchCase;
        edit.on = false;
        QVERIFY(edit.script(pages).contains("eoEngine.replace(\"fjord\", \"vik\", true, false, false);"));
        QVERIFY(edit.changes());
        edit.property = TextEdit::EndFind;
        QVERIFY(edit.script(pages).contains("eoEngine.endFind();"));
        QVERIFY(!edit.changes());
        edit.property = TextEdit::MobileView;
        edit.on = true;
        edit.from = QPointF(60, 120);
        edit.value = 1;
        edit.to = QPointF(0, 1.5);
        QVERIFY(edit.script(pages).contains("eoEngine.setMobileView(true, 60.000, 120.000, 1.000, 1, 0.000, 148.500);"));
        QVERIFY(!edit.changes());
        QVERIFY(edit.replaceable());
        edit.to = QPointF(0, -1);
        QVERIFY(edit.script(pages).contains("eoEngine.setMobileView(true, 60.000, 120.000, 1.000);"));
        edit.from = QPointF(5, 120);
        QVERIFY(!edit.script(pages).contains("setMobileView"));
        edit.on = false;
        QVERIFY(edit.script(pages).contains("eoEngine.setMobileView(false, 0, 0, 1);"));
    }

    // A PDF's marks, ink and text boxes
    void annotate()
    {
        QVERIFY(script(QStringLiteral("markHighlight"), QStringLiteral("FFEB3B")).contains("eoEngine.markup(\"highlight\", \"FFEB3B\");"));
        QVERIFY(script(QStringLiteral("markUnderline"), QStringLiteral("0000ff")).contains("eoEngine.markup(\"underline\", \"0000ff\");"));
        QVERIFY(script(QStringLiteral("markStrikeout"), QStringLiteral("FF0000")).contains("eoEngine.markup(\"strikeout\", \"FF0000\");"));
        for (const QVariant &wrong : {QVariant(QString()), QVariant(QStringLiteral("theme:1")), QVariant(QStringLiteral("FF0000\"); x(")),
                                      QVariant(3)})
            QVERIFY2(script(QStringLiteral("markHighlight"), wrong).isEmpty(), qPrintable(wrong.toString()));
        QVERIFY(script(QStringLiteral("penColor"), QString()).isEmpty());
        QVERIFY(script(QStringLiteral("penWidth"), 0).isEmpty());
        QVERIFY(script(QStringLiteral("penWidth"), 25).isEmpty());
        QVERIFY(script(QStringLiteral("eraser"), true).contains("eoEngine.stopInk(); eoEngine.startInkEraser();"));
        QVERIFY(script(QStringLiteral("eraser"), false).contains("eoEngine.stopInk();"));
        QVERIFY(script(QStringLiteral("deleteAnnotation")).contains("eoEngine.deleteSelection();"));

        const QVector<QSizeF> pages = {QSizeF(200, 300), QSizeF(200, 300)};
        TextEdit edit;
        edit.action = TextEdit::Format;
        edit.property = TextEdit::Pen;
        edit.on = true;
        edit.text = QStringLiteral("1E88E5");
        edit.value = 2;
        QVERIFY(edit.script(pages).contains("eoEngine.stopInk(); eoEngine.startInk(\"1E88E5\", 2.000, 1);"));
        QVERIFY(!edit.changes());
        edit.text = QStringLiteral("blue");
        QVERIFY(!edit.script(pages).contains("startInk"));
        edit.on = false;
        QVERIFY(edit.script(pages).contains("eoEngine.stopInk();"));
        edit.property = TextEdit::TextBox;
        edit.from = QPointF(0.5, 1.5);
        QVERIFY(edit.script(pages).contains("eoEngine.addFreeText(1, 100.000, 150.000);"));
        QVERIFY(edit.changes());
        edit.action = TextEdit::Ink;
        edit.points = {QPointF(0.1, 0.1), QPointF(0.2, 0.1), QPointF(0.3, 0.2)};
        const QByteArray ink = edit.script(pages);
        QVERIFY(ink.contains("eoEngine.mouse(0, 0, 20.000, 30.000, 1, false, false);eoEngine.mouse(1, 0, 40.000, 30.000, 1, false, false);"
                             "eoEngine.mouse(1, 0, 60.000, 60.000, 1, false, false);eoEngine.mouse(2, 0, 60.000, 60.000, 1, false, false);"));
        QVERIFY(edit.changes());
        edit.points.clear();
        QVERIFY(!edit.script(pages).contains("eoEngine.mouse"));
        // Stopping editing stops the pen
        edit.action = TextEdit::Edit;
        edit.on = false;
        QVERIFY(edit.script(pages).contains("eoEngine.stopInk();"));

        // Forms: an option of a combo box; a signature, centred where it was asked for and not
        // larger than the page
        edit.action = TextEdit::Format;
        edit.property = TextEdit::FieldOption;
        edit.value = 2;
        QVERIFY(edit.script(pages).contains("eoEngine.selectFieldOption(2);"));
        QVERIFY(edit.changes());
        edit.value = -1;
        QVERIFY(!edit.script(pages).contains("selectFieldOption"));
        edit.action = TextEdit::InsertImage;
        edit.text = QStringLiteral("picture-1.png");
        edit.imageSize = QSize(200, 50);
        edit.value = 40;
        edit.from = QPointF(0.5, 1.5);
        QVERIFY(edit.script(pages).contains("eoEngine.placeImage(\"picture-1.png\", 200, 50, 1, 80.000, 145.000, 40.000, 10.000);"));
        edit.value = 500;
        edit.from = QPointF(0.99, 1.0);
        QVERIFY(edit.script(pages).contains("eoEngine.placeImage(\"picture-1.png\", 200, 50, 1, 0.000, 0.000, 200.000, 50.000);"));
        edit.value = 0; // in a text document
        QVERIFY(edit.script(pages).contains("eoEngine.insertImage(\"picture-1.png\", 200, 50);"));
        // They need the view
        for (const char *name : {"signature", "nextField"})
            QCOMPARE(Command::find(QLatin1String(name))->type, Command::Page);
        QCOMPARE(Command::find(QStringLiteral("nextField"))->needs, Command::EmptyRequiredField);
    }

    // Of the wrong kind, or nothing the engine takes: nothing is asked
    void wrongValues()
    {
        QVERIFY(script(QStringLiteral("bold"), QStringLiteral("true")).isEmpty());
        QVERIFY(script(QStringLiteral("size"), QStringLiteral("12")).isEmpty());
        QVERIFY(script(QStringLiteral("font"), 3).isEmpty());
        QVERIFY(script(QStringLiteral("textColor"), 3).isEmpty());
        const QList<QPair<QString, QVariant>> refused = {
            {QStringLiteral("textColor"), QStringLiteral("theme:1\"); x(")},
            {QStringLiteral("highlight"), QStringLiteral("theme:1")}, // sdkjs has only plain ones there
            {QStringLiteral("shading"), QStringLiteral("red")},
            {QStringLiteral("textCase"), 5},
            {QStringLiteral("list"), QStringLiteral("x")},
            {QStringLiteral("insertTable"), QStringLiteral("0x2")},
            {QStringLiteral("insertTable"), QStringLiteral("64x2")},
            {QStringLiteral("insertTable"), QStringLiteral("3x0")},
            {QStringLiteral("insertTable"), QStringLiteral("3x")},
            {QStringLiteral("insertTable"), QStringLiteral("3x2); x(")},
            {QStringLiteral("insertTable"), 3},
            {QStringLiteral("tableStyle"), QStringLiteral("")},
            {QStringLiteral("tableStyle"), 3},
            {QStringLiteral("wrap"), 3}, // through, which needs a shape's outline
            {QStringLiteral("wrap"), 7},
            {QStringLiteral("wrap"), 1.5},
            {QStringLiteral("wrap"), QStringLiteral("1")}
        };
        for (const auto &one : refused)
            QVERIFY2(!script(one.first, one.second).contains("eoEngine.set") && !script(one.first, one.second).contains("TextCase")
                     && !script(one.first, one.second).contains("insertTable("),
                     qPrintable(one.first));
        // Only web and mail addresses, one character, nothing that ends the script
        for (const QString &address : {QStringLiteral("javascript:alert(1)"), QStringLiteral("file:///etc/passwd"),
                                       QStringLiteral("https://a b"), QStringLiteral("example.org")})
            QVERIFY2(script(QStringLiteral("link"), address).isEmpty(), qPrintable(address));
        QVERIFY(script(QStringLiteral("link"), 3).isEmpty());
        QVERIFY(script(QStringLiteral("symbol"), QStringLiteral("abc")).isEmpty());
        QVERIFY(script(QStringLiteral("symbol"), QStringLiteral("")).isEmpty());
        QVERIFY(script(QStringLiteral("symbol"), QStringLiteral("\n")).isEmpty());
        QVERIFY(script(QStringLiteral("symbol"), 3).isEmpty());
        QVERIFY(script(QStringLiteral("footnoteFormat"), QStringLiteral("roman\"); x(")).isEmpty());
        QVERIFY(script(QStringLiteral("endnoteFormat"), 2).isEmpty());
        // Only the sizes, margins, places and breaks it knows
        for (const auto &wrong : QList<QPair<QString, QVariant>>{
                 {QStringLiteral("pageSize"), QStringLiteral("A9")}, {QStringLiteral("pageSize"), 4},
                 {QStringLiteral("margins"), QStringLiteral("huge")}, {QStringLiteral("columns"), 4},
                 {QStringLiteral("columns"), 0}, {QStringLiteral("columns"), 1.5}, {QStringLiteral("landscape"), 1},
                 {QStringLiteral("pageNumber"), QStringLiteral("middle")}, {QStringLiteral("pageNumber"), QStringLiteral("footer-center\"); x(")},
                 {QStringLiteral("watermark"), QString(41, QLatin1Char('x'))}, {QStringLiteral("watermark"), QStringLiteral("a\nb")},
                 {QStringLiteral("watermark"), 3}})
            QVERIFY2(!script(wrong.first, wrong.second).contains("setPageSetup") && !script(wrong.first, wrong.second).contains("insertPageNumber")
                     && !script(wrong.first, wrong.second).contains("mark."),
                     qPrintable(wrong.first + QLatin1Char(' ') + wrong.second.toString()));
        for (const int wrong : {3, 7, -1})
            QVERIFY(!script(QStringLiteral("wrap"), wrong).contains("WrappingStyle"));
    }
};

QTEST_GUILESS_MAIN(TestCommands)
#include "tst_commands.moc"
