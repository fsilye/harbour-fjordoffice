// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The selected text of a document, or its cursor, as the engine reports them; and what the app asks
// the engine to do with them.

#pragma once

#include "DocumentInfo.h"

#include <QJsonObject>
#include <QMetaType>
#include <QRectF>
#include <QMarginsF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

// The format of the text at the cursor, or of the selected text, and of its paragraph; as the
// engine reports it while editing. A selected text with more than one font has none, as for the
// size
struct TextFormat
{
    // As sdkjs has them
    enum Baseline {
        Normal = 0,
        Subscript = 1,
        Superscript = 2
    };
    enum Align {
        AlignUnknown = -1, // paragraphs with more than one
        AlignRight = 0,
        AlignLeft = 1,
        AlignCenter = 2,
        AlignJustify = 3
    };
    enum List {
        NoList = -1,
        Bullets = 0,
        Numbers = 1
    };
    enum LineRule {
        AtLeast = 0,
        Multiple = 1, // of the line's height
        Exactly = 2
    };

    bool known = false; // the engine reported it
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strikeout = false;
    bool caps = false;
    bool smallCaps = false;
    int baseline = Normal;
    QString font;
    double size = 0; // points
    QString color; // "RRGGBB", or "" for automatic
    QString highlight; // "RRGGBB", or "" for none
    // The paragraph's
    QString style;
    int align = AlignUnknown;
    int list = NoList;
    int lineRule = Multiple;
    double line = 0; // as lineRule: a multiple, or mm
    double spaceBefore = 0; // mm
    double spaceAfter = 0;
    double firstLine = 0; // mm; less than 0: hanging
    bool rtl = false;
    QString shading; // "RRGGBB", or "" for none
    // The table at the cursor, if there is one
    bool inTable = false;
    bool canMerge = false; // the selected cells
    bool canSplit = false; // the cell at the cursor
    QString tableStyle; // its id, as previews("tableStyles") has them
    QString tableStyleName;
    int rows = 0;
    int columns = 0;
    // A selected picture
    bool picture = false;
    int wrap = -1; // TextEdit::Wrap; -1 for none
    QString link; // the address of the link at the cursor; "" for none
    // The page setup of the section at the cursor, in mm
    double pageWidth = 0;
    double pageHeight = 0;
    bool landscape = false;
    QMarginsF margins; // left, top, right, bottom
    int pageColumns = 1;
    QString watermark; // its text; "" for none
    // Headers and footers
    bool inHeaderFooter = false;
    bool differentFirst = false;
    bool differentOddEven = false;
    bool inNote = false; // a footnote or an endnote
    // A PDF in the PDF editor: always known then
    bool pdf = false;
    bool pen = false; // fingers draw ink
    bool eraser = false; // fingers erase ink
    bool annotation = false; // one is selected
    bool textBox = false; // the cursor is in a text box (free text annotation): the keyboard writes there
    // A combo box or list box of a form, tapped: its options, and those chosen
    QString fieldType; // "comboBox", "listBox" or empty for none
    QStringList fieldOptions;
    QVector<int> fieldChosen;
    // A presentation: always known then. The current slide, which the slide commands change, from
    // 0; -1 for none
    int slide = -1;
    int slideCount = 0;
    bool slideHidden = false;
    int layout = -1; // the current slide's, as previews("layouts") has them; -1 if unknown
    QString layoutName; // its name in the file, mostly PowerPoint's English one

    void read(const QJsonObject &state);
};

inline bool operator==(const TextFormat &a, const TextFormat &b)
{
    return a.known == b.known && a.bold == b.bold && a.italic == b.italic && a.underline == b.underline
            && a.strikeout == b.strikeout && a.caps == b.caps && a.smallCaps == b.smallCaps && a.baseline == b.baseline && a.font == b.font && a.size == b.size
            && a.color == b.color && a.highlight == b.highlight && a.style == b.style && a.align == b.align
            && a.list == b.list && a.lineRule == b.lineRule && a.line == b.line && a.spaceBefore == b.spaceBefore
            && a.spaceAfter == b.spaceAfter && a.firstLine == b.firstLine && a.rtl == b.rtl
            && a.shading == b.shading && a.inTable == b.inTable && a.canMerge == b.canMerge && a.canSplit == b.canSplit
            && a.tableStyle == b.tableStyle && a.tableStyleName == b.tableStyleName && a.rows == b.rows && a.columns == b.columns
            && a.picture == b.picture && a.wrap == b.wrap && a.link == b.link
            && a.pageWidth == b.pageWidth && a.pageHeight == b.pageHeight && a.landscape == b.landscape
            && a.margins == b.margins && a.pageColumns == b.pageColumns && a.watermark == b.watermark
            && a.inHeaderFooter == b.inHeaderFooter && a.differentFirst == b.differentFirst && a.differentOddEven == b.differentOddEven
            && a.inNote == b.inNote && a.pdf == b.pdf && a.pen == b.pen && a.eraser == b.eraser
            && a.annotation == b.annotation && a.textBox == b.textBox && a.fieldType == b.fieldType
            && a.fieldOptions == b.fieldOptions && a.fieldChosen == b.fieldChosen
            && a.slide == b.slide && a.slideCount == b.slideCount && a.slideHidden == b.slideHidden && a.layout == b.layout
            && a.layoutName == b.layoutName;
}

// Everything is on a page, as parts of its width and height
struct TextSelection
{
    struct Area
    {
        int page = -1;
        QRectF rect;
    };

    // Where a selection starts or ends, or the cursor: a line as high as the text
    struct Line
    {
        int page = -1;
        QPointF top;
        QPointF bottom;
        bool isValid() const { return page >= 0; }
    };

    // A selected picture or shape: its corners, clockwise from the top left, or where it would
    // go while it is moved
    struct Drawing
    {
        int page = -1;
        QVector<QPointF> corners;
        bool canMove = false;
        bool canResize = false;
    };

    QVector<Area> areas; // what is selected; on a line, those that meet are one
    QVector<Drawing> drawings;
    Line start;
    Line end;
    Line cursor; // without a selection, and only while editing
    bool modified = false; // since the document was opened or saved
    bool canUndo = false;
    bool canRedo = false;
    // With the cursor: the text of its paragraph before and after it, some of it; for the keyboard.
    // Without the text being composed
    QString before;
    QString after;
    TextFormat format; // while editing
    bool formatCopied = false; // to use on other text (TextEdit::PasteFormat)
    // Finding: how many there are, which is selected (from 0, -1 for none), how many were replaced
    // (-1 before replacing all); count -1 while not finding
    struct Search
    {
        int count = -1;
        int current = -1;
        int replaced = -1;
    };
    Search search;
    // Once, after a change of the view: the place to show, as DocumentView's; -1 for none
    double navigate = -1;
    // A spreadsheet's selected cells: the active one (col, row), from 0, and the range from (c1, r1)
    // to (c2, r2). name: the active one's, as "B3"; text: its content as typed (a formula, not its
    // value)
    struct Cells
    {
        int col = -1;
        int row = -1;
        int c1 = -1;
        int r1 = -1;
        int c2 = -1;
        int r2 = -1;
        QString name;
        QString text;
        bool isValid() const { return col >= 0 && row >= 0; }
    };
    Cells cells;

    bool isEmpty() const { return areas.isEmpty(); }

    // From the engine's state (eoEngine.getState()) and the selection's bounds (boundsScript()),
    // both JSON. The pages are those of info
    void read(const QByteArray &state, const QByteArray &bounds, const DocumentInfo &info, bool editing);
    // JavaScript for the lines where the selection starts and ends, and the text around the cursor
    static const char *boundsScript();
    // Takes the text the keyboard is composing out of before
    void leaveOut(const QString &composed);
};

inline bool operator==(const TextSelection::Line &a, const TextSelection::Line &b)
{
    return a.page == b.page && a.top == b.top && a.bottom == b.bottom;
}

inline bool operator==(const TextSelection::Area &a, const TextSelection::Area &b)
{
    return a.page == b.page && a.rect == b.rect;
}

inline bool operator==(const TextSelection::Drawing &a, const TextSelection::Drawing &b)
{
    return a.page == b.page && a.corners == b.corners && a.canMove == b.canMove && a.canResize == b.canResize;
}

inline bool operator==(const TextSelection::Cells &a, const TextSelection::Cells &b)
{
    return a.col == b.col && a.row == b.row && a.c1 == b.c1 && a.r1 == b.r1 && a.c2 == b.c2 && a.r2 == b.r2
            && a.name == b.name && a.text == b.text;
}

inline bool operator==(const TextSelection &a, const TextSelection &b)
{
    return a.areas == b.areas && a.start == b.start && a.end == b.end && a.cursor == b.cursor && a.modified == b.modified
            && a.canUndo == b.canUndo && a.canRedo == b.canRedo && a.before == b.before && a.after == b.after
            && a.format == b.format && a.formatCopied == b.formatCopied && a.drawings == b.drawings
            && a.search.count == b.search.count && a.search.current == b.search.current && a.search.replaced == b.search.replaced
            && a.cells == b.cells;
}

inline bool operator!=(const TextSelection &a, const TextSelection &b) { return !(a == b); }

// Something to do with the text. Places as DocumentView.placeAt(): x a part of the page's width,
// y the page plus a part of its height
struct TextEdit
{
    enum Action {
        Edit, // start editing (on), or stop (off)
        Clear, // the selection
        SelectWords, // those from one place to another: a finger held down and moved
        Select, // from one place to another: a handle moved
        SelectAll,
        PutCursor, // only while editing
        Copy,
        Cut,
        Paste,
        Type, // from the keyboard, as a QInputMethodEvent: replace, then text, then compose
        Key, // a key, as the web's key codes
        Undo,
        Redo,
        Save, // to text (a file), in the format internal; on: a copy, which changes nothing in the
              // document; recovery: of the unsaved work
        Modified, // counts as changed: what was restored
        Password, // text, from the next saving on; "" for none
        Format, // of the selected text, or of what is typed at the cursor, or of the paragraphs:
                // property, to on, value or text
        InsertImage, // text: a picture file, which the worker copies into the engine's folder. In
                     // a PDF: value wide, in mm, and centred on from (a drawn signature)
        DragDrawing, // the selected picture: pressed at from, let go at to. On a corner it resizes
        Ink, // PDFs, with the pen or the eraser on: a finger along points
        // Spreadsheets. The cells from column from.x, row from.y to column to.x, row to.y (from 0)
        // selected; the active one is the first
        SelectCells,
        CellText, // the active cell's new content, text: as typed (a number, text or a formula)
        ClearCells // what the selected cells hold, not their format
    };

    // What Format changes
    enum Property {
        Bold, // on
        Italic,
        Underline,
        Strikeout,
        Baseline, // value: TextFormat::Baseline
        Font, // text
        Size, // value, points
        Color, // text: "RRGGBB", "theme:N" (the Nth of the document's own colours), or "" for automatic
        Highlight, // text: "RRGGBB", or "" for none
        Caps, // on
        SmallCaps,
        TextCase, // value: as sdkjs has them: 0 sentences, 1 lower case, 2 upper case, 3 each word, 4 the other way round
        ClearFormat, // all of it, as the paragraph's style has it
        CopyFormat, // to use on other text
        PasteFormat,
        // The paragraphs'
        Style, // text: its name
        Align, // value: TextFormat::Align
        List, // text: ListKind
        Indent, // on: more; else less. In a list, its level
        LineSpacing, // value: a multiple of the line's height
        SpaceBefore, // value: mm
        SpaceAfter,
        FirstLine, // value: mm; less than 0: hanging
        Rtl, // on: right to left
        Shading, // text: as Color, or "" for none
        RestartNumbering, // from 1
        ContinueNumbering, // from the list before
        // Tables
        InsertTable, // text: "<columns>x<rows>"
        TableStyle, // text: the style's id
        TableAction, // text: one of tableActions()
        // Pictures
        Wrap, // value: as sdkjs has it: 0 in line with the text, 1 square, 2 tight, 4 top and bottom, 5 behind, 6 in front
        OriginalSize,
        DeleteDrawing,
        Link, // text: a web or mail address; "" removes the link at the cursor
        Symbol, // not a format: text typed at the cursor. Commands make it a Type
        // The section's page setup
        PageSize, // text: one of pageSizes()
        Orientation, // value: 0 portrait, 1 landscape
        Margins, // text: one of marginSets()
        Columns, // value: 1 to 3
        Watermark, // text, diagonal and light grey; "" for none
        Break, // text: page, sectionNextPage, sectionContinuous, column
        // Headers and footers
        HeaderFooter, // text: header or footer, to write in it on page value; close
        DifferentFirst, // on
        DifferentOddEven,
        PageNumber, // text: header-left, header-center, header-right, footer-..., or here
        // Finding, also while viewing: text; value: FindOptions; on: forward
        Find,
        Replace, // the current match by replacement, then the next; on: all of them
        EndFind,
        // The view: the text laid out on pages from as wide and high in mm (to: a part of
        // DocumentView's place, to keep in view), letters by value; off: the document's pages
        MobileView,
        // Notes: text footnote or endnote (a new one at the cursor, written in at once), or back (from
        // the note to its place in the text)
        Note,
        // How the footnotes or the endnotes are numbered: text decimal, lowerLetter, upperLetter,
        // lowerRoman or upperRoman
        FootnoteFormat,
        EndnoteFormat,
        // The table of contents: text insert (at the cursor, from the headings) or update
        Contents,
        // PDFs. The selected text marked up in colour text ("RRGGBB")
        MarkHighlight,
        MarkUnderline,
        MarkStrikeout,
        // Ink: on, in colour text, value mm wide; off. PenColor and PenWidth are only the
        // controller's, for the next time the pen is on
        Pen,
        PenColor,
        PenWidth,
        Eraser, // on: fingers erase ink; off
        TextBox, // a new one centred on from, with the cursor in it
        DeleteAnnotation, // the one selected
        FieldOption, // value: the option to choose, from 0, in the combo box or list box tapped
        // Presentations: the current slide. text: add (after it, with its layout), duplicate,
        // delete, earlier, later (moved), hide, show; or go (to slide value)
        Slide,
        Layout // value: the current slide's new layout, as previews("layouts") has them
    };

    enum KeyCode {
        Tab = 9,
        Backspace = 8,
        Enter = 13,
        PageUp = 33,
        PageDown = 34,
        End = 35,
        Home = 36,
        Left = 37,
        Up = 38,
        Right = 39,
        Down = 40,
        Delete = 46
    };

    Action action = Clear;
    QPointF from;
    QPointF to;
    bool on = false;
    QString text; // to paste, and as the engine's own format if internal isn't empty; typed
    QString internal;
    // Typing. The keyboard composes a word (suggestions) until it is done, and replaces text: from
    // replaceStart, from the cursor, replaceLength characters. dropComposed: the word composed so
    // far goes first (the keyboard took it back, or replaces from where it began)
    QString compose;
    int replaceStart = 0;
    int replaceLength = 0;
    bool dropComposed = false;
    bool recovery = false;
    int key = 0; // KeyCode
    bool shift = false;
    int property = Bold; // Property
    double value = 0;
    QSize imageSize; // InsertImage: in pixels
    QString replacement; // Replace
    QVector<QPointF> points; // Ink

    enum FindOptions { MatchCase = 1, WholeWords = 2 };

    // The lists Format can make: none, bullets (dot, circle, square, dash), numbers (1., 1), I.,
    // A., a), a., i.) and multilevel ones (1. 1.1. 1.1.1., the same with the headings)
    static QStringList listKinds();
    // What TableAction does: rows and columns added and deleted, cells merged and split, the
    // table selected or deleted
    static QStringList tableActions();
    // A web or mail address that Link takes: http, https or mailto
    static bool isLink(const QString &text);
    // "RRGGBB"
    static bool isColor(const QString &text);
    // The page sizes PageSize knows, as {name, width, height} in mm, portrait; and the margins
    // Margins knows, as {name, left, top, right, bottom} (Word's)
    struct PaperSize { const char *name; double width, height; };
    struct MarginSet { const char *name; double left, top, right, bottom; };
    static const QVector<PaperSize> &pageSizes();
    static const QVector<MarginSet> &marginSets();
    // The engine's names of how notes are numbered
    static const QStringList &noteFormats();
    // Which of them it is; "" for another
    static QString pageSizeName(double width, double height);
    static QString marginSetName(const QMarginsF &margins);

    // Whether it changes the document
    bool changes() const { return action == Type || action == Key || action == Cut || action == Paste || action == Undo || action == Redo
                                    || action == CellText || action == ClearCells || action == InsertImage || action == DragDrawing || action == Ink
                                    || (action == Format && property != CopyFormat && property != HeaderFooter && property != Find
                                        && property != EndFind && property != MobileView && property != Pen
                                        && property != PenColor && property != PenWidth && property != Eraser
                                        && !(property == Slide && text == QLatin1String("go"))); }
    // Whether a later one of these can take its place before it is done
    bool replaceable() const
    {
        return action == SelectWords || action == Select || action == PutCursor || action == SelectCells
               || (action == Format && property == MobileView);
    }
    // A word composed, nothing else
    bool composesOnly() const { return action == Type && text.isEmpty() && !replaceLength && !dropComposed && !compose.isEmpty(); }
    // As JavaScript for the engine, in a document of those pages
    QByteArray script(const QVector<QSizeF> &pages) const;
    // As JavaScript for a spreadsheet's engine: only the cells' own actions, the clipboard, undo and
    // redo, and Modified; nothing for the others
    QByteArray sheetScript() const;

private:
    QString typeScript() const;
    QString formatScript() const;
};

Q_DECLARE_METATYPE(TextSelection)
Q_DECLARE_METATYPE(TextEdit)
