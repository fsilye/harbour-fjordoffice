// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "Commands.h"

#include <QCoreApplication> // QT_TRANSLATE_NOOP

#define TEXT(text) QT_TRANSLATE_NOOP("Commands", text)

namespace
{
    const double MmPerPoint = 25.4 / 72;
    using Edit = TextEdit;
    using Format = TextFormat;
}

const QVector<Command> &Command::all()
{
    static const char Home[] = "home";
    static const QVector<Command> commands = {
        {"font", Home, TEXT("Font"), Choice, TEXT("Font"), "", 6, Edit::Font, "font"},
        {"size", Home, TEXT("Font"), Choice, TEXT("Size"), "", 2, Edit::Size, "size"},
        {"bold", Home, TEXT("Font"), Toggle, TEXT("Bold"), "bold", 1, Edit::Bold, "bold"},
        {"italic", Home, TEXT("Font"), Toggle, TEXT("Italic"), "italic", 1, Edit::Italic, "italic"},
        {"underline", Home, TEXT("Font"), Toggle, TEXT("Underline"), "underline", 1, Edit::Underline, "underline"},
        {"strikeout", Home, TEXT("Font"), Toggle, TEXT("Strikethrough"), "strikeout", 1, Edit::Strikeout, "strikeout"},
        {"subscript", Home, TEXT("Font"), Toggle, TEXT("Subscript"), "subscript", 1, Edit::Baseline, "baseline",
         Format::Subscript, Format::Subscript, Format::Normal},
        {"superscript", Home, TEXT("Font"), Toggle, TEXT("Superscript"), "superscript", 1, Edit::Baseline, "baseline",
         Format::Superscript, Format::Superscript, Format::Normal},
        {"textColor", Home, TEXT("Font"), Color, TEXT("Text colour"), "text-color", 1, Edit::Color, "color"},
        {"highlight", Home, TEXT("Font"), Color, TEXT("Highlight"), "highlight", 1, Edit::Highlight, "highlight",
         -1000, 0, 0, "", "", Selection},
        {"caps", Home, TEXT("Font"), Toggle, TEXT("All capitals"), "caps", 1, Edit::Caps, "caps"},
        {"smallCaps", Home, TEXT("Font"), Toggle, TEXT("Small capitals"), "small-caps", 1, Edit::SmallCaps, "smallCaps"},
        {"textCase", Home, TEXT("Font"), Choice, TEXT("Change case"), "text-case", 1, Edit::TextCase, ""},
        {"clearFormat", Home, TEXT("Font"), Action, TEXT("Clear formatting"), "clear-format", 1, Edit::ClearFormat, ""},
        {"copyFormat", Home, TEXT("Copy format"), Action, TEXT("Copy format"), "copy-format", 4, Edit::CopyFormat, ""},
        {"pasteFormat", Home, TEXT("Copy format"), Action, TEXT("Use format"), "paste-format", 4, Edit::PasteFormat, "",
         -1000, 0, 0, "", "", CopiedFormat},

        {"style", Home, TEXT("Paragraph"), Choice, TEXT("Style"), "", 8, Edit::Style, "style"},
        {"bullets", Home, TEXT("Paragraph"), Toggle, TEXT("Bullets"), "bullets", 1, Edit::List, "list",
         Format::Bullets, 0, 0, "dot", "none"},
        {"numbers", Home, TEXT("Paragraph"), Toggle, TEXT("Numbers"), "numbers", 1, Edit::List, "list",
         Format::Numbers, 0, 0, "1.", "none"},
        {"list", Home, TEXT("Paragraph"), Choice, TEXT("List"), "list", 1, Edit::List, ""},
        {"indentLess", Home, TEXT("Paragraph"), Action, TEXT("Less indent"), "indent-less", 1, Edit::Indent, "", 0},
        {"indentMore", Home, TEXT("Paragraph"), Action, TEXT("More indent"), "indent-more", 1, Edit::Indent, "", 1},
        {"alignLeft", Home, TEXT("Paragraph"), Toggle, TEXT("Left"), "align-left", 1, Edit::Align, "align",
         Format::AlignLeft, Format::AlignLeft, Format::AlignLeft},
        {"alignCenter", Home, TEXT("Paragraph"), Toggle, TEXT("Centre"), "align-center", 1, Edit::Align, "align",
         Format::AlignCenter, Format::AlignCenter, Format::AlignLeft},
        {"alignRight", Home, TEXT("Paragraph"), Toggle, TEXT("Right"), "align-right", 1, Edit::Align, "align",
         Format::AlignRight, Format::AlignRight, Format::AlignLeft},
        {"alignJustify", Home, TEXT("Paragraph"), Toggle, TEXT("Justified"), "align-justify", 1, Edit::Align, "align",
         Format::AlignJustify, Format::AlignJustify, Format::AlignLeft},
        {"lineSpacing", Home, TEXT("Paragraph"), Choice, TEXT("Line spacing"), "line-spacing", 1, Edit::LineSpacing, "lineSpacing"},
        {"shading", Home, TEXT("Paragraph"), Color, TEXT("Background"), "shading", 1, Edit::Shading, "shading"},
        {"rtl", Home, TEXT("Paragraph"), Toggle, TEXT("Right to left"), "rtl", 1, Edit::Rtl, "rtl"},

        {"spaceBefore", Home, TEXT("Spacing"), Stepper, TEXT("Space before"), "", 8, Edit::SpaceBefore, "spaceBefore"},
        {"spaceAfter", Home, TEXT("Spacing"), Stepper, TEXT("Space after"), "", 8, Edit::SpaceAfter, "spaceAfter"},
        {"firstLine", Home, TEXT("Spacing"), Choice, TEXT("First line"), "", 8, Edit::FirstLine, "firstLine"},

        {"restartNumbering", Home, TEXT("Numbering"), Action, TEXT("Restart"), "", 4, Edit::RestartNumbering, "",
         -1000, 0, 0, "", "", NumberedList},
        {"continueNumbering", Home, TEXT("Numbering"), Action, TEXT("Continue"), "", 4, Edit::ContinueNumbering, "",
         -1000, 0, 0, "", "", NumberedList}
    };
    return commands;
}

const Command *Command::find(const QString &name)
{
    for (const Command &command : all()) {
        if (name == QLatin1String(command.name))
            return &command;
    }
    return nullptr;
}

bool Command::edit(const QVariant &value, TextEdit *edit) const
{
    *edit = TextEdit();
    edit->action = TextEdit::Format;
    edit->property = property;
    const bool isText = value.type() == QVariant::String;
    switch (type) {
    case Action:
        edit->on = stateValue == 1;
        return true;
    case Toggle:
        if (value.type() != QVariant::Bool)
            return false;
        edit->on = value.toBool();
        if (!plain()) {
            edit->value = edit->on ? number : offNumber;
            edit->text = QLatin1String(edit->on ? option : offOption);
        }
        return true;
    case Color:
        edit->text = value.toString();
        return isText;
    case Choice:
    case Stepper: {
        const bool wantsText = property == TextEdit::Font || property == TextEdit::Style || property == TextEdit::List;
        if (wantsText) {
            edit->text = value.toString();
            return isText;
        }
        bool ok = false;
        edit->value = isText ? 0 : value.toDouble(&ok);
        // The format has points, the engine mm
        if (property == TextEdit::SpaceBefore || property == TextEdit::SpaceAfter)
            edit->value *= MmPerPoint;
        return ok;
    }
    }
    return false;
}
