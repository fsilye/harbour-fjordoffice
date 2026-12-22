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
            {QStringLiteral("tableStyle"), 3}
        };
        for (const auto &one : refused)
            QVERIFY2(!script(one.first, one.second).contains("eoEngine.set") && !script(one.first, one.second).contains("TextCase")
                     && !script(one.first, one.second).contains("insertTable("),
                     qPrintable(one.first));
    }
};

QTEST_GUILESS_MAIN(TestCommands)
#include "tst_commands.moc"
