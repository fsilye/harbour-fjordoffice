// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A signature drawn with a finger, for a PDF. Accepted, it is saved as a picture that can be seen
// through (openDocument.signatureFile()), and signed() says where and which part was drawn on.
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    // In pixels of the picture; how wide it is on the page, in mm
    signal signed(string path, rect drawn, real widthMm)

    // The paper is as wide as this on the page: a signature across it is that wide
    readonly property real paperMm: 80
    property var _strokes: [] // of points
    property real _left: 1e9
    property real _top: 1e9
    property real _right: -1e9
    property real _bottom: -1e9
    readonly property bool drawn: _right > _left

    function clear() {
        _strokes = []
        _left = _top = 1e9
        _right = _bottom = -1e9
        canvas.requestPaint()
    }

    function _add(x, y) {
        var stroke = _strokes[_strokes.length - 1]
        stroke.push(Qt.point(x, y))
        var half = canvas.lineWidth / 2
        _left = Math.min(_left, x - half)
        _top = Math.min(_top, y - half)
        _right = Math.max(_right, x + half)
        _bottom = Math.max(_bottom, y + half)
        canvas.requestPaint()
    }

    allowedOrientations: Orientation.All
    canAccept: drawn
    onAccepted: {
        var path = openDocument.signatureFile()
        if (canvas.save(path))
            signed(path, Qt.rect(_left, _top, _right - _left, _bottom - _top), paperMm * (_right - _left) / canvas.width)
    }

    Column {
        width: parent.width
        spacing: Theme.paddingLarge

        DialogHeader {
            acceptText: qsTr("Add")
            title: qsTr("Signature")
        }

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            wrapMode: Text.Wrap
            color: Theme.highlightColor
            text: qsTr("Sign with your finger. The signature goes on the page as a picture, which you can move and make larger or smaller.")
        }

        // White, as paper
        Rectangle {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            height: Math.min(width / 2.5, dialog.height / 2)
            color: "white"

            // The line to sign on
            Rectangle {
                x: Theme.paddingLarge
                width: parent.width - 2 * x
                y: parent.height * 0.75
                height: 1
                color: "#9e9e9e"
            }

            Canvas {
                id: canvas

                readonly property real lineWidth: Math.max(2, Theme.paddingSmall / 2)

                anchors.fill: parent
                onPaint: {
                    var context = getContext("2d")
                    context.clearRect(0, 0, width, height)
                    context.strokeStyle = "#0d2a6e"
                    context.lineWidth = lineWidth
                    context.lineCap = "round"
                    context.lineJoin = "round"
                    dialog._strokes.forEach(function (stroke) {
                        if (!stroke.length)
                            return
                        context.beginPath()
                        context.moveTo(stroke[0].x, stroke[0].y)
                        // A dot is a short line
                        if (stroke.length === 1)
                            context.lineTo(stroke[0].x + 0.5, stroke[0].y)
                        for (var i = 1; i < stroke.length; ++i)
                            context.lineTo(stroke[i].x, stroke[i].y)
                        context.stroke()
                    })
                }
            }

            MouseArea {
                anchors.fill: parent
                preventStealing: true
                onPressed: {
                    dialog._strokes.push([])
                    dialog._add(mouse.x, mouse.y)
                }
                onPositionChanged: dialog._add(Math.max(0, Math.min(mouse.x, width)), Math.max(0, Math.min(mouse.y, height)))
            }
        }

        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            enabled: dialog.drawn
            text: qsTr("Clear")
            onClicked: dialog.clear()
        }
    }
}
