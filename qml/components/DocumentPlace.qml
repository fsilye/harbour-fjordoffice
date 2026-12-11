// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentPlace - goes to the place where a document was left, and tells where it is now. While
    more pages are being laid out it waits for the right one, unless the user scrolls first.

    Properties:
        flickable (Flickable), view (DocumentView in it), document (DocumentController)
        start (real) - where to go, as in DocumentView.placeAt().y; 0 stays at the top
        ready (bool) - the document is open

    Signals:
        arrived() - went to the start
        left(real at) - came to rest there. save() gives it at once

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

    property bool _waiting: start > 0

    signal arrived()
    signal left(real at)

    function save() {
        if (rest.running) {
            rest.stop()
            _tell()
        }
    }

    function _tell() {
        if (ready && !_waiting)
            left(flickable.contentY > view.y ? view.placeAt(0, flickable.contentY - view.y).y : 0)
    }

    function _go() {
        if (!ready || !_waiting || (document.layoutPending && document.pageCount < Math.floor(start) + 2))
            return
        var y = view.y + view.pointOf(Qt.point(0, start)).y
        // The contents grow a moment after the view
        if (flickable.contentHeight < Math.min(y + flickable.height, view.y + view.height))
            return
        flickable.contentY = Math.round(Math.max(0, Math.min(y, flickable.contentHeight - flickable.height)))
        _waiting = false
        arrived()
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
