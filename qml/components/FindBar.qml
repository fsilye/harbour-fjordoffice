// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    FindBar - finds text in a text document, at the top of the page: while viewing too. The match
    is selected; up and down go to the one before and after. While editing it also replaces: the
    selected match, or all of them.

    Properties:
        document (DocumentController)
        selection (TextSelection) - which shows the match
        open (bool)

    Functions:
        show() - opens it, the keyboard in its field
        close() - and the matches are forgotten

    Signals:
        replacedAll(int count)
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: bar

    property QtObject document
    property Item selection
    property bool open

    readonly property var _search: document.search
    readonly property bool _finding: _search.count >= 0 && field.text !== ""
    property bool _replacing // waits for the answer to replace all

    signal replacedAll(int count)

    function show() {
        open = true
        field.forceActiveFocus()
        field.selectAll()
        if (field.text !== "")
            find(true)
    }

    function close() {
        if (!open)
            return
        open = false
        typing.stop()
        field.focus = false
        replacement.focus = false
        document.endFind()
    }

    function find(forward) {
        typing.stop()
        if (field.text === "") {
            document.endFind()
            return
        }
        selection.revealSelection()
        document.find(field.text, matchCase.checked, wholeWords.checked, forward)
    }

    function replace(all) {
        if (field.text === "")
            return
        typing.stop()
        selection.revealSelection()
        _replacing = all
        document.replace(field.text, replacement.text, matchCase.checked, wholeWords.checked, all)
    }

    width: parent.width
    height: open ? column.height : 0
    visible: open
    clip: true

    on_SearchChanged: {
        if (_replacing && _search.replaced >= 0) {
            _replacing = false
            replacedAll(_search.replaced)
        }
    }

    // Replacing is for editing
    Connections {
        target: bar.document
        onEditingChanged: if (bar.open && field.text !== "") bar.find(true)
    }

    PanelBackground {
        anchors.fill: parent
        position: Dock.Top
    }

    // So that taps don't go through to the page
    MouseArea {
        anchors.fill: parent
    }

    // A moment after the last letter
    Timer {
        id: typing

        interval: 300
        onTriggered: bar.find(true)
    }

    Column {
        id: column

        width: parent.width

        Item {
            width: parent.width
            height: Math.max(field.height, Theme.itemSizeSmall)

            SearchField {
                id: field

                anchors {
                    left: parent.left
                    right: count.left
                    verticalCenter: parent.verticalCenter
                }
                canHide: false
                placeholderText: qsTr("Find in the document")
                inputMethodHints: Qt.ImhNoPredictiveText
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: bar.find(true)
                onTextChanged: {
                    if (text === "")
                        bar.find(true)
                    else
                        typing.restart()
                }
            }

            Label {
                id: count

                anchors {
                    right: up.left
                    verticalCenter: parent.verticalCenter
                }
                width: bar._finding || typing.running ? implicitWidth + Theme.paddingSmall : 0
                visible: width > 0
                font.pixelSize: Theme.fontSizeSmall
                color: bar._search.count === 0 ? Theme.errorColor : Theme.secondaryColor
                text: typing.running || !bar._finding ? ""
                      //: How many matches were found: none
                      : bar._search.count === 0 ? qsTr("None")
                      //: Which match is selected, of how many
                      : bar._search.current >= 0 ? qsTr("%1 of %2").arg(bar._search.current + 1).arg(bar._search.count)
                                                 : bar._search.count
            }

            IconButton {
                id: up

                anchors {
                    right: down.left
                    verticalCenter: parent.verticalCenter
                }
                enabled: bar._search.count > 0
                icon.source: "image://theme/icon-m-up"
                onClicked: bar.find(false)
            }

            IconButton {
                id: down

                anchors {
                    right: closer.left
                    verticalCenter: parent.verticalCenter
                }
                enabled: bar._search.count > 0
                icon.source: "image://theme/icon-m-down"
                onClicked: bar.find(true)
            }

            IconButton {
                id: closer

                anchors {
                    right: parent.right
                    rightMargin: Theme.paddingSmall
                    verticalCenter: parent.verticalCenter
                }
                icon.source: "image://theme/icon-m-clear"
                onClicked: bar.close()
            }
        }

        Row {
            width: parent.width

            TextSwitch {
                id: matchCase

                width: parent.width / 2
                text: qsTr("Match case")
                onCheckedChanged: if (bar._finding) bar.find(true)
            }

            TextSwitch {
                id: wholeWords

                width: parent.width / 2
                text: qsTr("Whole words")
                onCheckedChanged: if (bar._finding) bar.find(true)
            }
        }

        Item {
            width: parent.width
            height: visible ? Math.max(replacement.height, Theme.itemSizeSmall) : 0
            visible: bar.document.editing

            TextField {
                id: replacement

                anchors {
                    left: parent.left
                    right: buttons.left
                    verticalCenter: parent.verticalCenter
                }
                label: qsTr("Replace with")
                placeholderText: label
                inputMethodHints: Qt.ImhNoPredictiveText
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: bar.replace(false)
            }

            Row {
                id: buttons

                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                spacing: Theme.paddingMedium

                Button {
                    preferredWidth: Theme.buttonWidthExtraSmall
                    enabled: bar._search.count > 0
                    //: Replaces the selected match
                    text: qsTr("Replace")
                    onClicked: bar.replace(false)
                }

                Button {
                    preferredWidth: Theme.buttonWidthExtraSmall
                    enabled: bar._search.count > 0
                    //: Replaces every match
                    text: qsTr("All")
                    onClicked: bar.replace(true)
                }
            }
        }
    }
}
