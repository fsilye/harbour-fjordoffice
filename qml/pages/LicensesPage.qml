// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The licence texts installed with the app (tools/make-payload.sh), by topic.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Qt.labs.folderlistmodel 2.1

Page {
    id: page

    readonly property var titles: ({
        "LICENSE": qsTr("FjordOffice: GNU AGPL 3.0"),
        "NOTICE": qsTr("What FjordOffice consists of"),
        "core.txt": qsTr("ONLYOFFICE and Euro-Office: license with additional terms"),
        "core-modifications.txt": qsTr("Euro-Office: changes to ONLYOFFICE"),
        "core-third-party.md": qsTr("Libraries in the document engine"),
        "sdkjs-third-party.md": qsTr("Libraries in the editors"),
        "document-templates.txt": qsTr("Sample documents"),
        "hunspell.txt": "Hunspell",
        "libatomic.txt": "libatomic",
        "v8-parts.txt": qsTr("Libraries in V8"),
        "icon.txt": qsTr("App icon: Material Symbols by Google"),
        "ribbon-icons.txt": qsTr("Ribbon icons by Ascensio System SIA"),
        "font-caladea.txt": "Caladea",
        "font-crosextra.txt": "Carlito",
        "font-liberation.txt": "Liberation",
        "font-openoffice.txt": "OpenSymbol",
        "font-opensans.txt": "Open Sans"
    })

    // The folder shown: the main one, or a folder of third-party licences
    property string folder: Qt.resolvedUrl("../../licenses")
    property string title: qsTr("Licenses")

    allowedOrientations: Orientation.All

    FolderListModel {
        id: files

        folder: page.folder
        nameFilters: ["LICENSE", "NOTICE", "*.txt", "*.md"]
        sortField: FolderListModel.Name
    }

    SilicaListView {
        anchors.fill: parent
        model: files

        header: PageHeader {
            title: page.title
        }

        delegate: ListItem {
            id: item

            // Folders have their library's name; LicenseRef- only says it has no standard name
            readonly property string name: page.titles[fileName]
                    || (fileName === "core-third-party" ? qsTr("Libraries in the document engine: license texts")
                        : fileName === "sdkjs-third-party" ? qsTr("Libraries in the editors: license texts")
                        : fileName.replace("LicenseRef-", "").replace(/\.txt$/, ""))

            contentHeight: Math.max(Theme.itemSizeSmall, label.height + 2 * Theme.paddingMedium)
            onClicked: {
                if (fileIsDir)
                    pageStack.push(Qt.resolvedUrl("LicensesPage.qml"), { folder: page.folder + "/" + fileName, title: name })
                else
                    pageStack.push(Qt.resolvedUrl("LicenseTextPage.qml"), { file: page.folder + "/" + fileName, title: name })
            }

            Label {
                id: label

                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                wrapMode: Text.Wrap
                text: item.name
                color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
        }

        VerticalScrollDecorator {}
    }
}
