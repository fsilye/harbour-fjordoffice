// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Slides - the open presentation, one slide at a time: swipe sideways to the next, and zoom with
    two fingers or a double tap. Zoomed in, a swipe moves the slide instead.

    Properties:
        document (DocumentController)
        slide (int) - the one that is shown, from 0, once it is at rest
        zoomed, zooming (bool) - the slide is larger than the screen; it is just changing

    Functions:
        show(int) - goes to a slide

    Signals:
        tapped()

    Uses nothing of Silica, so that the tests can load it.
*/
import QtQuick 2.6
import FjordOffice 1.0

ListView {
    id: slides

    property QtObject document
    property int slide
    readonly property bool zoomed: currentItem ? currentItem.zoomed : false
    readonly property bool zooming: currentItem ? currentItem.zooming : false

    signal tapped()

    function show(index) {
        index = Math.max(0, Math.min(index, count - 1))
        if (Math.abs(index - slide) === 1) {
            slide = index
            currentIndex = index
        } else {
            slide = index
            _place()
        }
    }

    // At once, not past all those between
    function _place() {
        if (count === 0)
            return
        var index = Math.min(slide, count - 1)
        forceLayout() // the slides' new width
        positionViewAtIndex(index, ListView.Beginning)
        currentIndex = index
        slide = index
    }

    model: document ? document.pageCount : 0
    orientation: ListView.Horizontal
    snapMode: ListView.SnapOneItem
    highlightRangeMode: ListView.StrictlyEnforceRange
    preferredHighlightBegin: 0
    preferredHighlightEnd: 0
    highlightMoveDuration: 250
    // At the first one a swipe goes back to the page before
    boundsBehavior: Flickable.StopAtBounds
    // Those beside it are drawn beforehand
    cacheBuffer: width / 2
    interactive: !zoomed && !zooming
    pressDelay: 0
    onMovementEnded: slide = currentIndex
    // The phone was turned: the same slide. The list moves its items a moment later
    onWidthChanged: turned.restart()

    Timer {
        id: turned

        interval: 1
        onTriggered: slides._place()
    }

    delegate: Flickable {
        id: one

        readonly property bool current: ListView.isCurrentItem
        readonly property bool zoomed: zoom.zoomed
        readonly property bool zooming: zoom.zooming

        width: slides.width
        height: slides.height
        contentWidth: Math.max(width, view.width)
        contentHeight: Math.max(height, view.height)
        interactive: zoomed && !zooming
        boundsBehavior: Flickable.StopAtBounds
        pressDelay: 0
        onCurrentChanged: {
            if (!current) {
                view.zoom = 1
                contentX = 0
                contentY = 0
            }
        }

        DocumentZoom {
            id: zoom

            width: one.contentWidth
            height: one.contentHeight
            flickable: one
            view: view
            leftMargin: view.x
            onTapped: slides.tapped()
        }

        DocumentView {
            id: view

            x: Math.round(Math.max(0, one.width - width) / 2)
            y: Math.round(Math.max(0, one.height - height) / 2)
            width: implicitWidth
            height: implicitHeight
            document: slides.document
            page: index
            priority: one.current ? 0 : 1
            // As large as fits
            pageWidth: {
                var size = slides.document ? slides.document.pageSize : Qt.size(0, 0)
                return size.height > 0 ? Math.floor(Math.min(one.width, one.height * size.width / size.height)) : one.width
            }
            visibleArea: Qt.rect(one.contentX - x, one.contentY - y, one.width, one.height)
        }
    }
}
