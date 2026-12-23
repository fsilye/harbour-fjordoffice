// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    CellBar - while a spreadsheet is edited: the active cell's name and what it holds, to change.
    Enter puts it into the cell and goes to the one below. Beside it the functions for a formula,
    undo, and emptying the selected cells.

    Properties:
        document (DocumentController) - the open spreadsheet
        typing (bool) - the keyboard writes in it
        formula (bool) - a formula is being written: tapped cells go into it, not selected

    Signals:
        functionsWanted() - to choose a function, which insertFunction() then puts in
        moved() - another cell is active because of it

    Functions:
        commit() - what was written goes into the cell, if anything was
        insertReference(string reference) - a cell or range ("B3", "B3:B7") at the cursor, in place
            of the one put in just before, if the cursor is still after it
        insertFunction(string name) - "NAME(" at the cursor
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Rectangle {
    id: bar

    property QtObject document
    readonly property bool typing: field.activeFocus
    readonly property bool formula: typing && field.text.charAt(0) === "="

    // What the cell held when it was shown, to tell whether anything was written
    property string _name
    property string _original
    // The reference put in last, and where
    property string _reference
    property int _referenceStart: -1
    property bool _focusLater

    signal functionsWanted()
    signal moved()

    function commit() {
        if (field.text !== _original && document.cells.name === _name) {
            document.setCellText(field.text)
            _original = field.text
        }
    }

    function insertReference(reference) {
        var text = field.text
        var at = field.cursorPosition
        var start = at
        if (_referenceStart >= 0 && _referenceStart + _reference.length === at
                && text.substring(_referenceStart, at) === _reference)
            start = _referenceStart
        field.text = text.substring(0, start) + reference + text.substring(at)
        field.cursorPosition = start + reference.length
        _reference = reference
        _referenceStart = start
    }

    function insertFunction(name) {
        var text = field.text
        var at = field.cursorPosition
        // A formula starts with =
        var start = text.length === 0 ? "=" : ""
        field.text = start + text.substring(0, at) + name + "(" + text.substring(at)
        field.cursorPosition = start.length + at + name.length + 1
        _referenceStart = -1
        // Once the functions' page has gone
        _focusLater = true
    }

    function _show() {
        var cells = document.cells
        // What is being written stays, while its cell is active
        if (cells.name === _name && field.text !== _original)
            return
        _name = cells.name || ""
        _original = cells.text || ""
        field.text = _original
        _referenceStart = -1
    }

    function _enter() {
        var cells = document.cells
        commit()
        document.selectCells(cells.col, cells.row + 1, cells.col, cells.row + 1)
        moved()
    }

    height: Theme.itemSizeMedium
    color: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

    Connections {
        target: bar.document
        onSelectionChanged: bar._show()
    }
    Connections {
        target: pageStack
        onBusyChanged: {
            if (!pageStack.busy && bar._focusLater) {
                bar._focusLater = false
                field.forceActiveFocus()
            }
        }
    }
    Component.onCompleted: _show()

    Label {
        id: name

        anchors {
            left: parent.left
            leftMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        width: Theme.itemSizeMedium
        truncationMode: TruncationMode.Fade
        color: Theme.highlightColor
        font.pixelSize: Theme.fontSizeSmall
        text: bar.document.cells.name || ""
    }

    TextField {
        id: field

        anchors {
            left: name.right
            right: buttons.left
            verticalCenter: parent.verticalCenter
        }
        textLeftMargin: 0
        textRightMargin: 0
        labelVisible: false
        //: In a spreadsheet's cell bar, for an empty cell
        placeholderText: qsTr("Value or =formula")
        inputMethodHints: Qt.ImhNoAutoUppercase
        EnterKey.iconSource: "image://theme/icon-m-enter-next"
        EnterKey.onClicked: bar._enter()
        onTextChanged: if (_referenceGone()) bar._referenceStart = -1

        function _referenceGone() {
            return bar._referenceStart >= 0
                    && text.substring(bar._referenceStart, bar._referenceStart + bar._reference.length) !== bar._reference
        }
    }

    Row {
        id: buttons

        anchors {
            right: parent.right
            verticalCenter: parent.verticalCenter
        }

        BackgroundItem {
            width: Theme.itemSizeSmall
            height: bar.height
            onClicked: bar.functionsWanted()

            Label {
                anchors.centerIn: parent
                font.italic: true
                font.pixelSize: Theme.fontSizeMedium
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: "fx" // the functions, as in Excel: the same in every language
            }
        }

        BackgroundItem {
            width: Theme.itemSizeSmall
            height: bar.height
            enabled: bar.document.canUndo
            onClicked: bar.document.undo()

            Icon {
                anchors.centerIn: parent
                width: Theme.iconSizeSmall
                height: width
                sourceSize: Qt.size(width, height)
                source: Qt.resolvedUrl("../icons/undo.png")
                color: !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                       : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
        }

        BackgroundItem {
            width: Theme.itemSizeSmall
            height: bar.height
            onClicked: {
                bar.document.clearCells()
                field.text = ""
                bar._original = ""
            }

            Icon {
                anchors.centerIn: parent
                source: "image://theme/icon-m-clear"
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
        }
    }
}
