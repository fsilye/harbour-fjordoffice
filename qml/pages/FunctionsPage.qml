// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A spreadsheet's functions, to put into a formula: the usual ones first, then all of them, or
// those with the letters searched for.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    readonly property var common: ["SUM", "AVERAGE", "COUNT", "MIN", "MAX", "IF", "ROUND", "TODAY"]

    // As a ListModel: sections need roles
    function _fill() {
        var all = openDocument.functions
        var wanted = search.text.trim().toUpperCase()
        var i
        names.clear()
        if (wanted.length === 0) {
            for (i = 0; i < common.length; ++i)
                if (all.indexOf(common[i]) >= 0)
                    names.append({ name: common[i], section: qsTr("Most used") })
            for (i = 0; i < all.length; ++i)
                names.append({ name: all[i], section: qsTr("All functions") })
            return
        }
        // Those that start with it first
        for (i = 0; i < all.length; ++i)
            if (all[i].indexOf(wanted) === 0)
                names.append({ name: all[i], section: "" })
        for (i = 0; i < all.length; ++i)
            if (all[i].indexOf(wanted) > 0)
                names.append({ name: all[i], section: "" })
    }

    ListModel { id: names }

    Connections {
        target: openDocument
        onFunctionsChanged: page._fill()
    }
    Component.onCompleted: _fill()

    signal chosen(string name)

    allowedOrientations: Orientation.All

    Column {
        id: header

        width: parent.width

        PageHeader {
            title: qsTr("Functions")
            description: openDocument.fileName
        }

        SearchField {
            id: search

            width: parent.width
            placeholderText: qsTr("Search")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            EnterKey.enabled: names.count > 0
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: {
                page.chosen(names.get(0).name)
                pageStack.pop()
            }
            onTextChanged: page._fill()
        }
    }

    SilicaListView {
        id: list

        anchors {
            top: header.bottom
            bottom: parent.bottom
        }
        width: parent.width
        clip: true
        model: names
        section.property: "section"
        section.delegate: SectionHeader { text: section }

        delegate: BackgroundItem {
            width: list.width
            onClicked: {
                page.chosen(model.name)
                pageStack.pop()
            }

            Label {
                anchors {
                    left: parent.left
                    right: parent.right
                    leftMargin: Theme.horizontalPageMargin
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: model.name
            }
        }

        ViewPlaceholder {
            enabled: list.count === 0
            text: openDocument.functions.length === 0 ? qsTr("Loading") : qsTr("No function has those letters")
        }

        VerticalScrollDecorator {}
    }
}
