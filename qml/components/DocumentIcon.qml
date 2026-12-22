// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentIcon - the system's icon for a kind of document, in Euro-Office's color for it.
    Highlighted it is like any other icon.

    Properties: those of HighlightImage, and
        kind (string) - "text", "spreadsheet", "presentation", "pdf", "pages" (XPS and DjVu) or
            "folder".

    Example:
        DocumentIcon { kind: "spreadsheet"; highlighted: item.highlighted }
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

HighlightImage {
    property string kind

    readonly property var icons: ({
        text: "image://theme/icon-m-file-formatted",
        spreadsheet: "image://theme/icon-m-file-spreadsheet",
        presentation: "image://theme/icon-m-file-presentation",
        pdf: "image://theme/icon-m-file-pdf",
        folder: "image://theme/icon-m-file-folder"
    })
    readonly property var colors: ({
        text: "#287CA9",
        spreadsheet: "#3AA133",
        presentation: "#ED771C",
        pdf: "#E52910",
        pages: "#E52910"
    })

    source: icons[kind] || "image://theme/icon-m-file-other"
    color: colors[kind] || Theme.primaryColor
}
