// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's first page. Until documents can be picked from the phone it lists the samples.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    readonly property string samplesDir: "/usr/share/harbour-fjordoffice/samples/"

    allowedOrientations: Orientation.All

    ListModel {
        id: samples

        ListElement { file: "sample.docx"; kind: "text" }
        ListElement { file: "long.docx"; kind: "text" }
        ListElement { file: "sample.xlsx"; kind: "spreadsheet" }
        ListElement { file: "sample.pptx"; kind: "presentation" }
        ListElement { file: "sample.pdf"; kind: "pdf" }
    }

    SilicaListView {
        anchors.fill: parent
        model: samples

        PullDownMenu {
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
        }

        header: Column {
            width: parent.width

            PageHeader {
                title: qsTr("Documents")
            }

            SectionHeader {
                text: qsTr("Samples")
            }
        }

        delegate: ListItem {
            id: item

            readonly property var titles: ({
                "sample.docx": qsTr("Text document"),
                "long.docx": qsTr("Long text document"),
                "sample.xlsx": qsTr("Spreadsheet"),
                "sample.pptx": qsTr("Presentation"),
                "sample.pdf": qsTr("PDF")
            })

            contentHeight: Math.max(Theme.itemSizeMedium, texts.height + 2 * Theme.paddingSmall)
            onClicked: pageStack.push(Qt.resolvedUrl("DocumentPage.qml"), { path: samplesDir + file })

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
