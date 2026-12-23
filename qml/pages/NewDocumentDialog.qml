// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// An empty text document, presentation or spreadsheet: its name, folder and format. path is the new file, once accepted.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

Dialog {
    id: dialog

    property string folder: StandardPaths.documents
    property string path
    readonly property var formats: [
        { suffix: "docx", name: qsTr("Word document (docx)") },
        { suffix: "odt", name: qsTr("OpenDocument text (odt)") },
        { suffix: "pptx", name: qsTr("PowerPoint presentation (pptx)") },
        { suffix: "xlsx", name: qsTr("Excel spreadsheet (xlsx)") }
    ]
    readonly property string _suffix: formats[formatBox.currentIndex].suffix

    allowedOrientations: Orientation.All
    canAccept: nameField.text.trim().length > 0 && nameField.text.indexOf("/") < 0
    onAccepted: path = openDocument.newDocument(folder, nameField.text, formats[formatBox.currentIndex].suffix)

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
                text: dialog._suffix === "pptx" ? qsTr("Presentation")
                      : dialog._suffix === "xlsx" ? qsTr("Spreadsheet") : qsTr("Document")
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: if (dialog.canAccept) dialog.accept()
            }

            ValueButton {
                label: qsTr("Folder")
                value: dialog.folder.split("/").pop()
                onClicked: pageStack.push(folderPicker)
            }

            ComboBox {
                id: formatBox

                label: qsTr("Format")
                menu: ContextMenu {
                    Repeater {
                        model: dialog.formats

                        MenuItem { text: modelData.name }
                    }
                }
            }

            ParagraphLabel {
                text: dialog._suffix === "pptx" ? qsTr("An empty presentation, with wide slides.")
                      : dialog._suffix === "xlsx" ? qsTr("An empty spreadsheet with one sheet.")
                      : qsTr("An empty text document, A4.")
            }
        }

        VerticalScrollDecorator {}
    }
}
