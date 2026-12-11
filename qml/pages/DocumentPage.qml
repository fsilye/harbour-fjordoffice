// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// An open document. The pages themselves come in version 0.7; until then its details.
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    property string path
    property int documentId

    readonly property bool ready: openDocument.state === DocumentController.Ready
    readonly property bool failed: openDocument.state === DocumentController.Failed

    function seconds(ms) {
        return qsTr("%1 s").arg(Number(ms / 1000).toLocaleString(Qt.locale(), "f", 1))
    }

    allowedOrientations: Orientation.All

    Component.onCompleted: documentId = openDocument.open(path)
    Component.onDestruction: openDocument.close(documentId)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: openDocument.fileName
            }

            Column {
                width: parent.width
                visible: page.ready

                DetailItem {
                    label: openDocument.kind === DocumentController.Spreadsheet ? qsTr("Sheets")
                         : openDocument.kind === DocumentController.Presentation ? qsTr("Slides")
                         : qsTr("Pages")
                    value: openDocument.layoutPending ? qsTr("%1, counting…").arg(openDocument.pageCount)
                                                      : openDocument.pageCount
                }

                DetailItem {
                    label: openDocument.kind === DocumentController.Presentation ? qsTr("Slide size") : qsTr("Page size")
                    visible: openDocument.kind !== DocumentController.Spreadsheet
                    value: qsTr("%1 × %2 mm").arg(Math.round(openDocument.pageSize.width))
                                             .arg(Math.round(openDocument.pageSize.height))
                }

                DetailItem {
                    label: qsTr("Opened in")
                    value: page.seconds(openDocument.openingTime)
                }

                DetailItem {
                    label: qsTr("All pages after")
                    visible: openDocument.layoutTime > openDocument.openingTime
                    value: page.seconds(openDocument.layoutTime)
                }
            }

            ParagraphLabel {
                visible: page.ready
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("The document is open. This version can't show its pages yet.")
            }
        }

        ViewPlaceholder {
            enabled: page.failed
            text: openDocument.error === DocumentController.NeedsPassword ? qsTr("The document needs a password")
                                                                      : qsTr("Can't open the document")
        }

        VerticalScrollDecorator {}
    }

    BusyLabel {
        running: openDocument.state === DocumentController.Starting || openDocument.state === DocumentController.Opening
        text: openDocument.state === DocumentController.Starting ? qsTr("Starting") : qsTr("Opening document")
    }
}
