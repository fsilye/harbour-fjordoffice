// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    EditBar - undo, redo, cut, copy, paste and select all, at the bottom of the page. Viewing, only
    copy and select all.

    Properties:
        shown (bool) - it comes up from below; shownHeight (real) - how much of it is up
        editing, hasSelection, canPaste, canUndo, canRedo (bool)

    Signals: undo(), redo(), cut(), copy(), paste(), selectAll()
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: bar

    property bool shown
    property bool editing
    property bool hasSelection
    property bool canPaste
    property bool canUndo
    property bool canRedo
    readonly property real shownHeight: Math.max(0, parent.height - y)

    signal undo()
    signal redo()
    signal cut()
    signal copy()
    signal paste()
    signal selectAll()

    width: parent.width
    height: Theme.itemSizeSmall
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
        id: buttons

        readonly property int count: bar.editing ? 6 : 2

        anchors.fill: parent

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
