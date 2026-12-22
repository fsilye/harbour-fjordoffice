// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentPlace - goes to the place where a document was left, and tells where it is now. While
    more pages are being laid out it waits for the right one, unless the user scrolls first. It also
    goes to other places, and back from there.

    Properties:
        flickable (Flickable), view (DocumentView in it), document (DocumentController)
        start (real) - where to go, as in DocumentView.placeAt().y; 0 stays at the top
        ready (bool) - the document is open
        topInset (real) - of the screen, not for reading
        canGoBack (bool) - go() was called, and back() can undo it

    Signals:
        arrived() - went to the start, or where go() or back() led
        left(real at) - came to rest there. save() gives it at once

    Functions:
        place() - where it is; go(real at); back()
        show(real at) - the pages changed: there, once that page is laid out, without going back
        stay() - the document is opened once more: go to where it is now, then
        keep() - the pages are getting another width: the same place stays at the top

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6

Item {
    id: root

    property Flickable flickable
    property Item view
    property QtObject document
    property real start
    property bool ready

    property real topInset
    readonly property bool canGoBack: _history.length > 0

    property bool _waiting: start > 0
    property var _history: []

    signal arrived()
    signal left(real at)

    function save() {
        if (rest.running) {
            rest.stop()
            _tell()
        }
    }

    function place() {
        return flickable.contentY > view.y ? view.placeAt(0, flickable.contentY - view.y).y : 0
    }

    function go(at) {
        _history = _history.concat([place()]).slice(-50)
        // The top of a page has a margin of its own
        _show(at, at > Math.floor(at) ? topInset : 0)
    }

    function back() {
        if (!canGoBack)
            return
        var at = _history[_history.length - 1]
        _history = _history.slice(0, -1)
        if (at > 0)
            _show(at, 0)
        else
            _scroll(0)
    }

    function show(at) {
        _history = []
        start = at
        _waiting = at > 0
        if (_waiting)
            next.restart()
        else
            _scroll(0)
    }

    function stay() {
        keep()
        _history = []
    }

    // The view gets another width: to the same place when it has it
    function keep() {
        start = place()
        _waiting = start > 0
    }

    function _show(at, inset) {
        _scroll(view.y + view.pointOf(Qt.point(0, at)).y - inset)
    }

    function _scroll(y) {
        _waiting = false
        flickable.cancelFlick()
        flickable.contentY = Math.round(Math.max(0, Math.min(y, flickable.contentHeight - flickable.height)))
        arrived()
    }

    function _tell() {
        if (ready && !_waiting)
            left(place())
    }

    function _go() {
        if (!ready || !_waiting || (document.layoutPending && document.pageCount < Math.floor(start) + 2))
            return
        var y = view.y + view.pointOf(Qt.point(0, start)).y
        // The contents grow a moment after the view
        if (flickable.contentHeight < Math.min(y + flickable.height, view.y + view.height))
            return
        _scroll(y)
    }

    onReadyChanged: next.restart()

    // After everything else has heard of it too
    Timer {
        id: next

        interval: 1
        onTriggered: root._go()
    }

    Timer {
        id: rest

        interval: 1000
        onTriggered: root._tell()
    }

    Connections {
        target: root.document
        onChanged: if (root._waiting) next.restart()
    }

    Connections {
        target: root.flickable
        onContentHeightChanged: if (root._waiting) next.restart()
        onMovementStarted: root._waiting = false
        onContentYChanged: if (root.ready && !root._waiting) rest.restart()
    }
}
