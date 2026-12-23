// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    TextFormats - the values of the ribbon's commands: font sizes, colours, lists, styles, and their texts.

    Properties:
        colors (list) - text colours, "RRGGBB": those of the word processors' standard palette
        highlights (list) - highlight colours, "RRGGBB": those Word documents can have


    Functions:
        options(string command, list styles) - what to choose from, for a command of
        DocumentController.commands(): {value, text}. styles: the document's
        valueText(string command, value) - the value a command has, to show (wrap: its name)
        step(real points, int direction) - the next space before or after a paragraph
        firstLine(real mm) - the one of the first line's options that is nearest: none, indented or hanging
        styleName(string name) - a paragraph style's name in the app's language, for those of Word
        styleOrder(list names) - the styles as Word lists them: the most used first
        layoutName(string name) - a slide layout's name in the app's language, for those of PowerPoint
*/
pragma Singleton
import QtQuick 2.6

QtObject {
    readonly property var _sizes: [8, 9, 10, 10.5, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72]
    readonly property var colors: ["000000", "7F7F7F", "C00000", "FF0000", "FFC000", "FFFF00",
                                   "92D050", "00B050", "00B0F0", "0070C0", "002060", "7030A0"]
    readonly property var highlights: ["FFFF00", "00FF00", "00FFFF", "FF00FF", "0000FF", "FF0000",
                                       "000080", "008080", "008000", "800080", "800000", "808000",
                                       "808080", "C0C0C0", "000000"]
    readonly property var _lineSpacings: [1, 1.15, 1.5, 2, 2.5, 3]
    readonly property var _spaces: [0, 6, 12, 18, 24, 30, 36, 48, 60, 72]
    // What a keyboard seldom has
    readonly property var _symbols: ["\u00a9", "\u00ae", "\u2122", "\u00a7", "\u00b6", "\u2020",
                                     "\u20ac", "\u00a3", "\u00a5", "\u00a2", "\u00b0", "\u00b1",
                                     "\u00d7", "\u00f7", "\u2260", "\u2264", "\u2265", "\u2248",
                                     "\u221e", "\u221a", "\u00bd", "\u00bc", "\u00be", "\u2030",
                                     "\u2192", "\u2190", "\u2191", "\u2193", "\u2194", "\u21d2",
                                     "\u2026", "\u2013", "\u2014", "\u00ab", "\u00bb", "\u201e",
                                     "\u201c", "\u201d", "\u2018", "\u2019", "\u2022", "\u00b7",
                                     "\u2713", "\u2717", "\u2605", "\u2665", "\u263a", "\u00bf"]
    readonly property real _firstLineIndent: 12.5 // mm, as Word's
    readonly property var _lists: [
        { value: "none", text: qsTr("No list") },
        { value: "dot", text: "\u2022  \u2022  \u2022" },
        { value: "circle", text: "\u25e6  \u25e6  \u25e6" },
        { value: "square", text: "\u25aa  \u25aa  \u25aa" },
        { value: "dash", text: "\u2013  \u2013  \u2013" },
        { value: "1.", text: "1.  2.  3." },
        { value: "1)", text: "1)  2)  3)" },
        { value: "I.", text: "I.  II.  III." },
        { value: "A.", text: "A.  B.  C." },
        { value: "a)", text: "a)  b)  c)" },
        { value: "a.", text: "a.  b.  c." },
        { value: "i.", text: "i.  ii.  iii." },
        { value: "1.1.", text: "1.  1.1.  1.1.1." },
        { value: "headings", text: qsTr("Numbered headings") }
    ]

    function styleName(name) {
        var number = /^(Heading|toc) ([1-9])$/.exec(name)
        if (number)
            return (number[1] === "toc" ? qsTr("Contents %1") : qsTr("Heading %1")).arg(number[2])
        switch (name) {
        case "Normal": return qsTr("Normal")
        case "No Spacing": return qsTr("No Spacing")
        case "Title": return qsTr("Title")
        case "Subtitle": return qsTr("Subtitle")
        case "Quote": return qsTr("Quote")
        case "Intense Quote": return qsTr("Intense Quote")
        case "List Paragraph": return qsTr("List Paragraph")
        case "Header": return qsTr("Header")
        case "Footer": return qsTr("Footer")
        case "Caption": return qsTr("Caption")
        case "footnote text": return qsTr("Footnote Text")
        case "endnote text": return qsTr("Endnote Text")
        case "TOC Heading": return qsTr("Contents Heading")
        case "table of figures": return qsTr("Table of Figures")
        }
        return name
    }

    function layoutName(name) {
        switch (name) {
        case "Title Slide": return qsTr("Title slide")
        case "Title and Content": return qsTr("Title and content")
        case "Section Header": return qsTr("Section header")
        case "Two Content": return qsTr("Two contents")
        case "Comparison": return qsTr("Comparison")
        case "Title Only": return qsTr("Title only")
        case "Blank": return qsTr("Blank")
        case "Content with Caption": return qsTr("Content with caption")
        case "Picture with Caption": return qsTr("Picture with caption")
        case "Title and Vertical Text": return qsTr("Title and vertical text")
        case "Vertical Title and Text": return qsTr("Vertical title and text")
        }
        return name
    }

    function styleOrder(names) {
        var first = ["Normal", "No Spacing", "Title", "Subtitle", "Heading 1", "Heading 2", "Heading 3", "Heading 4",
                     "Heading 5", "Heading 6", "Heading 7", "Heading 8", "Heading 9", "Quote", "Intense Quote", "List Paragraph"]
        var ordered = first.filter(function (name) { return names.indexOf(name) >= 0 })
        return ordered.concat(names.filter(function (name) { return first.indexOf(name) < 0 }))
    }

    function options(command, styles) {
        switch (command) {
        case "size": return _sizes.map(function (size) { return { value: size, text: _number(size, 1) } })
        case "lineSpacing": return _lineSpacings.map(function (line) { return { value: line, text: _number(line, 2) } })
        case "style": return styleOrder(styles).map(function (name) { return { value: name, text: styleName(name) } })
        case "list": return _lists
        // The values as sdkjs has them; each shows what it does
        case "textCase": return [
            { value: 0, text: qsTr("Like a sentence.") },
            { value: 1, text: qsTr("all small letters") },
            { value: 2, text: qsTr("ALL CAPITALS") },
            { value: 3, text: qsTr("Each Word") },
            { value: 4, text: qsTr("sMALL aND lARGE tHE oTHER wAY rOUND") }
        ]
        // As sdkjs has them; through (3) needs a shape's outline, which a picture hasn't
        case "wrap": return [
            { value: 0, text: qsTr("In line with text") },
            { value: 1, text: qsTr("Square") },
            { value: 2, text: qsTr("Tight") },
            { value: 4, text: qsTr("Top and bottom") },
            { value: 5, text: qsTr("Behind text") },
            { value: 6, text: qsTr("In front of text") }
        ]
        // Sizes as the engine knows them (TextEdit::pageSizes), with their measures
        case "pageSize": return [
            { value: "A3", text: "A3", note: qsTr("%1 × %2 mm").arg(297).arg(420) },
            { value: "A4", text: "A4", note: qsTr("%1 × %2 mm").arg(210).arg(297) },
            { value: "A5", text: "A5", note: qsTr("%1 × %2 mm").arg(148).arg(210) },
            { value: "B5", text: "B5", note: qsTr("%1 × %2 mm").arg(176).arg(250) },
            { value: "Letter", text: "Letter", note: qsTr("%1 × %2 mm").arg(_number(215.9, 1)).arg(_number(279.4, 1)) },
            { value: "Legal", text: "Legal", note: qsTr("%1 × %2 mm").arg(_number(215.9, 1)).arg(_number(355.6, 1)) }
        ]
        // As Word's (TextEdit::marginSets): top and bottom, left and right
        case "margins": return [
            { value: "normal", text: qsTr("Normal"), note: qsTr("%1 mm all round").arg(_number(25.4, 1)) },
            { value: "narrow", text: qsTr("Narrow"), note: qsTr("%1 mm all round").arg(_number(12.7, 1)) },
            { value: "moderate", text: qsTr("Moderate"), note: qsTr("%1 mm at the sides").arg(_number(19.05, 2)) },
            { value: "wide", text: qsTr("Wide"), note: qsTr("%1 mm at the sides").arg(_number(50.8, 1)) }
        ]
        case "columns": return [
            { value: 1, text: qsTr("One column") },
            { value: 2, text: qsTr("Two columns") },
            { value: 3, text: qsTr("Three columns") }
        ]
        // What it says goes into the document: in the app's language
        case "watermark": return [
            { value: "", text: qsTr("No watermark") },
            //: A watermark, across the page: capitals, short
            { value: qsTr("DRAFT"), text: qsTr("DRAFT") },
            { value: qsTr("CONFIDENTIAL"), text: qsTr("CONFIDENTIAL") },
            { value: qsTr("COPY"), text: qsTr("COPY") },
            { value: qsTr("URGENT"), text: qsTr("URGENT") }
        ]
        case "pageNumber": return [
            { value: "header-left", text: qsTr("Top, left") },
            { value: "header-center", text: qsTr("Top, centre") },
            { value: "header-right", text: qsTr("Top, right") },
            { value: "footer-left", text: qsTr("Bottom, left") },
            { value: "footer-center", text: qsTr("Bottom, centre") },
            { value: "footer-right", text: qsTr("Bottom, right") }
        ]
        case "footnoteFormat":
        case "endnoteFormat": return [
            { value: "decimal", text: "1, 2, 3" },
            { value: "lowerLetter", text: "a, b, c" },
            { value: "upperLetter", text: "A, B, C" },
            { value: "lowerRoman", text: "i, ii, iii" },
            { value: "upperRoman", text: "I, II, III" }
        ]
        //: The width of the pen that draws on a PDF, in millimetres
        case "penWidth": return [0.5, 1, 2, 4].map(function (mm) { return { value: mm, text: qsTr("%1 mm").arg(_number(mm, 1)) } })
        case "symbol": return _symbols.map(function (symbol) { return { value: symbol, text: symbol } })
        case "firstLine": return [
            { value: 0, text: qsTr("No indent") },
            { value: _firstLineIndent, text: qsTr("Indented") },
            { value: -_firstLineIndent, text: qsTr("Hanging") }
        ]
        }
        return []
    }

    function valueText(command, value) {
        switch (command) {
        case "font": return value || qsTr("Several fonts")
        case "size": return value > 0 ? _number(value, 1) : ""
        case "style": return value ? styleName(value) : qsTr("Several styles")
        case "slideLayout": return ""
        //: Points, the size of type
        case "spaceBefore": case "spaceAfter": return qsTr("%1 pt").arg(_number(value || 0, 1))
        case "pageSize": return value || qsTr("Other size")
        case "margins":
        case "columns":
            var known = options(command)
            for (var k = 0; k < known.length; ++k) {
                if (known[k].value === value)
                    return known[k].text
            }
            return command === "margins" ? qsTr("Other margins") : ""
        case "watermark": return value || qsTr("No watermark")
        case "wrap":
            var wraps = options("wrap")
            for (var i = 0; i < wraps.length; ++i) {
                if (wraps[i].value === value)
                    return wraps[i].text
            }
            return ""
        case "penWidth": return value > 0 ? qsTr("%1 mm").arg(_number(value, 1)) : ""
        case "firstLine": return value > 0 ? qsTr("Indented") : value < 0 ? qsTr("Hanging") : qsTr("No indent")
        }
        return ""
    }

    function step(points, direction) {
        var values = _spaces.filter(function (value) { return direction > 0 ? value > points : value < points })
        return values.length ? values[direction > 0 ? 0 : values.length - 1] : points
    }

    function firstLine(mm) {
        return mm > 0 ? _firstLineIndent : mm < 0 ? -_firstLineIndent : 0
    }

    // As the locale writes it, with no zeros at the end
    function _number(value, digits) {
        var factor = Math.pow(10, digits)
        var rounded = Math.round(value * factor) / factor
        while (digits > 0 && Math.round(rounded * Math.pow(10, digits - 1)) / Math.pow(10, digits - 1) === rounded)
            --digits
        return Number(rounded).toLocaleString(Qt.locale(), "f", digits)
    }
}
