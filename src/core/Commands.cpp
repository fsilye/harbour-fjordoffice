// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "Commands.h"

#include <QCoreApplication> // QT_TRANSLATE_NOOP
#include <QStringList>

#include <algorithm>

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
    static const char Insert[] = "insert";
    // Only while the cursor is in a table
    static const char Table[] = "table";
    // Only while a picture is selected
    static const char Picture[] = "picture";
    static const char Layout[] = "layout";
    // Only while the cursor is in a header or footer
    static const char Header[] = "header";
    static const char View[] = "view";
    static const char References[] = "references";
    // PDFs: their only tab so far
    static const char Annotate[] = "annotate";
    // Presentations only
    static const char Slides[] = "slides";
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
        {"find", Home, TEXT("Find"), Page, TEXT("Find and replace"), "search", 8, Edit::Find, ""},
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
         -1000, 0, 0, "", "", NumberedList},

        {"insertTable", Insert, TEXT("Tables"), Choice, TEXT("Table"), "table", 2, Edit::InsertTable, ""},
        {"insertPicture", Insert, TEXT("Pictures"), Page, TEXT("Picture"), "picture", 2, Edit::Wrap, ""},
        {"insertPhoto", Insert, TEXT("Pictures"), Page, TEXT("Camera"), "camera", 2, Edit::Wrap, ""},
        {"link", Insert, TEXT("Links"), Page, TEXT("Link"), "link", 2, Edit::Link, "link"},
        {"openLink", Insert, TEXT("Links"), Page, TEXT("Open link"), "open-link", 1, Edit::Link, "",
         -1000, 0, 0, "", "", InLink},
        {"removeLink", Insert, TEXT("Links"), Action, TEXT("Remove link"), "link-off", 1, Edit::Link, "",
         -1000, 0, 0, "", "", InLink},
        {"symbol", Insert, TEXT("Symbols"), Choice, TEXT("Symbol"), "symbol", 1, Edit::Symbol, ""},
        {"pageBreak", Insert, TEXT("Pages"), Action, TEXT("Page break"), "page-break", 4, Edit::Break, "",
         -1000, 0, 0, "page", "", InBody},
        {"sectionBreak", Insert, TEXT("Pages"), Action, TEXT("Section break"), "section-break", 4, Edit::Break, "",
         -1000, 0, 0, "sectionNextPage", "", InBody},
        {"header", Insert, TEXT("Pages"), Action, TEXT("Header"), "header", 4, Edit::HeaderFooter, "",
         -1000, 0, 0, "header", "", InBody},
        {"footer", Insert, TEXT("Pages"), Action, TEXT("Footer"), "footer", 4, Edit::HeaderFooter, "",
         -1000, 0, 0, "footer", "", InBody},
        {"pageNumber", Insert, TEXT("Pages"), Choice, TEXT("Page numbers"), "page-number", 8, Edit::PageNumber, ""},

        {"pageSize", Layout, TEXT("Page"), Choice, TEXT("Size"), "", 8, Edit::PageSize, "pageSize"},
        {"portrait", Layout, TEXT("Page"), Toggle, TEXT("Portrait"), "portrait", 4, Edit::Orientation, "orientation", 0, 0, 1},
        {"landscape", Layout, TEXT("Page"), Toggle, TEXT("Landscape"), "landscape", 4, Edit::Orientation, "orientation", 1, 1, 0},
        {"margins", Layout, TEXT("Page"), Choice, TEXT("Margins"), "", 8, Edit::Margins, "margins"},
        {"columns", Layout, TEXT("Text"), Choice, TEXT("Columns"), "", 8, Edit::Columns, "pageColumns"},
        {"watermark", Layout, TEXT("Text"), Choice, TEXT("Watermark"), "", 8, Edit::Watermark, "watermark"},

        {"footnote", References, TEXT("Notes"), Action, TEXT("Footnote"), "footnote", 4, Edit::Note, "",
         -1000, 0, 0, "footnote", "", InBody},
        {"endnote", References, TEXT("Notes"), Action, TEXT("Endnote"), "endnote", 4, Edit::Note, "",
         -1000, 0, 0, "endnote", "", InBody},
        {"backToText", References, TEXT("Notes"), Action, TEXT("Back to the text"), "back", 8, Edit::Note, "",
         -1000, 0, 0, "back", "", InNote},
        {"footnoteFormat", References, TEXT("Notes"), Choice, TEXT("Footnote numbers"), "", 8, Edit::FootnoteFormat, ""},
        {"endnoteFormat", References, TEXT("Notes"), Choice, TEXT("Endnote numbers"), "", 8, Edit::EndnoteFormat, ""},
        {"insertContents", References, TEXT("Table of contents"), Action, TEXT("Table of contents"), "contents", 4, Edit::Contents, "",
         -1000, 0, 0, "insert", "", InBody},
        {"updateContents", References, TEXT("Table of contents"), Action, TEXT("Update"), "update-contents", 4, Edit::Contents, "",
         -1000, 0, 0, "update"},

        {"mobileView", View, TEXT("View"), Toggle, TEXT("Mobile view"), "mobile-view", 8, Edit::MobileView, "mobileView"},
        {"headings", View, TEXT("View"), Page, TEXT("Headings"), "headings", 4, Edit::Find, ""},
        {"wordCount", View, TEXT("View"), Page, TEXT("Word count"), "word-count", 4, Edit::Find, ""},

        {"differentFirst", Header, TEXT("Header and footer"), Toggle, TEXT("Different first page"), "", 8, Edit::DifferentFirst,
         "differentFirst", -1000, 0, 0, "", "", InHeaderFooter},
        {"differentOddEven", Header, TEXT("Header and footer"), Toggle, TEXT("Different odd and even pages"), "", 8,
         Edit::DifferentOddEven, "differentOddEven", -1000, 0, 0, "", "", InHeaderFooter},
        {"pageNumberHere", Header, TEXT("Header and footer"), Action, TEXT("Page number"), "page-number", 4, Edit::PageNumber, "",
         -1000, 0, 0, "here", "", InHeaderFooter},
        {"closeHeader", Header, TEXT("Header and footer"), Action, TEXT("Close"), "close", 4, Edit::HeaderFooter, "",
         -1000, 0, 0, "close", "", InHeaderFooter},

        {"wrap", Picture, TEXT("Picture"), Choice, TEXT("Wrap text"), "wrap", 8, Edit::Wrap, "wrap",
         -1000, 0, 0, "", "", PictureSelected},
        {"originalSize", Picture, TEXT("Picture"), Action, TEXT("Original size"), "original-size", 4, Edit::OriginalSize, "",
         -1000, 0, 0, "", "", PictureSelected},
        {"deletePicture", Picture, TEXT("Picture"), Action, TEXT("Delete picture"), "delete-picture", 4, Edit::DeleteDrawing, "",
         -1000, 0, 0, "", "", PictureSelected},

        {"rowAbove", Table, TEXT("Rows and columns"), Action, TEXT("Row above"), "row-above", 1, Edit::TableAction, "",
         -1000, 0, 0, "rowAbove", "", InTable},
        {"rowBelow", Table, TEXT("Rows and columns"), Action, TEXT("Row below"), "row-below", 1, Edit::TableAction, "",
         -1000, 0, 0, "rowBelow", "", InTable},
        {"columnLeft", Table, TEXT("Rows and columns"), Action, TEXT("Column to the left"), "column-left", 1, Edit::TableAction, "",
         -1000, 0, 0, "columnLeft", "", InTable},
        {"columnRight", Table, TEXT("Rows and columns"), Action, TEXT("Column to the right"), "column-right", 1, Edit::TableAction, "",
         -1000, 0, 0, "columnRight", "", InTable},
        {"deleteRow", Table, TEXT("Rows and columns"), Action, TEXT("Delete row"), "delete-row", 1, Edit::TableAction, "",
         -1000, 0, 0, "deleteRow", "", InTable},
        {"deleteColumn", Table, TEXT("Rows and columns"), Action, TEXT("Delete column"), "delete-column", 1, Edit::TableAction, "",
         -1000, 0, 0, "deleteColumn", "", InTable},
        {"merge", Table, TEXT("Cells"), Action, TEXT("Merge cells"), "merge-cells", 4, Edit::TableAction, "",
         -1000, 0, 0, "merge", "", MergeableCells},
        {"split", Table, TEXT("Cells"), Action, TEXT("Split cell"), "split-cell", 4, Edit::TableAction, "",
         -1000, 0, 0, "split", "", SplittableCell},
        {"tableStyle", Table, TEXT("Table"), Choice, TEXT("Table style"), "", 8, Edit::TableStyle, "tableStyle",
         -1000, 0, 0, "", "", InTable},
        {"selectTable", Table, TEXT("Table"), Action, TEXT("Select table"), "select-table", 4, Edit::TableAction, "",
         -1000, 0, 0, "select", "", InTable},
        {"deleteTable", Table, TEXT("Table"), Action, TEXT("Delete table"), "delete-table", 4, Edit::TableAction, "",
         -1000, 0, 0, "deleteTable", "", InTable},

        {"markHighlight", Annotate, TEXT("Mark the text"), Color, TEXT("Highlight"), "mark-highlight", 1, Edit::MarkHighlight, "",
         -1000, 0, 0, "", "", Selection},
        {"markUnderline", Annotate, TEXT("Mark the text"), Color, TEXT("Underline"), "underline", 1, Edit::MarkUnderline, "",
         -1000, 0, 0, "", "", Selection},
        {"markStrikeout", Annotate, TEXT("Mark the text"), Color, TEXT("Strike out"), "strikeout", 1, Edit::MarkStrikeout, "",
         -1000, 0, 0, "", "", Selection},
        {"pen", Annotate, TEXT("Draw"), Toggle, TEXT("Pen"), "pen", 1, Edit::Pen, "pen"},
        {"penColor", Annotate, TEXT("Draw"), Color, TEXT("Pen colour"), "pen-color", 1, Edit::PenColor, "penColor"},
        {"penWidth", Annotate, TEXT("Draw"), Choice, TEXT("Pen width"), "pen-width", 1, Edit::PenWidth, "penWidth"},
        {"eraser", Annotate, TEXT("Draw"), Toggle, TEXT("Eraser"), "eraser", 1, Edit::Eraser, "eraser"},
        {"textBox", Annotate, TEXT("Add"), Page, TEXT("Text box"), "text-box", 4, Edit::TextBox, ""},
        {"deleteAnnotation", Annotate, TEXT("Add"), Action, TEXT("Delete"), "delete-annotation", 4, Edit::DeleteAnnotation, "",
         -1000, 0, 0, "", "", AnnotationSelected},
        {"signature", Annotate, TEXT("Forms"), Page, TEXT("Signature"), "signature", 4, Edit::FieldOption, ""},
        {"nextField", Annotate, TEXT("Forms"), Page, TEXT("Next required field"), "next-field", 4, Edit::FieldOption, "",
         -1000, 0, 0, "", "", EmptyRequiredField},

        {"addSlide", Slides, TEXT("Slides"), Action, TEXT("New slide"), "slide-add", 4, Edit::Slide, "",
         -1000, 0, 0, "add"},
        {"duplicateSlide", Slides, TEXT("Slides"), Action, TEXT("Duplicate slide"), "slide-duplicate", 4, Edit::Slide, "",
         -1000, 0, 0, "duplicate"},
        {"slideEarlier", Slides, TEXT("Slides"), Action, TEXT("Move up"), "slide-earlier", 2, Edit::Slide, "",
         -1000, 0, 0, "earlier", "", NotFirstSlide},
        {"slideLater", Slides, TEXT("Slides"), Action, TEXT("Move down"), "slide-later", 2, Edit::Slide, "",
         -1000, 0, 0, "later", "", NotLastSlide},
        {"hideSlide", Slides, TEXT("Slides"), Toggle, TEXT("Hide slide"), "slide-hide", 2, Edit::Slide, "slideHidden",
         1, 0, 0, "hide", "show"},
        {"deleteSlide", Slides, TEXT("Slides"), Action, TEXT("Delete slide"), "slide-delete", 2, Edit::Slide, "",
         -1000, 0, 0, "delete", "", SeveralSlides},
        {"slideLayout", Slides, TEXT("Layout"), Choice, TEXT("Layout"), "slide-layout", 8, Edit::Layout, "layout"},
        {"insertTextBox", Insert, TEXT("Text"), Page, TEXT("Text box"), "text-box", 4, Edit::TextBox, ""}
    };
    return commands;
}

bool Command::isFor(int kind) const
{
    // What sdkjs' presentations have too: no styles, pages, notes, headers or highlight; links not yet
    static const QStringList Presentations = {
        QStringLiteral("font"), QStringLiteral("size"), QStringLiteral("bold"), QStringLiteral("italic"),
        QStringLiteral("underline"), QStringLiteral("strikeout"), QStringLiteral("subscript"), QStringLiteral("superscript"),
        QStringLiteral("textColor"), QStringLiteral("caps"), QStringLiteral("smallCaps"),
        QStringLiteral("textCase"), QStringLiteral("clearFormat"), QStringLiteral("bullets"), QStringLiteral("numbers"),
        QStringLiteral("indentLess"), QStringLiteral("indentMore"), QStringLiteral("alignLeft"), QStringLiteral("alignCenter"),
        QStringLiteral("alignRight"), QStringLiteral("alignJustify"), QStringLiteral("lineSpacing"),
        QStringLiteral("insertTable"), QStringLiteral("insertPicture"), QStringLiteral("insertPhoto"), QStringLiteral("insertTextBox"),
        QStringLiteral("symbol"),
        QStringLiteral("deletePicture"), QStringLiteral("rowAbove"), QStringLiteral("rowBelow"), QStringLiteral("columnLeft"),
        QStringLiteral("columnRight"), QStringLiteral("deleteRow"), QStringLiteral("deleteColumn"), QStringLiteral("merge"),
        QStringLiteral("split"), QStringLiteral("selectTable"), QStringLiteral("deleteTable")
    };
    if (qstrcmp(tab, "annotate") == 0)
        return kind == DocumentInfo::Pdf;
    if (kind == DocumentInfo::Presentation)
        return qstrcmp(tab, "slides") == 0 || Presentations.contains(QLatin1String(name));
    return qstrcmp(tab, "slides") != 0 && qstrcmp(name, "insertTextBox") != 0;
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
        edit->text = QLatin1String(option);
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
        // PDFs' marks and ink have a colour, always
        if (property == TextEdit::MarkHighlight || property == TextEdit::MarkUnderline || property == TextEdit::MarkStrikeout
                || property == TextEdit::PenColor)
            return isText && TextEdit::isColor(edit->text);
        return isText;
    case Page:
        edit->text = value.toString();
        // Nothing removes it
        return property == TextEdit::Link && isText && (edit->text.trimmed().isEmpty() || TextEdit::isLink(edit->text));
    case Choice:
    case Stepper: {
        const bool wantsText = property == TextEdit::Font || property == TextEdit::Style || property == TextEdit::List
                               || property == TextEdit::InsertTable || property == TextEdit::TableStyle
                               || property == TextEdit::Symbol || property == TextEdit::PageSize || property == TextEdit::Margins
                               || property == TextEdit::Watermark || property == TextEdit::PageNumber
                               || property == TextEdit::FootnoteFormat || property == TextEdit::EndnoteFormat;
        if (property == TextEdit::Symbol) {
            // One character, or two that are one (outside the BMP)
            edit->action = TextEdit::Type;
            edit->text = value.toString();
            return isText && !edit->text.isEmpty() && edit->text.size() <= 2 && edit->text.at(0) >= QChar(0x20);
        }
        if (property == TextEdit::PageSize || property == TextEdit::Margins) {
            // Only those it knows
            edit->text = value.toString();
            const bool size = property == TextEdit::PageSize;
            return isText && (size ? std::any_of(TextEdit::pageSizes().begin(), TextEdit::pageSizes().end(),
                                                         [edit](const TextEdit::PaperSize &one) { return edit->text == QLatin1String(one.name); })
                                   : std::any_of(TextEdit::marginSets().begin(), TextEdit::marginSets().end(),
                                                 [edit](const TextEdit::MarginSet &one) { return edit->text == QLatin1String(one.name); }));
        }
        if (property == TextEdit::FootnoteFormat || property == TextEdit::EndnoteFormat) {
            edit->text = value.toString();
            return isText && TextEdit::noteFormats().contains(edit->text);
        }
        if (wantsText) {
            edit->text = value.toString();
            return isText;
        }
        bool ok = false;
        edit->value = isText ? 0 : value.toDouble(&ok);
        // The format has points, the engine mm
        if (property == TextEdit::SpaceBefore || property == TextEdit::SpaceAfter)
            edit->value *= MmPerPoint;
        if (property == TextEdit::PenWidth)
            return ok && edit->value > 0 && edit->value <= 20;
        return ok;
    }
    }
    return false;
}
