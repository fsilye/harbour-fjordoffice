// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's first page. Until it lists the phone's documents (version 0.9) it has the samples, and
// a picker for other files.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

Page {
    id: page

    readonly property string samplesDir: "/usr/share/harbour-fjordoffice/samples/"

    property string pickedFile

    function openFile(path) {
        pageStack.push(Qt.resolvedUrl("DocumentPage.qml"), { path: path })
    }

    allowedOrientations: Orientation.All
    // The picker has to be gone first
    onStatusChanged: {
        if (status === PageStatus.Active && pickedFile.length > 0) {
            var path = pickedFile
            pickedFile = ""
            openFile(path)
        }
    }

    Component {
        id: filePicker

        FilePickerPage {
            nameFilters: openDocument.namePatterns
            onSelectedContentPropertiesChanged: page.pickedFile = selectedContentProperties.filePath
        }
    }

    ListModel {
        id: samples

        ListElement { file: "sample.docx"; kind: "text"; difficult: false }
        ListElement { file: "long.docx"; kind: "text"; difficult: false }
        ListElement { file: "sample.xlsx"; kind: "spreadsheet"; difficult: false }
        ListElement { file: "sample.pptx"; kind: "presentation"; difficult: false }
        ListElement { file: "sample.pdf"; kind: "pdf"; difficult: false }
        ListElement { file: "damaged.docx"; kind: "text"; difficult: true }
        ListElement { file: "password.docx"; kind: "text"; difficult: true }
        ListElement { file: "endless.ods"; kind: "spreadsheet"; difficult: true }
        ListElement { file: "memory.odt"; kind: "text"; difficult: true }
    }

    SilicaListView {
        anchors.fill: parent
        model: samples

        PullDownMenu {
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }

            MenuItem {
                text: qsTr("Open document")
                onClicked: pageStack.push(filePicker)
            }
        }

        header: Column {
            width: parent.width

            PageHeader {
                title: qsTr("Documents")
            }

            ParagraphLabel {
                visible: openDocument.crashedFile.length > 0
                text: qsTr("FjordOffice stopped unexpectedly the last time, while opening %1. The file may be damaged.")
                      .arg(openDocument.crashedFile.split("/").pop())
            }
        }

        section {
            property: "difficult"
            delegate: SectionHeader {
                text: section === "true" ? qsTr("Difficult files") : qsTr("Samples")
            }
        }

        delegate: ListItem {
            id: item

            readonly property var titles: ({
                "sample.docx": qsTr("Text document"),
                "long.docx": qsTr("Long text document"),
                "sample.xlsx": qsTr("Spreadsheet"),
                "sample.pptx": qsTr("Presentation"),
                "sample.pdf": qsTr("PDF"),
                "damaged.docx": qsTr("Damaged document"),
                "password.docx": qsTr("Document with a password"),
                "endless.ods": qsTr("Spreadsheet that never finishes opening"),
                "memory.odt": qsTr("Document that fills the memory")
            })

            contentHeight: Math.max(Theme.itemSizeMedium, texts.height + 2 * Theme.paddingSmall)
            onClicked: page.openFile(samplesDir + file)

            DocumentIcon {
                id: icon

                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                kind: model.kind
                highlighted: item.highlighted
            }

            Column {
                id: texts

                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    text: item.titles[file]
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }

                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    text: file
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
