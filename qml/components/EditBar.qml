// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    EditBar - undo, redo, cut, copy, paste and select all, at the bottom of the page. Viewing, only
    copy and select all. While editing, above them the format at the cursor: bold, italic,
    underline and strikeout to turn on and off, and the font and its size, which open the rest;
    and the paragraph's: its style, which opens the rest, bullets and numbers to turn on and off,
    and the indent (in a list, its level).

    Properties:
        shown (bool) - it comes up from below; shownHeight (real) - how much of it is up
        editing, hasSelection, canPaste, canUndo, canRedo (bool)
        format (var) - DocumentController.format

    Signals: undo(), redo(), cut(), copy(), paste(), selectAll(); bold(bool on), italic(bool on),
    underline(bool on), strikeout(bool on), formatWanted(); paragraphWanted(), bullets(bool on),
    numbers(bool on), indent(bool more)
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Item {
    id: bar

    property bool shown
    property bool editing
    property bool hasSelection
    property bool canPaste
    property bool canUndo
    property bool canRedo
    property var format: ({})
    readonly property bool formatShown: editing && !!format.known
    readonly property real shownHeight: Math.max(0, parent.height - y)

    signal undo()
    signal redo()
    signal cut()
    signal copy()
    signal paste()
    signal selectAll()
    signal bold(bool on)
    signal italic(bool on)
    signal underline(bool on)
    signal strikeout(bool on)
    signal formatWanted()
    signal paragraphWanted()
    signal bullets(bool on)
    signal numbers(bool on)
    signal indent(bool more)

    width: parent.width
    height: Theme.itemSizeSmall * (formatShown ? 3 : 1)
    y: parent.height - (shown ? height : 0)
    visible: y < parent.height

    Behavior on y { NumberAnimation { duration: 200; easing.type: Easing.InOutQuad } }

    PanelBackground {
        anchors.fill: parent
    }

    // So that taps don't go through to the page
    MouseArea {
        anchors.fill: parent
    }

    Row {
        id: styles

        width: parent.width
        height: Theme.itemSizeSmall
        visible: bar.formatShown

        Repeater {
            // The letters are those of the language's word processors; strikeout is the same in all
            model: [
                { name: "bold", text: qsTr("B") },
                { name: "italic", text: qsTr("I") },
                { name: "underline", text: qsTr("U") },
                { name: "strikeout", text: "abc" }
            ]

            BackgroundItem {
                readonly property bool on: !!bar.format[modelData.name]

                width: Theme.itemSizeSmall
                height: styles.height
                highlighted: down || on
                onClicked: bar[modelData.name](!on)

                Label {
                    anchors.centerIn: parent
                    font.pixelSize: Theme.fontSizeLarge
                    font.family: Theme.fontFamilyHeading
                    font.bold: modelData.name === "bold"
                    font.italic: modelData.name === "italic"
                    font.underline: modelData.name === "underline"
                    font.strikeout: modelData.name === "strikeout"
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: modelData.text
                }
            }
        }

        BackgroundItem {
            width: styles.width - 4 * Theme.itemSizeSmall
            height: styles.height
            onClicked: bar.formatWanted()

            Label {
                id: fontName

                anchors {
                    left: parent.left
                    leftMargin: Theme.paddingMedium
                    right: fontSize.left
                    rightMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: bar.format.font || qsTr("Several fonts")
            }

            Label {
                id: fontSize

                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                color: parent.highlighted ? Theme.highlightColor : Theme.secondaryColor
                text: bar.format.size > 0 ? Number(bar.format.size).toLocaleString(Qt.locale(), "f", bar.format.size % 1 ? 1 : 0) : ""
            }
        }
    }

    Row {
        id: paragraph

        y: Theme.itemSizeSmall
        width: parent.width
        height: Theme.itemSizeSmall
        visible: bar.formatShown

        BackgroundItem {
            width: paragraph.width - 4 * Theme.itemSizeSmall
            height: paragraph.height
            onClicked: bar.paragraphWanted()

            Label {
                anchors {
                    left: parent.left
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: bar.format.style ? TextFormats.styleName(bar.format.style) : qsTr("Several styles")
            }
        }

        Repeater {
            model: [
                { list: DocumentController.Bullets, text: "\u2022 \u2022" },
                { list: DocumentController.Numbers, text: "1. 2." }
            ]

            BackgroundItem {
                readonly property bool on: bar.format.list === modelData.list

                width: Theme.itemSizeSmall
                height: paragraph.height
                highlighted: down || on
                onClicked: {
                    if (modelData.list === DocumentController.Bullets)
                        bar.bullets(!on)
                    else
                        bar.numbers(!on)
                }

                Label {
                    anchors.centerIn: parent
                    font.pixelSize: Theme.fontSizeSmall
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: modelData.text
                }
            }
        }

        Repeater {
            model: [false, true]

            BackgroundItem {
                width: Theme.itemSizeSmall
                height: paragraph.height
                onClicked: bar.indent(modelData)

                IndentIcon {
                    anchors.centerIn: parent
                    width: Theme.iconSizeSmall * 0.75
                    height: width
                    more: modelData
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }
        }
    }

    Row {
        id: buttons

        readonly property int count: bar.editing ? 6 : 2

        width: parent.width
        height: Theme.itemSizeSmall
        anchors.bottom: parent.bottom

        Repeater {
            model: [
                { name: "undo", text: qsTr("Undo"), editing: true },
                { name: "redo", text: qsTr("Redo"), editing: true },
                { name: "cut", text: qsTr("Cut"), editing: true },
                { name: "copy", text: qsTr("Copy"), editing: false },
                { name: "paste", text: qsTr("Paste"), editing: true },
                { name: "selectAll", text: qsTr("Select all"), editing: false }
            ]

            BackgroundItem {
                width: buttons.width / buttons.count
                height: buttons.height
                visible: bar.editing || !modelData.editing
                enabled: modelData.name === "paste" ? bar.canPaste
                         : modelData.name === "undo" ? bar.canUndo
                         : modelData.name === "redo" ? bar.canRedo
                         : modelData.name === "selectAll" || bar.hasSelection
                onClicked: bar[modelData.name]()

                Label {
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, parent.width - Theme.paddingSmall)
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeSmall
                    color: !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                           : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: modelData.text
                }
            }
        }
    }
}
