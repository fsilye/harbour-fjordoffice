// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    ActionItem - a line of a list of things to do, with its text.

    Properties: text (string)
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

BackgroundItem {
    property alias text: label.text

    width: parent.width
    height: Theme.itemSizeSmall

    Label {
        id: label

        x: Theme.horizontalPageMargin
        width: parent.width - 2 * Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        truncationMode: TruncationMode.Fade
        color: !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
               : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
    }
}
