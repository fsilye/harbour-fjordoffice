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
    readonly property bool busy: openDocument.state === DocumentController.Starting
                                 || openDocument.state === DocumentController.Opening

    function seconds(ms) {
        return qsTr("%1 s").arg(Number(ms / 1000).toLocaleString(Qt.locale(), "f", 1))
    }

    function errorText(error) {
        switch (error) {
        case DocumentController.EngineFailed: return qsTr("The document engine doesn't start")
        case DocumentController.NotFound: return qsTr("The file is gone")
        case DocumentController.NoAccess: return qsTr("No access to the file")
        case DocumentController.Empty: return qsTr("The file is empty")
        case DocumentController.NoSpace: return qsTr("Not enough space on the phone")
        case DocumentController.NeedsPassword: return qsTr("The document needs a password")
        case DocumentController.Protected: return qsTr("The document is protected")
        case DocumentController.Unsupported: return qsTr("Can't open this kind of file")
        case DocumentController.TooLarge: return qsTr("The document needs too much memory")
        default: return qsTr("Can't open the document")
        }
    }

    function errorHint(error) {
        switch (error) {
        case DocumentController.EngineFailed: return qsTr("Try to install FjordOffice again.")
        case DocumentController.NotFound: return qsTr("It may have been moved, renamed or deleted.")
        case DocumentController.NoAccess: return qsTr("FjordOffice can open files in Documents and Downloads, and on memory cards.")
        case DocumentController.Empty: return qsTr("There is nothing to open.")
        case DocumentController.NoSpace: return qsTr("Delete something you don't need, and try again.")
        case DocumentController.NeedsPassword: return qsTr("This version can't open it yet.")
        case DocumentController.Protected: return qsTr("FjordOffice doesn't know this kind of protection.")
        case DocumentController.Unsupported: return qsTr("FjordOffice opens text documents, spreadsheets, presentations and PDFs.")
        case DocumentController.TooLarge: return qsTr("It is very large, or damaged.")
        default: return qsTr("It is damaged, or isn't the kind of file its name says.")
        }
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
            text: page.errorText(openDocument.error)
            hintText: page.errorHint(openDocument.error)
        }

        VerticalScrollDecorator {}
    }

    BusyLabel {
        running: page.busy
        text: openDocument.state === DocumentController.Starting ? qsTr("Starting") : qsTr("Opening document")
    }

    // Only for what takes long
    Timer {
        id: slow

        property bool passed

        interval: 2000
        running: page.busy
        onTriggered: passed = true
    }

    Button {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.itemSizeMedium
        }
        enabled: page.busy && slow.passed
        opacity: enabled ? 1.0 : 0.0
        text: qsTr("Cancel")
        onClicked: pageStack.pop()

        Behavior on opacity { FadeAnimator {} }
    }
}
