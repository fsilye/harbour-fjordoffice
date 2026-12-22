// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What can be done with the open document's file: a copy, a PDF, sharing, a password.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Share 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    // Saved first, then shared
    property bool sharing

    readonly property var mimeTypes: ({
        "docx": "application/vnd.openxmlformats-officedocument.wordprocessingml.document",
        "doc": "application/msword",
        "odt": "application/vnd.oasis.opendocument.text",
        "rtf": "application/rtf",
        "txt": "text/plain",
        "xlsx": "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
        "xls": "application/vnd.ms-excel",
        "ods": "application/vnd.oasis.opendocument.spreadsheet",
        "csv": "text/csv",
        "pptx": "application/vnd.openxmlformats-officedocument.presentationml.presentation",
        "ppt": "application/vnd.ms-powerpoint",
        "odp": "application/vnd.oasis.opendocument.presentation",
        "pdf": "application/pdf",
        "xps": "application/vnd.ms-xpsdocument",
        "djvu": "image/vnd.djvu"
    })

    function share() {
        var suffix = openDocument.filePath.split(".").pop().toLowerCase()
        shareAction.mimeType = mimeTypes[suffix] || "application/octet-stream"
        shareAction.resources = [openDocument.filePath]
        shareAction.trigger()
    }

    allowedOrientations: Orientation.All

    ShareAction {
        id: shareAction

        title: qsTr("Share")
    }

    Connections {
        target: openDocument
        onSaved: {
            if (!page.sharing)
                return
            page.sharing = false
            if (result === DocumentController.Saved)
                page.share()
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width

            PageHeader {
                title: qsTr("File")
                description: openDocument.fileName
            }

            ActionItem {
                visible: openDocument.canEdit
                text: qsTr("Save a copy")
                onClicked: pageStack.push(Qt.resolvedUrl("SaveCopyDialog.qml"))
            }

            ActionItem {
                visible: openDocument.canEdit && !openDocument.pdfEditor
                text: qsTr("Export as PDF")
                onClicked: {
                    openDocument.exportPdf()
                    pageStack.pop()
                }
            }

            ActionItem {
                text: qsTr("Share")
                enabled: !page.sharing
                onClicked: {
                    // As it is now
                    if (openDocument.canEdit && openDocument.modified) {
                        page.sharing = true
                        openDocument.save()
                    } else {
                        page.share()
                    }
                }
            }

            ActionItem {
                visible: openDocument.canSetPassword
                text: openDocument.hasPassword ? qsTr("Change password") : qsTr("Set password")
                onClicked: pageStack.push(Qt.resolvedUrl("PasswordDialog.qml"))
            }

            ActionItem {
                visible: openDocument.canSetPassword && openDocument.hasPassword
                text: qsTr("Remove password")
                onClicked: Remorse.popupAction(page, qsTr("Password removed"), function() { openDocument.setPassword("") })
            }

            ActionItem {
                text: qsTr("Details")
                onClicked: pageStack.push(Qt.resolvedUrl("DetailsPage.qml"))
            }

            ParagraphLabel {
                visible: openDocument.canEdit && openDocument.modified
                text: qsTr("A copy, a PDF and a password take the changes that aren't saved. Sharing saves them first.")
            }
        }

        VerticalScrollDecorator {}
    }
}
