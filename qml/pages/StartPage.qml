// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The documents opened last. Nothing can be opened yet, so the list is always empty.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    allowedOrientations: Orientation.All

    SilicaListView {
        id: documents

        anchors.fill: parent

        PullDownMenu {
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }

            MenuItem {
                text: qsTr("Engine test")
                onClicked: pageStack.push(Qt.resolvedUrl("EngineTestPage.qml"))
            }
        }

        header: PageHeader {
            title: qsTr("Recent documents")
        }

        ViewPlaceholder {
            enabled: documents.count === 0
            text: qsTr("No documents")
            hintText: qsTr("This early version can't open documents yet. Pull down to test the document engine on this phone.")
        }

        VerticalScrollDecorator {}
    }
}
