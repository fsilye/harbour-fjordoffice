// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    SlideStrip - small pictures of the open presentation's slides in a row, with a frame around the
    one that is shown.

    Properties:
        document (DocumentController)
        slide (int) - the one that is shown, from 0
        spacing (real) - between and around them
        frameColor (color), frameWidth (real)

    Signals:
        chosen(int index)

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6
import FjordOffice 1.0

ListView {
    id: strip

    property QtObject document
    property int slide
    property color frameColor
    property real frameWidth: 4

    readonly property real _pictureHeight: Math.max(1, height - 2 * spacing)
    readonly property size _size: document ? document.pageSize : Qt.size(0, 0)
    readonly property real _pictureWidth: _size.height > 0 ? Math.round(_pictureHeight * _size.width / _size.height)
                                                          : _pictureHeight

    signal chosen(int index)

    function _follow() {
        if (slide >= 0 && slide < count && !moving)
            positionViewAtIndex(slide, ListView.Contain)
    }

    model: document ? document.pageCount : 0
    orientation: ListView.Horizontal
    clip: true
    header: Item { width: strip.spacing; height: 1 }
    footer: Item { width: strip.spacing; height: 1 }
    onSlideChanged: _follow()
    onCountChanged: _follow()
    onWidthChanged: _follow()

    delegate: Item {
        width: strip._pictureWidth
        height: strip.height

        DocumentView {
            id: picture

            y: strip.spacing
            width: implicitWidth
            height: implicitHeight
            document: strip.document
            page: index
            priority: 2
            pageWidth: strip._pictureWidth
            visibleArea: Qt.rect(0, 0, width, height)
        }

        Rectangle {
            anchors {
                fill: picture
                margins: -border.width
            }
            visible: index === strip.slide
            color: "transparent"
            border {
                width: strip.frameWidth
                color: strip.frameColor
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: strip.chosen(index)
        }
    }
}
