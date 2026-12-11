// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Where to go in the open document: to a page by its number, or to an entry of its contents list.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    // Where the document is now, as DocumentView.placeAt().y
    property real place
    readonly property var contents: openDocument.contents

    // The entry this place belongs to, or -1
    readonly property int current: {
        var found = -1
        for (var i = 0; i < contents.length; ++i) {
            // What is at the top of the screen may be just above the title
            if (contents[i].place <= place + 0.1 && (found < 0 || contents[i].place >= contents[found].place))
                found = i
        }
        return found
    }

    signal chosen(real place)

    function choose(place) {
        Qt.inputMethod.hide()
        chosen(place)
        pageStack.pop()
    }

    allowedOrientations: Orientation.All

    // Stays in place, so that the number is at hand in a long list too
    Column {
        id: header

        width: parent.width

        PageHeader {
            title: page.contents.length > 0 ? qsTr("Contents") : qsTr("Go to page")
            description: openDocument.fileName
        }

        TextField {
            width: parent.width
            label: qsTr("Page, 1 to %1").arg(openDocument.pageCount)
            placeholderText: label
            text: Math.floor(page.place) + 1
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1; top: openDocument.pageCount }
            EnterKey.enabled: acceptableInput && text.length > 0
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: page.choose(parseInt(text, 10) - 1)
            onActiveFocusChanged: if (activeFocus) selectAll()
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
        model: page.contents
        Component.onCompleted: if (page.current > 3) positionViewAtIndex(page.current, ListView.Center)

        delegate: BackgroundItem {
            readonly property bool here: index === page.current

            width: list.width
            height: Math.max(Theme.itemSizeSmall, title.height + 2 * Theme.paddingMedium)
            highlighted: down || here
            highlightedColor: down ? Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity) : "transparent"
            onClicked: page.choose(modelData.place)

            Label {
                id: title

                anchors {
                    left: parent.left
                    leftMargin: Theme.horizontalPageMargin + Theme.paddingLarge * Math.min(modelData.level - 1, 5)
                    right: pageNumber.left
                    rightMargin: Theme.paddingMedium
                    verticalCenter: parent.verticalCenter
                }
                text: modelData.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                font.pixelSize: modelData.level > 1 ? Theme.fontSizeSmall : Theme.fontSizeMedium
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
            }

            Label {
                id: pageNumber

                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: modelData.page
                font.pixelSize: Theme.fontSizeSmall
                color: parent.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
            }
        }

        VerticalScrollDecorator {}
    }
}
