// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The format of the text at the cursor, or of the selected text, to change: font, size, styles,
// position, colour and highlight. Each change is made at once.
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    readonly property var format: openDocument.format

    allowedOrientations: Orientation.All

    // Editing stopped, or the document went
    onFormatChanged: if (!format.known && status === PageStatus.Active) pageStack.pop()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Clear formatting")
                onClicked: openDocument.clearFormat()
            }
        }

        Column {
            id: column

            width: parent.width

            PageHeader {
                title: qsTr("Text format")
            }

            ValueButton {
                label: qsTr("Font")
                value: page.format.font || qsTr("Several fonts")
                onClicked: pageStack.push(Qt.resolvedUrl("FontPage.qml"))
            }

            ValueButton {
                label: qsTr("Size")
                value: TextFormats.sizeText(page.format.size) || qsTr("Several sizes")
                onClicked: pageStack.push(Qt.resolvedUrl("FontSizePage.qml"))
            }

            TextSwitch {
                automaticCheck: false
                checked: !!page.format.bold
                text: qsTr("Bold")
                onClicked: openDocument.setBold(!checked)
            }

            TextSwitch {
                automaticCheck: false
                checked: !!page.format.italic
                text: qsTr("Italic")
                onClicked: openDocument.setItalic(!checked)
            }

            TextSwitch {
                automaticCheck: false
                checked: !!page.format.underline
                text: qsTr("Underline")
                onClicked: openDocument.setUnderline(!checked)
            }

            TextSwitch {
                automaticCheck: false
                checked: !!page.format.strikeout
                text: qsTr("Strikethrough")
                onClicked: openDocument.setStrikeout(!checked)
            }

            ComboBox {
                label: qsTr("Position")
                currentIndex: page.format.baseline === DocumentController.Superscript ? 1
                              : page.format.baseline === DocumentController.Subscript ? 2 : 0

                menu: ContextMenu {
                    MenuItem {
                        text: qsTr("Normal")
                        onClicked: openDocument.setBaseline(DocumentController.Normal)
                    }
                    MenuItem {
                        text: qsTr("Superscript")
                        onClicked: openDocument.setBaseline(DocumentController.Superscript)
                    }
                    MenuItem {
                        text: qsTr("Subscript")
                        onClicked: openDocument.setBaseline(DocumentController.Subscript)
                    }
                }
            }

            ColorItem {
                label: qsTr("Text colour")
                hex: page.format.color || ""
                noneText: qsTr("Automatic")
                onClicked: {
                    var colors = pageStack.push(Qt.resolvedUrl("ColorPage.qml"), {
                        title: qsTr("Text colour"), colors: TextFormats.colors, noneText: qsTr("Automatic"),
                        current: hex
                    })
                    colors.chosen.connect(function (chosen) { openDocument.setTextColor(chosen) })
                }
            }

            // As a highlighter: on what is selected
            ColorItem {
                label: qsTr("Highlight")
                hex: page.format.highlight || ""
                noneText: openDocument.hasSelection ? qsTr("None") : qsTr("Select text first")
                enabled: openDocument.hasSelection
                onClicked: {
                    var colors = pageStack.push(Qt.resolvedUrl("ColorPage.qml"), {
                        title: qsTr("Highlight"), colors: TextFormats.highlights, noneText: qsTr("No highlight"),
                        current: hex
                    })
                    colors.chosen.connect(function (chosen) { openDocument.setHighlight(chosen) })
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
