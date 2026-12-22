// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    TextSelection - the selected text of a DocumentView, with a handle at each end to move it, and
    the cursor while editing. Lay it over the view, as large and in the same place, inside the
    Flickable. A finger held down selects words: DocumentZoom's held(), holdMoved() and holdEnded()
    go to begin(), drag() and end(). Moving a finger to the screen's top or bottom edge scrolls on.
    A selected picture has a frame: a finger moves it, or at the handle on its corner makes it larger
    or smaller. Its new place shows while the finger moves, and the engine has it when it lets go.

    Properties:
        document (DocumentController), view (DocumentView), flickable (Flickable)
        color, handleColor, cursorColor
        handleSize (real) - the handle's diameter; touchSize (real) - where it can be grabbed
        dragging (bool) - a handle or a held finger moves the selection
        typing (bool) - the keyboard writes in the document
        keepsPlace (bool) - what is typed or selected stays in sight when the view gets smaller; as while
            typing

    Functions:
        reveal() - scrolls to the cursor once it has moved: after pasting
        revealSelection() - scrolls to the selection once it has moved, if it isn't in sight: a match found
        startTyping(), stopTyping() - take the keyboard's text, and show the keyboard; or not. Ends
            with editing
        finishWord() - before the cursor is put elsewhere: the word the keyboard composes is done

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6
import FjordOffice 1.0

Item {
    id: root

    property QtObject document
    property Item view
    property Flickable flickable
    property color color: Qt.rgba(0, 0, 1, 0.3)
    property color handleColor: "blue"
    property color cursorColor: "black"
    property real handleSize: 32
    property real touchSize: 80
    property bool keepsPlace

    readonly property bool dragging: _holding || _handle >= 0 || picture.moving
    readonly property bool typing: input.activeFocus

    property bool _holding
    property point _from // where the finger was held down, as view.placeAt()
    property int _handle: -1 // 0 the start's, 1 the end's
    property point _fixed // the other end, as view.placeAt()
    property point _finger // in the Flickable
    property point _offset // from the finger to the line it moves, in the Flickable
    property bool _revealing // for a moment: the page may grow, and the cursor go to a new one
    property bool _revealingSelection

    function begin(place) {
        input.finishWord()
        _from = place
        _holding = true
        _offset = Qt.point(0, 0)
        document.selectWords(place, place)
    }

    function drag(x, y) {
        _finger = Qt.point(x, y)
        _follow()
    }

    function end() {
        _holding = false
        scroller.direction = 0
    }

    function reveal() {
        _revealingSelection = false
        _revealing = true
        revealing.restart()
    }

    function revealSelection() {
        _revealing = true
        _revealingSelection = true
        revealing.restart()
    }

    function startTyping() {
        input.forceActiveFocus()
        Qt.inputMethod.show()
    }

    function stopTyping() {
        input.finishWord()
        input.focus = false
        Qt.inputMethod.hide()
    }

    function finishWord() {
        input.finishWord()
    }

    function _placeAt(point) {
        return view.placeAt(Math.max(0, Math.min(point.x, view.width - 1)), Math.max(0, Math.min(point.y, view.height - 1)))
    }

    // The middle of the line where the selection starts or ends, in the view
    function _middle(start) {
        var top = start ? marks.startTop : marks.endTop
        var bottom = start ? marks.startBottom : marks.endBottom
        return Qt.point((top.x + bottom.x) / 2, (top.y + bottom.y) / 2)
    }

    function _follow() {
        var at = mapFromItem(flickable, _finger.x + _offset.x, _finger.y + _offset.y)
        var place = _placeAt(at)
        if (_holding)
            document.selectWords(_from, place)
        else if (_handle >= 0)
            document.select(_fixed, place)
        var edge = touchSize
        scroller.direction = _finger.y < edge ? -1 : _finger.y > flickable.height - edge ? 1 : 0
    }

    function _showCursor() {
        if (!_revealing)
            return
        if (_revealingSelection) {
            if (!marks.hasStart)
                return
            var from = mapToItem(flickable.contentItem, marks.startTop.x, marks.startTop.y)
            var to = mapToItem(flickable.contentItem, marks.startBottom.x, marks.startBottom.y)
            // In the middle, as far as it goes
            if (from.y < flickable.contentY || to.y > flickable.contentY + flickable.height)
                flickable.contentY = Math.max(0, Math.min(from.y - flickable.height / 3, flickable.contentHeight - flickable.height))
            if (from.x < flickable.contentX || from.x > flickable.contentX + flickable.width - touchSize)
                flickable.contentX = Math.max(0, Math.min(from.x - flickable.width / 3, flickable.contentWidth - flickable.width))
            return
        }
        // A selection only when its start got covered
        if (!marks.hasCursor) {
            if (!keepsPlace || !marks.hasStart)
                return
            var line = mapToItem(flickable.contentItem, marks.startBottom.x, marks.startBottom.y).y
            if (line > flickable.contentY + flickable.height)
                flickable.contentY = Math.min(line + touchSize - flickable.height, flickable.contentHeight - flickable.height)
            return
        }
        var top = mapToItem(flickable.contentItem, marks.cursorTop.x, marks.cursorTop.y)
        var bottom = mapToItem(flickable.contentItem, marks.cursorBottom.x, marks.cursorBottom.y)
        var margin = 2 * touchSize
        if (top.y < flickable.contentY)
            flickable.contentY = Math.max(0, top.y - margin)
        else if (bottom.y > flickable.contentY + flickable.height)
            flickable.contentY = Math.min(bottom.y + margin - flickable.height, flickable.contentHeight - flickable.height)
    }

    DocumentInput {
        id: input

        anchors.fill: parent
        document: root.document
        cursorRectangle: Qt.rect(marks.cursorTop.x - 1, marks.cursorTop.y, 2, Math.max(1, marks.cursorBottom.y - marks.cursorTop.y))
        onTyped: root.reveal()
    }

    Connections {
        target: root.document
        onEditingChanged: if (!root.document.editing) root.stopTyping()
    }

    // The keyboard came, and the screen got smaller
    Connections {
        target: root.flickable
        onHeightChanged: {
            if (!root.typing && !root.keepsPlace)
                return
            root.reveal()
            root._showCursor()
        }
    }

    SelectionView {
        id: marks

        anchors.fill: parent
        view: root.view
        color: root.color
        onLinesChanged: root._showCursor()
    }

    Rectangle {
        id: cursor

        x: Math.round(marks.cursorTop.x) - width / 2
        y: marks.cursorTop.y
        width: 2
        height: Math.max(1, marks.cursorBottom.y - marks.cursorTop.y)
        color: root.cursorColor
        visible: root.document && root.document.editing && marks.hasCursor && !root.document.hasSelection && blink.shown

        Timer {
            id: blink

            property bool shown: true

            interval: 500
            repeat: true
            running: cursor.parent.visible && marks.hasCursor && Qt.application.active
            onRunningChanged: shown = true
            onTriggered: shown = !shown
        }

        Connections {
            target: marks
            // It stays while it moves
            onLinesChanged: {
                blink.shown = true
                blink.restart()
            }
        }
    }

    Repeater {
        model: 2

        // Hanging below the line, so that the finger doesn't cover the text
        Item {
            id: handle

            readonly property bool isStart: index === 0
            readonly property point foot: isStart ? marks.startBottom : marks.endBottom

            x: Math.round(foot.x - width / 2)
            y: Math.round(foot.y)
            width: root.handleSize
            height: root.handleSize
            visible: root.document && root.document.hasSelection && (isStart ? marks.hasStart : marks.hasEnd)

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: root.handleColor
                border.color: "white"
                border.width: Math.max(1, Math.round(root.handleSize / 16))
            }

            MouseArea {
                anchors.centerIn: parent
                width: root.touchSize
                height: root.touchSize
                preventStealing: true
                onPressed: {
                    input.finishWord()
                    var other = root._middle(!handle.isStart)
                    root._fixed = root._placeAt(other)
                    var finger = mapToItem(root.flickable, mouse.x, mouse.y)
                    var middle = root._middle(handle.isStart)
                    var line = root.mapToItem(root.flickable, middle.x, middle.y)
                    root._offset = Qt.point(line.x - finger.x, line.y - finger.y)
                    root._finger = finger
                    root._handle = index
                }
                onPositionChanged: {
                    if (root._handle < 0)
                        return
                    var at = mapToItem(root.flickable, mouse.x, mouse.y)
                    root.drag(at.x, at.y)
                }
                onReleased: {
                    root._handle = -1
                    scroller.direction = 0
                }
                onCanceled: {
                    root._handle = -1
                    scroller.direction = 0
                }
            }
        }
    }

    // The selected picture, and where the finger takes it
    Item {
        id: picture

        readonly property rect frame: marks.drawing
        property bool moving
        property bool resizing // from the corner
        property point pressed // in this item
        property point delta

        anchors.fill: parent
        visible: root.document && root.document.editing && marks.hasDrawing

        function placeOf(point) {
            return root._placeAt(point)
        }

        Rectangle {
            x: picture.frame.x + (picture.resizing ? 0 : picture.delta.x)
            y: picture.frame.y + (picture.resizing ? 0 : picture.delta.y)
            width: Math.max(root.handleSize, picture.frame.width + (picture.resizing ? picture.delta.x : 0))
            height: Math.max(root.handleSize, picture.frame.height + (picture.resizing ? picture.delta.y : 0))
            color: picture.moving ? Qt.rgba(root.handleColor.r, root.handleColor.g, root.handleColor.b, 0.2) : "transparent"
            border.color: root.handleColor
            border.width: Math.max(2, Math.round(root.handleSize / 12))

            Rectangle {
                anchors {
                    horizontalCenter: parent.right
                    verticalCenter: parent.bottom
                }
                width: root.handleSize
                height: root.handleSize
                radius: width / 2
                visible: marks.canResizeDrawing
                color: root.handleColor
                border.color: "white"
                border.width: Math.max(1, Math.round(root.handleSize / 16))
            }
        }

        // On the picture: to move it. A tap leaves it as it is
        MouseArea {
            id: body

            x: picture.frame.x
            y: picture.frame.y
            width: picture.frame.width
            height: picture.frame.height
            enabled: marks.canMoveDrawing
            preventStealing: true // the document doesn't scroll under it
            drag.threshold: root.handleSize / 2
            onPressed: {
                input.finishWord()
                picture.pressed = mapToItem(picture, mouse.x, mouse.y)
                picture.delta = Qt.point(0, 0)
            }
            onPositionChanged: {
                var at = mapToItem(picture, mouse.x, mouse.y)
                var delta = Qt.point(at.x - picture.pressed.x, at.y - picture.pressed.y)
                if (!picture.moving && Math.abs(delta.x) + Math.abs(delta.y) < drag.threshold)
                    return
                picture.moving = true
                picture.delta = delta
            }
            onReleased: {
                if (picture.moving)
                    root.document.dragDrawing(picture.placeOf(picture.pressed),
                                              picture.placeOf(Qt.point(picture.pressed.x + picture.delta.x,
                                                                       picture.pressed.y + picture.delta.y)))
                picture.moving = false
                picture.delta = Qt.point(0, 0)
            }
            onCanceled: {
                picture.moving = false
                picture.delta = Qt.point(0, 0)
            }
        }

        // At the corner's handle: larger or smaller. The engine keeps a photo's shape
        MouseArea {
            x: picture.frame.x + picture.frame.width - root.touchSize / 2
            y: picture.frame.y + picture.frame.height - root.touchSize / 2
            width: root.touchSize
            height: root.touchSize
            enabled: marks.canResizeDrawing
            preventStealing: true
            onPressed: {
                input.finishWord()
                picture.pressed = mapToItem(picture, mouse.x, mouse.y)
                picture.delta = Qt.point(0, 0)
                picture.moving = true
                picture.resizing = true
            }
            onPositionChanged: {
                var at = mapToItem(picture, mouse.x, mouse.y)
                picture.delta = Qt.point(at.x - picture.pressed.x, at.y - picture.pressed.y)
            }
            onReleased: {
                // From the corner itself, where the engine's handle is
                var corner = Qt.point(picture.frame.x + picture.frame.width, picture.frame.y + picture.frame.height)
                if (Math.abs(picture.delta.x) + Math.abs(picture.delta.y) >= 1)
                    root.document.dragDrawing(picture.placeOf(corner),
                                              picture.placeOf(Qt.point(corner.x + picture.delta.x, corner.y + picture.delta.y)))
                picture.moving = picture.resizing = false
                picture.delta = Qt.point(0, 0)
            }
            onCanceled: {
                picture.moving = picture.resizing = false
                picture.delta = Qt.point(0, 0)
            }
        }
    }

    Timer {
        id: revealing

        interval: 1000
        onTriggered: {
            root._revealing = false
            root._revealingSelection = false
        }
    }

    // While a finger is at an edge
    Timer {
        id: scroller

        property int direction

        interval: 16
        repeat: true
        running: direction !== 0 && root.dragging
        onTriggered: {
            var step = direction * root.touchSize / 4
            var y = Math.max(0, Math.min(root.flickable.contentY + step, root.flickable.contentHeight - root.flickable.height))
            if (y === root.flickable.contentY)
                return
            root.flickable.contentY = y
            root._follow()
        }
    }
}
