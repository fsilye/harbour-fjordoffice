// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A copy of the open document: a name, a format and a folder.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import FjordOffice 1.0
import "../components"

Dialog {
    id: dialog

    property string folder: openDocument.filePath.substring(0, openDocument.filePath.lastIndexOf("/"))

    // A PDF in the PDF editor stays one
    readonly property var formats: openDocument.pdfEditor ? [{ suffix: "pdf", name: "PDF" }]
        : openDocument.kind === DocumentController.Presentation ? [
            { suffix: "pptx", name: qsTr("PowerPoint presentation (pptx)") },
            { suffix: "odp", name: qsTr("OpenDocument presentation (odp)") },
            { suffix: "pdf", name: "PDF" }
        ] : openDocument.kind === DocumentController.Spreadsheet ? [
            { suffix: "xlsx", name: qsTr("Excel spreadsheet (xlsx)") },
            { suffix: "ods", name: qsTr("OpenDocument spreadsheet (ods)") },
            //: Only the sheet that is shown, without formats
            { suffix: "csv", name: qsTr("Comma-separated values (csv), this sheet") },
            { suffix: "pdf", name: "PDF" }
        ] : [
        { suffix: "docx", name: qsTr("Word document (docx)") },
        { suffix: "odt", name: qsTr("OpenDocument text (odt)") },
        { suffix: "rtf", name: qsTr("Rich text (rtf)") },
        { suffix: "txt", name: qsTr("Plain text (txt)") },
        { suffix: "pdf", name: "PDF" }
    ]

    function baseName(path) {
        var name = path.split("/").pop()
        var dot = name.lastIndexOf(".")
        return dot > 0 ? name.substring(0, dot) : name
    }

    allowedOrientations: Orientation.All
    canAccept: nameField.text.trim().length > 0 && nameField.text.indexOf("/") < 0
    onAccepted: openDocument.saveCopy(folder, nameField.text, formats[formatBox.currentIndex].suffix)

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
                acceptText: qsTr("Save")
                title: qsTr("Save a copy")
            }

            TextField {
                id: nameField

                width: parent.width
                label: qsTr("Name")
                text: dialog.baseName(openDocument.filePath) + " " + qsTr("(copy)")
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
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

            ValueButton {
                label: qsTr("Folder")
                value: dialog.folder.split("/").pop()
                onClicked: pageStack.push(folderPicker)
            }
        }

        VerticalScrollDecorator {}
    }
}
