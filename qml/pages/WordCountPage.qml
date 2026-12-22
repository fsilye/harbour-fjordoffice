// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// How many words, characters, paragraphs and pages the open text document has: counted now.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var counts: null

    allowedOrientations: Orientation.All
    Component.onCompleted: openDocument.countWords()

    Connections {
        target: openDocument
        onWordsCounted: page.counts = counts
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        Column {
            id: column

            width: parent.width

            PageHeader {
                title: qsTr("Word count")
                description: openDocument.fileName
            }

            DetailItem {
                visible: !!page.counts
                label: qsTr("Words")
                value: page.counts ? Number(page.counts.words).toLocaleString(Qt.locale(), "f", 0) : ""
            }
            DetailItem {
                visible: !!page.counts
                label: qsTr("Characters without spaces")
                value: page.counts ? Number(page.counts.symbols).toLocaleString(Qt.locale(), "f", 0) : ""
            }
            DetailItem {
                visible: !!page.counts
                label: qsTr("Characters with spaces")
                value: page.counts ? Number(page.counts.symbolsWithSpaces).toLocaleString(Qt.locale(), "f", 0) : ""
            }
            DetailItem {
                visible: !!page.counts
                label: qsTr("Paragraphs")
                value: page.counts ? Number(page.counts.paragraphs).toLocaleString(Qt.locale(), "f", 0) : ""
            }
            // Not the screen's pages of the mobile view
            DetailItem {
                visible: !!page.counts && page.counts.pages >= 0
                label: qsTr("Pages")
                value: page.counts ? Number(page.counts.pages).toLocaleString(Qt.locale(), "f", 0) : ""
            }
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: !page.counts
    }
}
