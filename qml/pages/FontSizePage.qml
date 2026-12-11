// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A font size to choose. Goes back when one is chosen.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list

        anchors.fill: parent
        model: TextFormats.sizes
        header: PageHeader {
            title: qsTr("Size")
        }
        Component.onCompleted: {
            var current = TextFormats.sizes.indexOf(openDocument.format.size)
            if (current >= 0)
                positionViewAtIndex(current, ListView.Center)
        }

        delegate: BackgroundItem {
            width: list.width
            height: Theme.itemSizeSmall
            highlighted: down || modelData === openDocument.format.size
            onClicked: {
                openDocument.setFontSize(modelData)
                pageStack.pop()
            }

            Label {
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: TextFormats.sizeText(modelData)
            }
        }

        VerticalScrollDecorator {}
    }
}
