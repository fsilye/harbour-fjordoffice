// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// An empty text document: its name and folder. path is the new file, once accepted.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

Dialog {
    id: dialog

    property string folder: StandardPaths.documents
    property string path

    allowedOrientations: Orientation.All
    canAccept: nameField.text.trim().length > 0 && nameField.text.indexOf("/") < 0
    onAccepted: path = openDocument.newDocument(folder, nameField.text)

    Component {
        id: folderPicker

        FolderPickerDialog {
            title: qsTr("Folder")
            path: dialog.folder
            onAccepted: dialog.folder = selectedPath
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                acceptText: qsTr("Create")
                title: qsTr("New document")
            }

            TextField {
                id: nameField

                width: parent.width
                label: qsTr("Name")
                text: qsTr("Document")
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: if (dialog.canAccept) dialog.accept()
            }

            ValueButton {
                label: qsTr("Folder")
                value: dialog.folder.split("/").pop()
                onClicked: pageStack.push(folderPicker)
            }

            ParagraphLabel {
                text: qsTr("An empty text document (docx).")
            }
        }

        VerticalScrollDecorator {}
    }
}
