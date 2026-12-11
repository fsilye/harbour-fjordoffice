// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// One licence text. Shown paragraph by paragraph, as some are long.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property url file
    property string title

    allowedOrientations: Orientation.All

    Component.onCompleted: {
        var request = new XMLHttpRequest()
        request.onreadystatechange = function() {
            if (request.readyState === XMLHttpRequest.DONE)
                view.model = request.responseText.replace(/\r/g, "").trim().split(/\n\s*\n/)
        }
        request.open("GET", file)
        request.send()
    }

    SilicaListView {
        id: view

        anchors.fill: parent
        spacing: Theme.paddingMedium

        header: PageHeader {
            title: page.title
        }

        delegate: Label {
            x: Theme.horizontalPageMargin
            width: view.width - 2 * x
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.highlightColor
            text: modelData
        }

        footer: Item {
            width: 1
            height: Theme.paddingLarge
        }

        VerticalScrollDecorator {}
    }
}
