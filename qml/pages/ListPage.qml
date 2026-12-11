// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A list to make of the paragraphs, or none. In a list, its level changes to the one chosen, all
// of it; none is only for the paragraphs at the cursor or selected. Goes back when one is chosen.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list

        anchors.fill: parent
        model: TextFormats.lists
        header: PageHeader {
            title: qsTr("List")
        }

        delegate: BackgroundItem {
            width: list.width
            height: Theme.itemSizeSmall
            onClicked: {
                openDocument.setList(modelData.kind)
                pageStack.pop()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: modelData.text
            }
        }

        VerticalScrollDecorator {}
    }
}
