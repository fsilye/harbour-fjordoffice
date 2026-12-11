// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Spreadsheet - the open spreadsheet: cells to scroll both ways with the columns' letters and the
    rows' numbers in place, and the sheets' tabs at the bottom. Fill the page with it.

    Properties:
        start (real) - where to go at first, as in SheetPlace
        zooming (bool) - with fingers or a double tap
        atLeftEdge (bool) - it can't be moved to the right
        topInset (real) - to keep free of headings at the top, for the camera

    Signals:
        left(real at) - came to rest there. save() gives it at once
        textOptionsWanted() - chosen in the menu, which a text file has for it
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Item {
    id: spreadsheet

    property alias start: place.start
    readonly property bool zooming: zoom.zooming
    property bool atLeftEdge: true
    property real topInset

    // Excel's usual 11 points are 3.88 mm, and then as high as the system's small text
    readonly property real _pixelsPerMm: Theme.fontSizeExtraSmall / 3.88
    // How far the header can go up before the headings stop
    readonly property real _above: Math.max(0, header.height - topInset)
    readonly property color _headingColor: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

    signal left(real at)
    signal textOptionsWanted()

    function save() {
        place.save()
    }

    function _updateLeftEdge() {
        atLeftEdge = flickable.contentX <= 0
    }

    SheetPlace {
        id: place

        flickable: flickable
        view: view
        document: openDocument
        topMargin: spreadsheet._above
        onLeft: spreadsheet.left(at)
    }

    // Under the Flickable, which only says how far the sheet is scrolled: the header goes up and
    // away, and everything else stays in place
    Item {
        anchors.fill: flickable
        clip: true

        Item {
            id: sheet

            y: spreadsheet.topInset + Math.max(0, spreadsheet._above - flickable.contentY)
            width: parent.width
            height: parent.height - spreadsheet.topInset
            visible: view.sheet >= 0

            Rectangle {
                width: numbers.width
                height: letters.height
                color: spreadsheet._headingColor
            }

            Rectangle {
                anchors.fill: letters
                color: spreadsheet._headingColor
            }

            SheetHeadings {
                id: letters

                anchors {
                    left: numbers.right
                    right: parent.right
                }
                height: lettersMetrics.height + Theme.paddingSmall
                view: view
                color: Theme.highlightColor
                lineColor: Theme.rgba(Theme.highlightColor, 0.3)
                font: lettersMetrics.font
            }

            Rectangle {
                anchors.fill: numbers
                color: spreadsheet._headingColor
            }

            SheetHeadings {
                id: numbers

                anchors {
                    top: letters.bottom
                    bottom: parent.bottom
                }
                width: Math.ceil(lettersMetrics.advanceWidth(String(Math.max(view.rowCount, 100)).replace(/./g, "0")))
                       + 2 * Theme.paddingSmall
                orientation: Qt.Vertical
                view: view
                color: Theme.highlightColor
                lineColor: Theme.rgba(Theme.highlightColor, 0.3)
                font: lettersMetrics.font
            }

            SheetView {
                id: view

                anchors {
                    left: numbers.right
                    right: parent.right
                    top: letters.bottom
                    bottom: parent.bottom
                }
                document: openDocument
                pixelsPerMm: spreadsheet._pixelsPerMm
                // Whole pixels are sharp
                contentX: Math.round(Math.max(0, Math.min(flickable.contentX, flickable.contentWidth - flickable.width)))
                contentY: Math.round(Math.max(0, Math.min(flickable.contentY, flickable.contentHeight - flickable.height) - spreadsheet._above))
            }

            FontMetrics {
                id: lettersMetrics

                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeTiny
            }
        }
    }

    SilicaFlickable {
        id: flickable

        anchors {
            top: parent.top
            bottom: tabs.top
        }
        width: parent.width
        contentWidth: Math.max(width, zoom.leftMargin + view.sheetWidth)
        contentHeight: Math.max(height, zoom.topMargin + view.sheetHeight)
        // Both fingers have to reach the zoom
        pressDelay: 0
        clip: true
        onMovementEnded: spreadsheet._updateLeftEdge()

        PullDownMenu {
            MenuItem {
                text: qsTr("Details")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/DetailsPage.qml"))
            }
            MenuItem {
                visible: openDocument.encoding >= 0
                text: qsTr("Encoding and delimiter")
                onClicked: spreadsheet.textOptionsWanted()
            }
        }

        DocumentZoom {
            id: zoom

            width: flickable.contentWidth
            height: flickable.contentHeight
            flickable: flickable
            view: view
            leftMargin: numbers.width
            topMargin: header.height + letters.height
            minimumZoom: 0.4
            maximumZoom: 4
            tapZoom: 2
            onZoomingChanged: spreadsheet._updateLeftEdge()
        }

        PageHeader {
            id: header

            x: flickable.contentX
            width: flickable.width
            // Nothing of it is left beside the camera when the headings are at the top
            opacity: 1 - Math.max(0, Math.min(flickable.contentY / Math.max(1, spreadsheet._above), 1))
            title: openDocument.fileName
        }

        VerticalScrollDecorator {}
        HorizontalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: flickable
        size: BusyIndicatorSize.Large
        running: late.passed
    }

    // Large sheets take a moment
    Timer {
        id: late

        property bool passed: !running && openDocument.currentSheet !== view.sheet

        interval: 400
        running: openDocument.currentSheet !== view.sheet
    }

    SilicaListView {
        id: tabs

        anchors.bottom: parent.bottom
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        visible: count > 1
        orientation: ListView.Horizontal
        clip: true
        model: openDocument.sheetNames
        currentIndex: openDocument.currentSheet
        highlightMoveDuration: 200

        delegate: BackgroundItem {
            id: tab

            readonly property bool current: ListView.isCurrentItem

            width: Math.min(name.implicitWidth + 2 * Theme.paddingLarge, 0.7 * tabs.width)
            height: tabs.height
            highlighted: down || current
            onClicked: openDocument.currentSheet = index

            Label {
                id: name

                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - 2 * Theme.paddingLarge)
                truncationMode: TruncationMode.Fade
                color: tab.highlighted ? Theme.highlightColor : Theme.primaryColor
                font.pixelSize: Theme.fontSizeSmall
                text: modelData
            }
        }
    }
}
