// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// An open document: its pages below each other, a spreadsheet's cells or a presentation's slides.
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    property string path
    property int documentId
    // Among the recent documents; not for the samples
    property bool listed: true

    readonly property bool ready: openDocument.state === DocumentController.Ready
    readonly property bool failed: openDocument.state === DocumentController.Failed
    readonly property bool spreadsheet: openDocument.kind === DocumentController.Spreadsheet
    readonly property bool presentation: openDocument.kind === DocumentController.Presentation
    // Pages below each other; the others have an item of their own
    readonly property bool pages: ready && !spreadsheet && !presentation
    readonly property bool busy: openDocument.state === DocumentController.Starting
                                 || openDocument.state === DocumentController.Opening

    function errorText(error) {
        switch (error) {
        case DocumentController.EngineFailed: return qsTr("The document engine doesn't start")
        case DocumentController.NotFound: return qsTr("The file is gone")
        case DocumentController.NoAccess: return qsTr("No access to the file")
        case DocumentController.Empty: return qsTr("The file is empty")
        case DocumentController.NoSpace: return qsTr("Not enough space on the phone")
        case DocumentController.NeedsPassword: return qsTr("The document needs a password")
        case DocumentController.Protected: return qsTr("The document is protected")
        case DocumentController.Unsupported: return qsTr("Can't open this kind of file")
        case DocumentController.TooLarge: return qsTr("The document needs too much memory")
        default: return qsTr("Can't open the document")
        }
    }

    function errorHint(error) {
        switch (error) {
        case DocumentController.EngineFailed: return qsTr("Try to install FjordOffice again.")
        case DocumentController.NotFound: return qsTr("It may have been moved, renamed or deleted.")
        case DocumentController.NoAccess: return qsTr("FjordOffice can open files in Documents and Downloads, and on memory cards.")
        case DocumentController.Empty: return qsTr("There is nothing to open.")
        case DocumentController.NoSpace: return qsTr("Delete something you don't need, and try again.")
        case DocumentController.NeedsPassword: return qsTr("This version can't open it yet.")
        case DocumentController.Protected: return qsTr("FjordOffice doesn't know this kind of protection.")
        case DocumentController.Unsupported: return qsTr("FjordOffice opens text documents, spreadsheets, presentations and PDFs.")
        case DocumentController.TooLarge: return qsTr("It is very large, or damaged.")
        default: return qsTr("It is damaged, or isn't the kind of file its name says.")
        }
    }

    // Where a zoomed page can still be moved to the right, a swipe does that instead of going back
    property bool atLeftEdge: true

    function savePlace() {
        place.save()
        if (sheets.item)
            sheets.item.save()
    }

    function updateLeftEdge() {
        atLeftEdge = flickable.contentX <= 0
    }

    allowedOrientations: Orientation.All
    backNavigation: sheets.item ? !sheets.item.zooming && sheets.item.atLeftEdge
                    : slides.item ? slides.item.canGoBack
                                  : !zoom.zooming && (!zoom.zoomed || atLeftEdge)

    Component.onCompleted: documentId = openDocument.open(path)
    Component.onDestruction: openDocument.close(documentId)
    onStatusChanged: if (status === PageStatus.Deactivating) savePlace()
    onReadyChanged: {
        // A page on its way out hears of the next document too
        if (ready && listed && status !== PageStatus.Inactive)
            recentFiles.add(path)
    }

    DocumentPlace {
        id: place

        flickable: flickable
        view: view
        document: openDocument
        ready: page.pages && page.status !== PageStatus.Inactive
        onArrived: numberStays.restart()
        onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
        Component.onCompleted: start = page.listed ? recentFiles.place(page.path) : 0
    }

    // The app may be closed from there
    Connections {
        target: Qt.application
        onActiveChanged: if (!Qt.application.active) page.savePlace()
    }

    SilicaFlickable {
        id: flickable

        anchors.fill: parent
        visible: !sheets.active && !slides.active
        contentWidth: page.pages ? Math.max(width, view.width) : width
        contentHeight: content.height
        // Both fingers have to reach the zoom
        pressDelay: 0
        onMovementEnded: page.updateLeftEdge()

        PullDownMenu {
            visible: page.pages

            MenuItem {
                text: qsTr("Details")
                onClicked: pageStack.push(Qt.resolvedUrl("DetailsPage.qml"))
            }
        }

        DocumentZoom {
            id: zoom

            width: flickable.contentWidth
            height: Math.max(flickable.contentHeight, flickable.height)
            enabled: page.pages
            flickable: flickable
            view: view
            onZoomingChanged: page.updateLeftEdge()
        }

        Column {
            id: content

            PageHeader {
                x: flickable.contentX
                width: flickable.width
                title: openDocument.fileName
            }

            DocumentView {
                id: view

                width: implicitWidth
                visible: page.pages
                document: page.pages ? openDocument : null
                spacing: Theme.paddingMedium
                pageWidth: flickable.width
                visibleArea: Qt.rect(flickable.contentX, flickable.contentY - y, flickable.width, flickable.height)
            }
        }

        ViewPlaceholder {
            enabled: page.failed
            text: page.errorText(openDocument.error)
            hintText: page.errorHint(openDocument.error)
        }

        VerticalScrollDecorator {}
        HorizontalScrollDecorator {}
    }

    Loader {
        id: sheets

        anchors.fill: parent
        active: page.ready && page.spreadsheet
        sourceComponent: Spreadsheet {
            topInset: page.orientation === Orientation.Portrait ? Screen.topCutout.height : 0
            onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
            Component.onCompleted: start = page.listed ? recentFiles.place(page.path) : 0
        }
    }

    Loader {
        id: slides

        anchors.fill: parent
        active: page.ready && page.presentation
        sourceComponent: Presentation {
            landscape: page.isLandscape
            onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
            onSlideChanged: if (!headingShown) numberStays.restart()
            Component.onCompleted: start = page.listed ? recentFiles.place(page.path) : 0
        }
    }

    // Where in the document this is, while it is scrolled
    Rectangle {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge
        }
        readonly property int number: slides.item ? slides.item.slide : view.currentPage

        width: pageNumber.width + 2 * Theme.paddingLarge
        height: pageNumber.height + Theme.paddingMedium
        radius: height / 2
        color: Theme.rgba(Theme.highlightDimmerColor, 0.8)
        opacity: page.ready && openDocument.pageCount > 1 && number >= 0
                 && (flickable.moving || numberStays.running) ? 1.0 : 0.0

        Behavior on opacity { FadeAnimator {} }

        Label {
            id: pageNumber

            anchors.centerIn: parent
            color: Theme.highlightColor
            text: qsTr("%1 / %2").arg(parent.number + 1).arg(openDocument.pageCount)
        }

        Timer {
            id: numberStays

            interval: 1000
        }

        Connections {
            target: flickable
            onMovingChanged: if (!flickable.moving) numberStays.restart()
        }
    }

    BusyLabel {
        running: page.busy
        text: openDocument.state === DocumentController.Starting ? qsTr("Starting") : qsTr("Opening document")
    }

    // Only for what takes long
    Timer {
        id: slow

        property bool passed

        interval: 2000
        running: page.busy
        onTriggered: passed = true
    }

    Button {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.itemSizeMedium
        }
        enabled: page.busy && slow.passed
        opacity: enabled ? 1.0 : 0.0
        text: qsTr("Cancel")
        onClicked: pageStack.pop()

        Behavior on opacity { FadeAnimator {} }
    }
}
