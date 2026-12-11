// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    PageNumber - where in a document this is, over its lower edge, with a way back after a jump.

    Properties:
        number (int) - the page, from 1; count (int) - of all
        shown (bool)
        tappable (bool) - clicked() can do something
        canGoBack (bool) - shows the button for back()

    Signals: clicked(), back()
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: root

    property int number
    property int count
    property bool shown
    property bool tappable
    property bool canGoBack

    signal clicked()
    signal back()

    width: pill.width
    height: pill.height
    opacity: shown ? 1.0 : 0.0

    Behavior on opacity { FadeAnimator {} }

    Rectangle {
        id: pill

        width: label.width + 2 * Theme.paddingLarge
        height: label.height + Theme.paddingMedium
        radius: height / 2
        color: Theme.rgba(Theme.highlightDimmerColor, 0.8)

        Label {
            id: label

            anchors.centerIn: parent
            color: area.pressed ? Theme.primaryColor : Theme.highlightColor
            text: qsTr("%1 / %2").arg(root.number).arg(root.count)
        }
    }

    MouseArea {
        id: area

        anchors {
            fill: pill
            margins: -Theme.paddingLarge
        }
        enabled: root.shown && root.tappable
        onClicked: root.clicked()
    }

    Rectangle {
        anchors {
            right: pill.left
            rightMargin: 2 * Theme.paddingLarge
            verticalCenter: pill.verticalCenter
        }
        width: Theme.itemSizeExtraSmall
        height: width
        radius: width / 2
        color: pill.color
        visible: root.canGoBack

        IconButton {
            anchors.centerIn: parent
            enabled: root.shown
            icon.source: "image://theme/icon-m-back"
            onClicked: root.back()
        }
    }
}
