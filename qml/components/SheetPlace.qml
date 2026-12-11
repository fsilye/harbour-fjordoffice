// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    SheetPlace - keeps the place in each sheet of a spreadsheet: goes back to it when the sheet is
    shown again, and to the one where the document was left. Tells where it is now.

    Properties:
        flickable (Flickable), view (SheetView over it), document (DocumentController)
        topMargin (real) - what is above the sheet in the contents: scrolled so far, its top is at
            the top of the view
        start (real) - where to go at first: the sheet, plus how far down it as a part of its height

    Signals:
        left(real at) - came to rest there. save() gives it at once

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6

Item {
    id: root

    property Flickable flickable
    property Item view
    property QtObject document
    property real topMargin
    property real start

    // Of each sheet seen: what is at the top left, as in SheetView.placeAt()
    property var _places: ({})
    property int _sheet: -1
    property bool _started
    property bool _moving

    signal left(real at)

    function save() {
        if (rest.running) {
            rest.stop()
            _tell()
        }
    }

    function _tell() {
        if (_sheet >= 0)
            left(_sheet + Math.min(_here().y, 0.999999))
    }

    // Above the cells is the page's header, which counts as the sheet's top
    function _here() {
        return view.placeAt(flickable.contentX, Math.max(0, flickable.contentY - topMargin))
    }

    function _go(place) {
        var point = view.pointOf(place)
        _moving = true
        flickable.contentX = Math.round(Math.max(0, Math.min(point.x, flickable.contentWidth - flickable.width)))
        // A header that was scrolled away stays away
        var y = place.y > 0 ? topMargin + point.y : Math.min(flickable.contentY, topMargin)
        flickable.contentY = Math.round(Math.max(0, Math.min(y, flickable.contentHeight - flickable.height)))
        _moving = false
    }

    // The contents are as large as the new sheet a moment after it is there
    function _follow() {
        if (view.sheet < 0) {
            _sheet = -1
            return
        }
        if (!_started) {
            _started = true
            var sheet = Math.floor(start)
            if (start > 0 && sheet < document.sheetNames.length) {
                _places[sheet] = Qt.point(0, start - sheet)
                document.currentSheet = sheet
                if (sheet !== view.sheet)
                    return // it comes
            }
        } else if (_sheet < 0 && view.sheet !== document.currentSheet) {
            return
        }
        if (view.sheet === _sheet)
            return
        _sheet = view.sheet
        _go(_places[_sheet] || Qt.point(0, 0))
        rest.restart()
    }

    function _remember() {
        if (_moving || _sheet < 0 || _sheet !== view.sheet)
            return
        _places[_sheet] = _here()
        rest.restart()
    }

    Component.onCompleted: next.restart()

    Timer {
        id: next

        interval: 1
        onTriggered: root._follow()
    }

    Timer {
        id: rest

        interval: 1000
        onTriggered: root._tell()
    }

    Connections {
        target: root.view
        onLaidOut: if (root.view.sheet !== root._sheet) next.restart()
        onShifted: {
            if (root.flickable.contentY > root.topMargin)
                root.flickable.contentY = Math.round(root.topMargin + contentY)
        }
    }

    Connections {
        target: root.document
        onCurrentSheetChanged: if (root._started && root._sheet < 0) next.restart()
    }

    Connections {
        target: root.flickable
        onContentXChanged: root._remember()
        onContentYChanged: root._remember()
    }
}
