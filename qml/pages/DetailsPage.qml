// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// About the open document.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width

            PageHeader {
                title: qsTr("Details")
                description: openDocument.fileName
            }

            DocumentDetails {
                width: parent.width
            }
        }

        VerticalScrollDecorator {}
    }
}
