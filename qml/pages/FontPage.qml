// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A font to choose: those the document uses first, then all the engine has; with a search.
// Goes back when one is chosen.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property string search

    function fill() {
        fonts.clear()
        var wanted = search.trim().toLowerCase()
        var add = function (names, section) {
            for (var i = 0; i < names.length; ++i) {
                if (!wanted || names[i].toLowerCase().indexOf(wanted) >= 0)
                    fonts.append({ name: names[i], section: section })
            }
        }
        add(openDocument.documentFonts, qsTr("In this document"))
        add(openDocument.fonts, qsTr("All fonts"))
    }

    allowedOrientations: Orientation.All
    onSearchChanged: fill()
    Component.onCompleted: fill()

    Connections {
        target: openDocument
        onFontsChanged: page.fill()
    }

    ListModel {
        id: fonts
    }

    // Above the list, which a new search would scroll
    Column {
        id: top

        width: parent.width

        PageHeader {
            title: qsTr("Font")
        }

        SearchField {
            width: parent.width
            placeholderText: qsTr("Search")
            onTextChanged: page.search = text
        }
    }

    SilicaListView {
        id: list

        anchors {
            top: top.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        clip: true
        model: fonts
        currentIndex: -1 // the search field keeps the keyboard
        section.property: "section"
        section.delegate: SectionHeader {
            text: section
        }

        delegate: BackgroundItem {
            width: list.width
            height: Theme.itemSizeSmall
            highlighted: down || model.name === openDocument.format.font
            onClicked: {
                openDocument.setFont(model.name)
                pageStack.pop()
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: model.name
            }
        }

        ViewPlaceholder {
            enabled: fonts.count === 0
            text: qsTr("No fonts found")
        }

        VerticalScrollDecorator {}
    }
}
