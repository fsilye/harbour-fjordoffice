// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    ColorItem - a line with a label and a colour, or the text for none.

    Properties:
        label (string)
        hex (string) - the colour, "RRGGBB"; or "" for none
        noneText (string) - shown for none
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

BackgroundItem {
    id: item

    property alias label: label.text
    property string hex
    property string noneText

    width: parent.width
    height: Theme.itemSizeSmall

    Label {
        id: label

        anchors {
            left: parent.left
            leftMargin: Theme.horizontalPageMargin
            right: swatch.left
            rightMargin: Theme.paddingMedium
            verticalCenter: parent.verticalCenter
        }
        truncationMode: TruncationMode.Fade
        color: !item.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
               : item.highlighted ? Theme.highlightColor : Theme.primaryColor
    }

    Rectangle {
        id: swatch

        anchors {
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        width: item.hex ? Theme.iconSizeSmall : none.width
        height: Theme.iconSizeSmall
        radius: Theme.paddingSmall
        color: item.hex ? "#" + item.hex : "transparent"
        border.width: item.hex ? 1 : 0
        border.color: Theme.rgba(Theme.primaryColor, Theme.opacityLow)

        Label {
            id: none

            anchors.centerIn: parent
            visible: !item.hex
            color: !item.enabled ? Theme.rgba(Theme.secondaryColor, Theme.opacityLow)
                   : item.highlighted ? Theme.highlightColor : Theme.secondaryColor
            text: item.noneText
        }
    }
}
