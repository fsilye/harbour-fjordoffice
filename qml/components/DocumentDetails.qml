// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentDetails - how many pages the open document has, and how long the engine took for it.
    Place it in a full-width Column.
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Column {
    id: details

    function seconds(ms) {
        return qsTr("%1 s").arg(Number(ms / 1000).toLocaleString(Qt.locale(), "f", 1))
    }

    DetailItem {
        label: openDocument.kind === DocumentController.Spreadsheet ? qsTr("Sheets")
             : openDocument.kind === DocumentController.Presentation ? qsTr("Slides")
             : qsTr("Pages")
        value: openDocument.layoutPending ? qsTr("%1, counting…").arg(openDocument.pageCount)
                                          : openDocument.pageCount
    }

    DetailItem {
        label: openDocument.kind === DocumentController.Presentation ? qsTr("Slide size") : qsTr("Page size")
        visible: openDocument.kind !== DocumentController.Spreadsheet
        value: qsTr("%1 × %2 mm").arg(Math.round(openDocument.pageSize.width))
                                 .arg(Math.round(openDocument.pageSize.height))
    }

    DetailItem {
        label: qsTr("Opened in")
        value: details.seconds(openDocument.openingTime)
    }

    DetailItem {
        label: qsTr("All pages after")
        visible: openDocument.layoutTime > openDocument.openingTime
        value: details.seconds(openDocument.layoutTime)
    }

    DetailItem {
        label: openDocument.kind === DocumentController.Spreadsheet ? qsTr("Drawing a part of a sheet")
                                                                   : qsTr("Drawing a page")
        visible: openDocument.longestDrawingTime > 0
        value: qsTr("%1 ms, at most %2 ms").arg(openDocument.drawingTime).arg(openDocument.longestDrawingTime)
    }

    DetailItem {
        label: qsTr("Memory, at most")
        value: qsTr("%1 MB").arg(openDocument.peakMemory())
    }
}
