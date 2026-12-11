// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    IndentIcon - lines of text with an arrow beside them: more indent (to the right) or less.

    Properties:
        more (bool)
        color (color)
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: icon

    property bool more
    property color color: Theme.primaryColor

    width: Theme.iconSizeSmall
    height: Theme.iconSizeSmall

    Repeater {
        model: 4

        Rectangle {
            x: index === 0 || index === 3 ? 0 : icon.width * 0.45
            y: icon.height * (0.12 + index * 0.25)
            width: icon.width - x
            height: Math.max(2, Math.round(icon.height / 12))
            color: icon.color
        }
    }

    Canvas {
        id: arrow

        x: 0
        y: icon.height * 0.3
        width: icon.width * 0.35
        height: icon.height * 0.4
        onPaint: {
            var context = getContext("2d")
            context.reset()
            context.fillStyle = icon.color
            context.beginPath()
            if (icon.more) {
                context.moveTo(0, 0)
                context.lineTo(width, height / 2)
                context.lineTo(0, height)
            } else {
                context.moveTo(width, 0)
                context.lineTo(0, height / 2)
                context.lineTo(width, height)
            }
            context.closePath()
            context.fill()
        }

        Connections {
            target: icon
            onColorChanged: arrow.requestPaint()
            onMoreChanged: arrow.requestPaint()
        }
    }
}
