// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A paragraph style to choose, from those of the document. Goes back when one is chosen.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list

        anchors.fill: parent
        model: TextFormats.styleOrder(openDocument.styles)
        header: PageHeader {
            title: qsTr("Style")
        }

        delegate: BackgroundItem {
            width: list.width
            height: Theme.itemSizeSmall
            highlighted: down || modelData === openDocument.format.style
            onClicked: {
                openDocument.setStyle(modelData)
                pageStack.pop()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: TextFormats.styleName(modelData)
            }
        }

        VerticalScrollDecorator {}
    }
}
