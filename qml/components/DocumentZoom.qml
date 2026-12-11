// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentZoom - zooms a DocumentView or a SheetView in a Flickable: with two fingers, which hold on to the place
    under them, and with a double tap, in to that place and out again. Place it in the Flickable,
    as large as the contents and below them.

    Signals:
        tapped(point place) - once, not twice. place: as the view's placeAt()
        held(point place) - a finger stays down there, when holdable. Then:
        holdMoved(real x, real y) - where it is now, in the Flickable; holdEnded()

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6

PinchArea {
    id: area

    property Flickable flickable
    property Item view
    // Where in the contents the pages or cells start
    property real leftMargin: 0
    property real topMargin: view.y

    property real minimumZoom: 1
    property real maximumZoom: 5
    property real tapZoom: 2.5
    property bool holdable

    readonly property bool zoomed: view.zoom > 1
    readonly property bool zooming: _pinching || animation.running

    // pinch.active is only for a PinchArea with a target
    property bool _pinching
    // Of the two fingers' middle, when they came down
    property point _place
    property real _startZoom

    signal tapped(point place)
    signal held(point place)
    signal holdMoved(real x, real y)
    signal holdEnded()

    function _bound(low, value, high) {
        return Math.round(Math.max(low, Math.min(value, high)))
    }

    // Puts that place of the document at that point of the screen, as far as its ends allow
    function _show(place, x, y) {
        var point = view.pointOf(place)
        flickable.contentX = _bound(0, leftMargin + point.x - x, flickable.contentWidth - flickable.width)
        flickable.contentY = _bound(0, topMargin + point.y - y, flickable.contentHeight - flickable.height)
    }

    function _placeAt(x, y) {
        return view.placeAt(Math.max(0, flickable.contentX + x - leftMargin), Math.max(0, flickable.contentY + y - topMargin))
    }

    onPinchStarted: {
        animation.stop()
        _pinching = true
        var at = mapToItem(flickable, pinch.startCenter.x, pinch.startCenter.y)
        _startZoom = view.zoom
        _place = _placeAt(at.x, at.y)
    }
    onPinchUpdated: {
        var at = mapToItem(flickable, pinch.center.x, pinch.center.y)
        view.zoom = Math.max(minimumZoom, Math.min(_startZoom * pinch.scale, maximumZoom))
        _show(_place, at.x, at.y)
    }

    onPinchFinished: _pinching = false

    MouseArea {
        id: mouseArea

        property bool holding

        function stopHolding() {
            if (!holding)
                return
            holding = false
            preventStealing = false
            area.holdEnded()
        }

        anchors.fill: parent
        // In case the system took the fingers away
        onPressed: area._pinching = false
        onClicked: {
            var at = mapToItem(area.flickable, mouse.x, mouse.y)
            single.place = area._placeAt(at.x, at.y)
            single.restart()
        }
        onPressAndHold: {
            if (!area.holdable || area.zooming) {
                mouse.accepted = false
                return
            }
            holding = true
            // The finger moves the selection now, not the page
            preventStealing = true
            var at = mapToItem(area.flickable, mouse.x, mouse.y)
            area.held(area._placeAt(at.x, at.y))
        }
        onPositionChanged: {
            if (holding) {
                var at = mapToItem(area.flickable, mouse.x, mouse.y)
                area.holdMoved(at.x, at.y)
            }
        }
        onReleased: stopHolding()
        onCanceled: stopHolding()
        onDoubleClicked: {
            single.stop()
            var at = mapToItem(area.flickable, mouse.x, mouse.y)
            animation.stop()
            animation.x = at.x
            animation.y = at.y
            animation.place = area._placeAt(at.x, at.y)
            animation.from = area.view.zoom
            animation.to = area.view.zoom > 1.5 ? 1 : area.tapZoom
            animation.start()
        }
    }

    // Until it can't become a double tap any more
    Timer {
        id: single

        property point place

        interval: 350
        onTriggered: if (!area.zooming) area.tapped(place)
    }

    NumberAnimation {
        id: animation

        property point place
        property real x
        property real y

        target: step
        property: "zoom"
        duration: 200
        easing.type: Easing.InOutQuad
    }

    QtObject {
        id: step

        property real zoom: 1

        onZoomChanged: {
            if (animation.running) {
                area.view.zoom = zoom
                area._show(animation.place, animation.x, animation.y)
            }
        }
    }

    Binding {
        target: area.view
        property: "zooming"
        value: area.zooming
    }

    // The phone was turned, and the pages have another width
    Connections {
        target: area.view
        ignoreUnknownSignals: true // a SheetView stays as it is
        onMoved: {
            area.flickable.contentX = area._bound(0, point.x, area.flickable.contentWidth - area.flickable.width)
            // What is above the pages stays where it is
            if (area.flickable.contentY > area.topMargin)
                area.flickable.contentY = Math.round(area.topMargin + point.y)
        }
    }
}
