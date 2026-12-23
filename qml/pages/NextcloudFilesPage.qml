// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The user's files in Nextcloud (nextcloudFiles). Tapping a folder opens it, the first row leads
// back up, and a document is fetched and opened: for editing where Nextcloud allows changes, saved
// back there (nextcloudSync), else read-only. Files FjordOffice can't open are faded.
// The page opens in the folder used last. Partly from FjordTalk (the same author).
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    readonly property bool atTop: nextcloudFiles.path === "/"
    readonly property string folderName: nextcloudFiles.path.split("/").pop()
    readonly property bool fetching: nextcloudFiles.fetching.length > 0

    allowedOrientations: Orientation.All
    Component.onCompleted: nextcloudFiles.reload()
    Component.onDestruction: nextcloudFiles.cancelFetch()

    Connections {
        target: nextcloudFiles
        onFetched: {
            if (page.status === PageStatus.Active)
                pageStack.push(Qt.resolvedUrl("DocumentPage.qml"),
                               { path: file, listed: false, readOnly: !nextcloudSync.writable(file) })
        }
    }

    SilicaListView {
        id: listView

        anchors.fill: parent
        model: nextcloudFiles

        PullDownMenu {
            busy: nextcloudFiles.busy

            MenuItem {
                text: qsTr("Refresh")
                onClicked: nextcloudFiles.reload()
            }
        }

        header: Column {
            width: listView.width

            PageHeader {
                title: page.atTop ? qsTr("Nextcloud") : page.folderName
                description: page.atTop ? nextcloud.host : nextcloudFiles.path
            }

            NextcloudError {}

            Item {
                width: parent.width
                height: fetchBar.height + cancelButton.height + Theme.paddingLarge
                visible: page.fetching

                ProgressBar {
                    id: fetchBar

                    width: parent.width
                    label: qsTr("Fetching %1").arg(nextcloudFiles.fetching)
                    indeterminate: nextcloudFiles.progress < 0
                    value: Math.max(0, nextcloudFiles.progress)
                }

                Button {
                    id: cancelButton

                    anchors {
                        top: fetchBar.bottom
                        horizontalCenter: parent.horizontalCenter
                    }
                    text: qsTr("Cancel")
                    onClicked: nextcloudFiles.cancelFetch()
                }
            }

            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeSmall
                visible: !page.atTop
                enabled: !page.fetching
                onClicked: nextcloudFiles.openParent()

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Up one folder")
                    truncationMode: TruncationMode.Fade
                    color: Theme.highlightColor
                }
            }
        }

        delegate: DocumentItem {
            readonly property bool opens: model.folder || model.kind.length > 0

            width: ListView.view.width
            kind: model.kind
            title: model.name
            description: model.folder ? Format.formatDate(model.modified, Formatter.TimepointRelative)
                                      : Format.formatFileSize(model.size) + " · "
                                        + Format.formatDate(model.modified, Formatter.TimepointRelative)
            faded: !opens
            enabled: opens && !page.fetching
            onClicked: {
                if (model.folder)
                    nextcloudFiles.open(model.path)
                else
                    nextcloudFiles.fetch(model.path)
            }
        }

        ViewPlaceholder {
            enabled: listView.count === 0 && !nextcloudFiles.busy && nextcloud.loggedIn
                     && nextcloudFiles.error === 0
            text: qsTr("The folder is empty")
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: nextcloudFiles.busy
    }
}
