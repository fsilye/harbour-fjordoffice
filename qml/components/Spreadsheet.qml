// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Spreadsheet - the open spreadsheet: cells to scroll both ways with the columns' letters and the
    rows' numbers in place, and the sheets' tabs at the bottom. Fill the page with it.

    While editing, a tap selects a cell and a finger held down and moved selects cells; the cell bar
    at the bottom changes the active one. While a formula is written there, tapped cells go into it.

    Properties:
        start (real) - where to go at first, as in SheetPlace
        zooming (bool) - with fingers or a double tap
        atLeftEdge (bool) - it can't be moved to the right
        topInset (real) - to keep free of headings at the top, for the camera
        description (string) - under the title: whether it is saved, or synced
        syncState (int) - as NextcloudSync's state, for the menu

    Signals:
        left(real at) - came to rest there. save() gives it at once
        textOptionsWanted() - chosen in the menu, which a text file has for it
        fileWanted(), editWanted() (to start or stop), saveWanted(), conflictWanted(), uploadWanted(),
        newerWanted() - chosen in the menu

    Functions:
        commit() - what was written in the cell bar goes into the cell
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
    property string description
    property int syncState

    readonly property bool _editing: openDocument.editing
    readonly property var _cells: openDocument.cells
    // Where a finger held down began selecting
    property point _heldCell: Qt.point(-1, -1)

    // Excel's usual 11 points are 3.88 mm, and then as high as the system's small text
    readonly property real _pixelsPerMm: Theme.fontSizeExtraSmall / 3.88
    // How far the header can go up before the headings stop
    readonly property real _above: Math.max(0, header.height - topInset)
    readonly property color _headingColor: Theme.rgba(Theme.highlightBackgroundColor, 0.15)

    signal left(real at)
    signal textOptionsWanted()
    signal fileWanted()
    signal editWanted()
    signal saveWanted()
    signal conflictWanted()
    signal uploadWanted()
    signal newerWanted()

    function save() {
        place.save()
    }

    function commit() {
        if (cellBar.visible)
            cellBar.commit()
    }

    // The cell at a point of the Flickable
    function _cellAt(x, y) {
        var at = view.mapFromItem(flickable, x, y)
        return view.cellOn(at.x, at.y)
    }

    // As the cell bar's reference: "B3", or "B3:C7"
    function _reference(c1, r1, c2, r2) {
        var first = _name(Math.min(c1, c2), Math.min(r1, r2))
        return c1 === c2 && r1 === r2 ? first : first + ":" + _name(Math.max(c1, c2), Math.max(r1, r2))
    }

    function _name(column, row) {
        var letters = ""
        for (var n = column + 1; n > 0; n = Math.floor((n - 1) / 26))
            letters = String.fromCharCode(65 + (n - 1) % 26) + letters
        return letters + (row + 1)
    }

    function _select(c1, r1, c2, r2) {
        if (cellBar.formula) {
            cellBar.insertReference(_reference(c1, r1, c2, r2))
            return
        }
        cellBar.commit()
        openDocument.selectCells(c1, r1, c2, r2)
    }

    // The active cell in sight, above the cell bar
    function _reveal() {
        var cells = _cells
        if (cells.col === undefined)
            return
        var rect = view.cellsOn(cells.col, cells.row, cells.col, cells.row)
        if (rect.width <= 0)
            return
        var margin = Theme.paddingLarge
        if (rect.y + rect.height > view.height - margin)
            flickable.contentY = Math.min(flickable.contentY + rect.y + rect.height - view.height + margin,
                                          flickable.contentHeight - flickable.height)
        else if (rect.y < 0)
            flickable.contentY = Math.max(0, flickable.contentY + rect.y - margin)
        if (rect.x + rect.width > view.width - margin)
            flickable.contentX = Math.min(flickable.contentX + rect.x + rect.width - view.width + margin,
                                          flickable.contentWidth - flickable.width)
        else if (rect.x < 0)
            flickable.contentX = Math.max(0, flickable.contentX + rect.x - margin)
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

            // The selected cells, and the active one
            Item {
                id: frame

                // Again when the sheet moves or the selection changes
                readonly property rect cells: spreadsheet._editing && spreadsheet._cells.col !== undefined
                                              && view.contentX + view.contentY + view.sheetWidth + view.sheetHeight >= 0
                                              ? view.cellsOn(spreadsheet._cells.c1, spreadsheet._cells.r1,
                                                             spreadsheet._cells.c2, spreadsheet._cells.r2)
                                              : Qt.rect(0, 0, 0, 0)
                readonly property rect active: cells.width > 0
                                               && view.contentX + view.contentY + view.sheetWidth + view.sheetHeight >= 0
                                               ? view.cellsOn(spreadsheet._cells.col, spreadsheet._cells.row,
                                                              spreadsheet._cells.col, spreadsheet._cells.row)
                                               : Qt.rect(0, 0, 0, 0)

                anchors.fill: view
                clip: true
                visible: cells.width > 0

                Rectangle {
                    x: frame.cells.x
                    y: frame.cells.y
                    width: frame.cells.width
                    height: frame.cells.height
                    visible: width > frame.active.width || height > frame.active.height
                    color: Theme.rgba(Theme.highlightBackgroundColor, 0.2)
                    border.width: Math.max(1, Math.round(Theme.pixelRatio))
                    border.color: Theme.highlightBackgroundColor
                }

                Rectangle {
                    x: frame.active.x - border.width / 2
                    y: frame.active.y - border.width / 2
                    width: frame.active.width + border.width
                    height: frame.active.height + border.width
                    color: "transparent"
                    border.width: Math.max(2, Math.round(2 * Theme.pixelRatio))
                    border.color: Theme.highlightBackgroundColor
                }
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
            bottom: cellBar.top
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
                text: qsTr("File")
                onClicked: {
                    spreadsheet.commit()
                    spreadsheet.fileWanted()
                }
            }
            MenuItem {
                visible: openDocument.canEdit && !openDocument.readOnly
                text: openDocument.editing ? qsTr("Stop editing") : qsTr("Edit")
                onClicked: {
                    spreadsheet.commit()
                    spreadsheet.editWanted()
                }
            }
            MenuItem {
                visible: spreadsheet.syncState === NextcloudSync.Conflict
                text: qsTr("Choose what to keep")
                onClicked: spreadsheet.conflictWanted()
            }
            MenuItem {
                visible: spreadsheet.syncState === NextcloudSync.Pending
                text: qsTr("Save in Nextcloud now")
                onClicked: spreadsheet.uploadWanted()
            }
            MenuItem {
                visible: spreadsheet.syncState === NextcloudSync.Outdated && !openDocument.modified
                text: qsTr("Get the newer version")
                onClicked: spreadsheet.newerWanted()
            }
            MenuItem {
                visible: openDocument.canEdit && openDocument.modified
                enabled: !openDocument.saving
                text: qsTr("Save")
                onClicked: {
                    spreadsheet.commit()
                    spreadsheet.saveWanted()
                }
            }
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
            holdable: spreadsheet._editing
            onZoomingChanged: spreadsheet._updateLeftEdge()
            onTapped: {
                if (!spreadsheet._editing)
                    return
                // The place is the sheet's; the frozen cells stay in place on the screen
                var point = view.pointOf(place)
                var cell = view.cellOn(point.x - view.contentX, point.y - view.contentY)
                if (cell.x >= 0)
                    spreadsheet._select(cell.x, cell.y, cell.x, cell.y)
            }
            onHeld: {
                var point = view.pointOf(place)
                var cell = view.cellOn(point.x - view.contentX, point.y - view.contentY)
                spreadsheet._heldCell = cell
                if (cell.x >= 0)
                    spreadsheet._select(cell.x, cell.y, cell.x, cell.y)
            }
            onHoldMoved: {
                var start = spreadsheet._heldCell
                var cell = spreadsheet._cellAt(x, y)
                if (start.x >= 0 && cell.x >= 0)
                    spreadsheet._select(start.x, start.y, cell.x, cell.y)
            }
            onHoldEnded: spreadsheet._heldCell = Qt.point(-1, -1)
        }

        PageHeader {
            id: header

            x: flickable.contentX
            width: flickable.width
            // Nothing of it is left beside the camera when the headings are at the top
            opacity: 1 - Math.max(0, Math.min(flickable.contentY / Math.max(1, spreadsheet._above), 1))
            title: openDocument.fileName
            description: spreadsheet.description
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

    CellBar {
        id: cellBar

        anchors.bottom: tabs.top
        width: parent.width
        height: visible ? Theme.itemSizeMedium : 0
        visible: spreadsheet._editing
        document: openDocument
        onFunctionsWanted: {
            var functions = pageStack.push(Qt.resolvedUrl("../pages/FunctionsPage.qml"))
            functions.chosen.connect(cellBar.insertFunction)
        }
        onMoved: revealLater.restart()
    }

    // Once the engine has moved it
    Connections {
        target: openDocument
        onSelectionChanged: if (revealLater.waiting) spreadsheet._reveal()
    }
    Timer {
        id: revealLater

        readonly property bool waiting: running
        interval: 1000
    }

    SilicaListView {
        id: tabs

        anchors.bottom: parent.bottom
        width: parent.width
        height: visible ? Theme.itemSizeSmall : 0
        // Not while the keyboard writes: little room is left
        visible: count > 1 && !cellBar.typing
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
