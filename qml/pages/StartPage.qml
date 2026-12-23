// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's first page: the documents opened last, and a picker for others.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    property string pickedFile
    property bool pickedNew

    function openFile(path, startEditing) {
        pageStack.push(Qt.resolvedUrl("DocumentPage.qml"), { path: path, startEditing: !!startEditing })
    }

    objectName: "startPage"
    allowedOrientations: Orientation.All
    onStatusChanged: {
        if (status === PageStatus.Activating)
            recentFiles.refresh()
        // The picker has to be gone first
        if (status === PageStatus.Active && pickedFile.length > 0) {
            var path = pickedFile
            pickedFile = ""
            openFile(path, pickedNew)
            pickedNew = false
        }
    }

    // Back from the file manager, perhaps
    Connections {
        target: Qt.application
        onActiveChanged: if (Qt.application.active) recentFiles.refresh()
    }

    Component {
        id: filePicker

        FilePickerPage {
            nameFilters: openDocument.namePatterns
            onSelectedContentPropertiesChanged: page.pickedFile = selectedContentProperties.filePath
        }
    }

    SilicaListView {
        id: list

        anchors.fill: parent
        model: recentFiles

        PullDownMenu {
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }

            MenuItem {
                text: qsTr("Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }

            MenuItem {
                text: qsTr("Samples")
                onClicked: pageStack.push(Qt.resolvedUrl("SamplesPage.qml"))
            }

            MenuItem {
                visible: recentFiles.count > 0
                text: qsTr("Clear list")
                onClicked: Remorse.popupAction(page, qsTr("List cleared"), function() { recentFiles.clear() })
            }

            MenuItem {
                text: qsTr("New document")
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("NewDocumentDialog.qml"))
                    dialog.accepted.connect(function() {
                        if (dialog.path.length === 0) {
                            Notices.show(qsTr("Can't make the document there"), Notice.Long)
                            return
                        }
                        page.pickedNew = true
                        page.pickedFile = dialog.path
                    })
                }
            }

            MenuItem {
                visible: nextcloud.loggedIn
                text: qsTr("Open from Nextcloud")
                onClicked: pageStack.push(Qt.resolvedUrl("NextcloudFilesPage.qml"))
            }

            MenuItem {
                text: qsTr("Open document")
                onClicked: pageStack.push(filePicker)
            }
        }

        header: Column {
            width: parent.width

            PageHeader {
                title: qsTr("Recent documents")
            }

            ParagraphLabel {
                visible: openDocument.recoveredFiles.length > 0
                text: qsTr("Unsaved changes were kept: %1. Open the document to get them back.")
                      .arg(openDocument.recoveredFiles.map(function(path) { return path.split("/").pop() }).join(", "))
            }

            ParagraphLabel {
                visible: openDocument.crashedFile.length > 0
                text: qsTr("FjordOffice stopped unexpectedly the last time, while opening %1. The file may be damaged.")
                      .arg(openDocument.crashedFile.split("/").pop())
            }

            // Documents from Nextcloud with changes that aren't there yet (stage 29)
            SectionHeader {
                visible: nextcloudSync.waiting.length > 0
                text: qsTr("Not in Nextcloud yet")
            }

            NextcloudState { id: nextcloudState }

            Repeater {
                model: nextcloudSync.waiting

                DocumentItem {
                    width: parent.width
                    kind: nextcloudFiles.kindOf(modelData)
                    title: modelData.split("/").pop()
                    description: nextcloudState.text(modelData) || qsTr("Unsaved changes")
                    onClicked: pageStack.push(Qt.resolvedUrl("DocumentPage.qml"),
                                              { path: modelData, listed: false, readOnly: !nextcloudSync.writable(modelData) })
                }
            }
        }

        delegate: DocumentItem {
            id: item

            kind: model.kind
            title: model.name
            description: (model.missing ? qsTr("Not found") : Format.formatDate(model.opened, Formatter.TimepointRelative))
                         + " · " + model.folder
            faded: model.missing
            onClicked: page.openFile(model.path)
            ListView.onRemove: animateRemoval(item)

            menu: Component {
                ContextMenu {
                    MenuItem {
                        text: qsTr("Remove from list")
                        onClicked: recentFiles.remove(model.path)
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: recentFiles.count === 0
            text: qsTr("No recent documents")
            hintText: qsTr("Pull down to open a document")
        }

        VerticalScrollDecorator {}
    }
}
