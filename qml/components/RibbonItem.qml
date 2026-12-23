// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    RibbonItem - a command of the ribbon: an icon or a text to tap, a line with its value, or a
    number with less and more. How it looks follows from the command's type and width.

    Properties:
        command (var) - one of DocumentController.commands()
        current (var) - what DocumentController.commandState has for it
        columnWidth (real) - of one of the ribbon's columns

    Signals: run(var value) - to do, or a page of its own to open; wanted() - a choice or a colour: its values
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

BackgroundItem {
    id: item

    property var command
    property var current: ({})
    property real columnWidth: Theme.itemSizeSmall

    readonly property bool on: !!current.on
    readonly property bool stepper: command.type === DocumentController.Stepper
    readonly property bool isColor: command.type === DocumentController.Color
    // Its name and its value, on a line
    readonly property bool field: command.type === DocumentController.Choice && (!command.icon || command.name === "wrap")
    readonly property color textColor: !enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                                       : highlighted ? Theme.highlightColor : Theme.primaryColor

    signal run(var value)
    signal wanted()

    width: columnWidth * command.columns
    height: Theme.itemSizeSmall
    enabled: !!current.enabled
    highlighted: !stepper && (down || on)
    onClicked: {
        if (command.type === DocumentController.Action || command.type === DocumentController.Page)
            run(undefined)
        else if (command.type === DocumentController.Toggle)
            run(!on)
        else if (!stepper)
            wanted()
    }

    Icon {
        id: icon

        anchors {
            verticalCenter: parent.verticalCenter
            verticalCenterOffset: item.isColor ? -Theme.paddingSmall / 2 : 0
        }
        x: item.command.columns > 1 ? Theme.paddingMedium : (item.width - width) / 2
        width: Theme.iconSizeSmall
        height: width
        sourceSize: Qt.size(width, height)
        visible: !!item.command.icon
        source: visible ? Qt.resolvedUrl("../icons/" + item.command.icon + ".png") : ""
        color: item.textColor
    }

    // The colour it is; a frame for none
    Rectangle {
        anchors {
            horizontalCenter: icon.horizontalCenter
            top: icon.bottom
        }
        width: icon.width
        height: Theme.paddingSmall
        visible: item.isColor
        color: item.current.value ? "#" + item.current.value : "transparent"
        border.width: 1
        border.color: Theme.rgba(item.textColor, Theme.opacityLow)
    }

    Label {
        anchors {
            left: icon.visible ? icon.right : parent.left
            leftMargin: Theme.paddingMedium
            right: value.visible ? value.left : steps.visible ? steps.left : parent.right
            rightMargin: Theme.paddingMedium
            verticalCenter: parent.verticalCenter
        }
        visible: item.command.columns > 1 && !(item.field && item.command.columns < 8)
        truncationMode: TruncationMode.Fade
        color: item.textColor
        text: item.command.text
    }

    // A narrow line has only its value
    Label {
        id: value

        anchors {
            right: arrow.left
            rightMargin: Theme.paddingSmall
            verticalCenter: parent.verticalCenter
        }
        width: item.command.columns < 8 ? item.width - arrow.width - 2 * Theme.paddingMedium - Theme.paddingSmall
                                        : Math.min(implicitWidth, item.width * 0.6 - arrow.width)
        visible: item.field
        truncationMode: TruncationMode.Fade
        color: item.command.columns < 8 || item.highlighted || !item.enabled ? item.textColor : Theme.secondaryColor
        text: !item.field ? "" : item.command.name === "slideLayout" ? TextFormats.layoutName(item.current.text || "")
                                : item.current.text || TextFormats.valueText(item.command.name, item.current.value)
    }

    Label {
        id: arrow

        anchors {
            right: parent.right
            rightMargin: Theme.paddingMedium
            verticalCenter: parent.verticalCenter
        }
        visible: item.field
        font.pixelSize: Theme.fontSizeExtraSmall
        color: Theme.secondaryColor
        text: "\u25be"
    }

    Row {
        id: steps

        anchors.right: parent.right
        visible: item.stepper

        Repeater {
            model: item.stepper ? [-1, 0, 1] : 0

            BackgroundItem {
                readonly property real next: modelData === 0 ? 0 : TextFormats.step(item.current.value, modelData)

                width: modelData === 0 ? 2 * item.columnWidth : 1.5 * item.columnWidth
                height: item.height
                enabled: item.enabled && modelData !== 0 && next !== item.current.value
                onClicked: item.run(next)

                Label {
                    anchors.centerIn: parent
                    font.pixelSize: modelData === 0 ? Theme.fontSizeMedium : Theme.fontSizeExtraLarge
                    color: modelData === 0 ? item.textColor
                           : !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                           : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: modelData === 0 ? TextFormats.valueText(item.command.name, item.current.value)
                          : modelData < 0 ? "\u2212" : "+"
                }
            }
        }
    }
}
