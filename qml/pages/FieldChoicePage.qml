// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The options of a PDF form's combo box that was tapped: one is chosen with a tap.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var options: []
    property var chosen: [] // their numbers

    signal picked(int index)

    allowedOrientations: Orientation.All

    SilicaListView {
        anchors.fill: parent
        model: page.options
        header: PageHeader {
            title: qsTr("Choose")
        }

        delegate: BackgroundItem {
            id: item

            readonly property bool isChosen: page.chosen.indexOf(index) >= 0

            width: ListView.view.width
            height: Theme.itemSizeSmall
            highlighted: down || isChosen
            onClicked: {
                page.picked(index)
                pageStack.pop()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                truncationMode: TruncationMode.Fade
                text: modelData
                color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
        }

        VerticalScrollDecorator {}
    }
}
