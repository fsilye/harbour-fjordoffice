// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    TextFormats - what the text format pages offer: font sizes and colours.

    Properties:
        sizes (list) - font sizes, in points
        colors (list) - text colours, "RRGGBB": those of the word processors' standard palette
        highlights (list) - highlight colours, "RRGGBB": those Word documents can have

        lineSpacings (list) - multiples of the line's height
        spaces (list) - space before and after paragraphs, in points
        firstLineIndent (real) - mm, as Word's
        lists (list) - {kind, text}: the lists to choose, kind as DocumentController.listKinds

    Functions:
        sizeText(real points) - as the locale writes it; "" for none
        styleName(string name) - a paragraph style's name in the app's language, for those of Word
        styleOrder(list names) - the styles as Word lists them: the most used first
        withValue(list values, real value) - those values and that one, in order; not 0, which
        stands for none
*/
pragma Singleton
import QtQuick 2.6

QtObject {
    readonly property var sizes: [8, 9, 10, 10.5, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72]
    readonly property var colors: ["000000", "7F7F7F", "C00000", "FF0000", "FFC000", "FFFF00",
                                   "92D050", "00B050", "00B0F0", "0070C0", "002060", "7030A0"]
    readonly property var highlights: ["FFFF00", "00FF00", "00FFFF", "FF00FF", "0000FF", "FF0000",
                                       "000080", "008080", "008000", "800080", "800000", "808000",
                                       "808080", "C0C0C0", "000000"]
    readonly property var lineSpacings: [1, 1.15, 1.5, 2, 2.5, 3]
    readonly property var spaces: [0, 6, 12, 18, 24]
    readonly property real firstLineIndent: 12.5
    readonly property var lists: [
        { kind: "none", text: qsTr("No list") },
        { kind: "dot", text: "\u2022  \u2022  \u2022" },
        { kind: "circle", text: "\u25e6  \u25e6  \u25e6" },
        { kind: "square", text: "\u25aa  \u25aa  \u25aa" },
        { kind: "dash", text: "\u2013  \u2013  \u2013" },
        { kind: "1.", text: "1.  2.  3." },
        { kind: "1)", text: "1)  2)  3)" },
        { kind: "I.", text: "I.  II.  III." },
        { kind: "A.", text: "A.  B.  C." },
        { kind: "a)", text: "a)  b)  c)" },
        { kind: "a.", text: "a.  b.  c." },
        { kind: "i.", text: "i.  ii.  iii." },
        { kind: "1.1.", text: "1.  1.1.  1.1.1." },
        { kind: "headings", text: qsTr("Numbered headings") }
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

    function styleOrder(names) {
        var first = ["Normal", "No Spacing", "Title", "Subtitle", "Heading 1", "Heading 2", "Heading 3", "Heading 4",
                     "Heading 5", "Heading 6", "Heading 7", "Heading 8", "Heading 9", "Quote", "Intense Quote", "List Paragraph"]
        var ordered = first.filter(function (name) { return names.indexOf(name) >= 0 })
        return ordered.concat(names.filter(function (name) { return first.indexOf(name) < 0 }))
    }

    function withValue(values, value) {
        if (!(value > 0) || values.indexOf(value) >= 0)
            return values
        return values.concat([value]).sort(function (a, b) { return a - b })
    }

    function sizeText(points) {
        return points > 0 ? Number(points).toLocaleString(Qt.locale(), "f", points % 1 ? 1 : 0) : ""
    }
}
