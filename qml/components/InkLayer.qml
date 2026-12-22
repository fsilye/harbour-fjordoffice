// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    InkLayer - a finger draws on a PDF's pages while the pen or the eraser is on, instead of scrolling.
    Lay it over the DocumentView, as large and in the same place, inside the Flickable, as
    TextSelection. The stroke shows at once and goes to the engine when the finger is lifted; it stays
    until the engine has drawn it into the page.

    Properties:
        document (DocumentController), view (DocumentView)
        active (bool) - the pen or the eraser is on
        erasing (bool) - the eraser: the stroke is faint
        color (color), widthMm (real) - the pen's

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6

Item {
    id: layer

    property QtObject document
    property Item view
    property bool active
    property bool erasing
    property color color: "blue"
    property real widthMm: 1

    // On the screen, in the view's pixels
    property var _points: []
    property bool _waiting // drawn, until the page has it
    property bool _changed // the engine has it, and draws the page again
    readonly property real _pixelsPerMm: view && document && document.pageSize.width > 0
                                         ? (view.pointOf(Qt.point(1, 0)).x - view.pointOf(Qt.point(0, 0)).x) / document.pageSize.width : 1

    function _clear() {
        _points = []
        _waiting = false
        _changed = false
        canvas.requestPaint()
    }

    visible: active || _waiting

    Canvas {
        id: canvas

        anchors.fill: parent
        onPaint: {
            var context = getContext("2d")
            context.clearRect(0, 0, width, height)
            var points = layer._points
            if (points.length < 1)
                return
            context.lineCap = "round"
            context.lineJoin = "round"
            context.lineWidth = Math.max(2, layer.widthMm * layer._pixelsPerMm)
            context.strokeStyle = layer.erasing ? Qt.rgba(0.5, 0.5, 0.5, 0.4) : layer.color
            context.beginPath()
            context.moveTo(points[0].x, points[0].y)
            for (var i = 1; i < points.length; ++i)
                context.lineTo(points[i].x, points[i].y)
            if (points.length === 1)
                context.lineTo(points[0].x + 0.1, points[0].y)
            context.stroke()
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: layer.active
        preventStealing: true

        function add(x, y) {
            var points = layer._points
            var last = points.length ? points[points.length - 1] : null
            // Not every pixel: the engine gets each point as a mouse move
            if (last && Math.abs(last.x - x) + Math.abs(last.y - y) < 3)
                return
            points.push(Qt.point(Math.max(0, Math.min(x, width - 1)), Math.max(0, Math.min(y, height - 1))))
            layer._points = points
            canvas.requestPaint()
        }

        onPressed: {
            stays.stop()
            layer._waiting = false
            layer._changed = false
            layer._points = []
            add(mouse.x, mouse.y)
        }
        onPositionChanged: add(mouse.x, mouse.y)
        onReleased: {
            add(mouse.x, mouse.y)
            var places = layer._points.map(function (point) { return layer.view.placeAt(point.x, point.y) })
            layer.document.drawInk(places)
            layer._waiting = true
            stays.restart()
        }
        onCanceled: layer._clear()
    }

    // The engine draws the page again once it has the stroke
    Connections {
        target: layer.document
        onPagesChanged: if (layer._waiting) layer._changed = true
        onTilesDrawn: if (layer._changed) layer._clear()
    }

    Timer {
        id: stays

        // Until the page is drawn again, at most
        interval: 3000
        onTriggered: layer._clear()
    }
}
