// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// How to read a text file, when the engine guessed wrong.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog

    // As in src/core/TextOptions.h. A file without a delimiter has -1
    property int encoding
    property int delimiter

    readonly property var encodings: [
        { number: 46, name: "Unicode (UTF-8)" },
        { number: 48, name: "Unicode (UTF-16)" },
        { number: 49, name: "Unicode (UTF-16, big-endian)" },
        { number: 50, name: "Unicode (UTF-32)" },
        { number: 51, name: "Unicode (UTF-32, big-endian)" },
        { number: 44, name: qsTr("Western European (%1)").arg("Windows-1252") },
        { number: 37, name: qsTr("Western European (%1)").arg("ISO 8859-1") },
        { number: 38, name: qsTr("Western European (%1)").arg("ISO 8859-15") },
        { number: 39, name: qsTr("Western European (%1)").arg("DOS 850") },
        { number: 31, name: qsTr("Nordic (%1)").arg("DOS 865") },
        { number: 16, name: qsTr("Central European (%1)").arg("Windows-1250") },
        { number: 19, name: qsTr("Central European (%1)").arg("ISO 8859-2") },
        { number: 6, name: qsTr("Baltic (%1)").arg("Windows-1257") },
        { number: 14, name: qsTr("Cyrillic (%1)").arg("Windows-1251") },
        { number: 9, name: qsTr("Cyrillic (%1)").arg("KOI8-R") },
        { number: 10, name: qsTr("Cyrillic (%1)").arg("KOI8-U") },
        { number: 13, name: qsTr("Cyrillic (%1)").arg("DOS 866") },
        { number: 23, name: qsTr("Greek (%1)").arg("Windows-1253") },
        { number: 36, name: qsTr("Turkish (%1)").arg("Windows-1254") },
        { number: 26, name: qsTr("Hebrew (%1)").arg("Windows-1255") },
        { number: 2, name: qsTr("Arabic (%1)").arg("Windows-1256") },
        { number: 45, name: qsTr("Vietnamese (%1)").arg("Windows-1258") },
        { number: 32, name: qsTr("Thai (%1)").arg("TIS-620") },
        { number: 27, name: qsTr("Japanese (%1)").arg("Shift JIS") },
        { number: 28, name: qsTr("Korean (%1)").arg("Windows-949") },
        { number: 18, name: qsTr("Chinese, simplified (%1)").arg("GBK") },
        { number: 17, name: qsTr("Chinese, traditional (%1)").arg("Big5") }
    ]
    readonly property var delimiters: [
        { number: 2, name: qsTr("Semicolon") },
        { number: 4, name: qsTr("Comma") },
        { number: 1, name: qsTr("Tab") },
        { number: 5, name: qsTr("Space") },
        { number: 3, name: qsTr("Colon") }
    ]

    function placeOf(list, number) {
        for (var i = 0; i < list.length; ++i) {
            if (list[i].number === number)
                return i
        }
        return -1
    }

    allowedOrientations: Orientation.All
    onAccepted: {
        if (encodingBox.currentIndex >= 0)
            encoding = encodings[encodingBox.currentIndex].number
        if (delimiterBox.visible && delimiterBox.currentIndex >= 0)
            delimiter = delimiters[delimiterBox.currentIndex].number
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                acceptText: qsTr("Open again")
            }

            ParagraphLabel {
                text: dialog.delimiter >= 0
                      ? qsTr("The file doesn't say how it is written. Choose something else if letters or columns are wrong.")
                      : qsTr("The file doesn't say how it is written. Choose something else if letters are wrong.")
            }

            ComboBox {
                id: encodingBox

                label: qsTr("Encoding")
                currentIndex: dialog.placeOf(dialog.encodings, dialog.encoding)
                menu: ContextMenu {
                    Repeater {
                        model: dialog.encodings

                        MenuItem { text: modelData.name }
                    }
                }
            }

            ComboBox {
                id: delimiterBox

                visible: dialog.delimiter >= 0
                label: qsTr("Delimiter")
                currentIndex: dialog.placeOf(dialog.delimiters, dialog.delimiter)
                menu: ContextMenu {
                    Repeater {
                        model: dialog.delimiters

                        MenuItem { text: modelData.name }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
