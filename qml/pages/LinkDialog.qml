// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A link in a document that leads out of it: shows where to before another app opens it.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Dialog {
    property string address

    allowedOrientations: Orientation.All
    onAccepted: Qt.openUrlExternally(address)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width
            spacing: Theme.paddingLarge

            DialogHeader {
                acceptText: qsTr("Open")
                title: qsTr("Open this link?")
            }

            ParagraphLabel {
                text: address
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                color: Theme.highlightColor
            }
        }

        VerticalScrollDecorator {}
    }
}
