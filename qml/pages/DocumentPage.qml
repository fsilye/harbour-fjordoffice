// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// An open document: its pages below each other, a spreadsheet's cells or a presentation's slides.
// A presentation being edited has its slides below each other too, as pages.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    property string path
    property int documentId
    // Among the recent documents; not for the samples
    property bool listed: true
    // For a text file, as chosen by the user; -1 to guess
    property int encoding: listed ? recentFiles.encoding(path) : -1
    property int delimiter: listed ? recentFiles.delimiter(path) : -1
    // Only read: a copy from Nextcloud that may not be changed there
    property bool readOnly
    // A copy from Nextcloud (stage 29): saving uploads it, nextcloudSync says how that went
    readonly property int syncState: nextcloudSync.revision >= 0 ? nextcloudSync.state(path) : 0
    readonly property bool fromNextcloud: syncState !== NextcloudSync.NotNextcloud
    // The page goes without saving: the user took the version in Nextcloud instead
    property bool dropChanges
    // Nextcloud's version is being fetched, to open in place of this one
    property bool fetchingAgain

    readonly property bool ready: openDocument.state === DocumentController.Ready
    readonly property bool failed: openDocument.state === DocumentController.Failed
    readonly property bool spreadsheet: openDocument.kind === DocumentController.Spreadsheet
    readonly property bool presentation: openDocument.kind === DocumentController.Presentation
    // Pages below each other; the others have an item of their own, but presentations while editing
    readonly property bool pages: ready && !spreadsheet && (!presentation || openDocument.editing)
    // The slide to show when a presentation is viewed again after editing; -1: where it was left
    property real slideStart: -1
    readonly property bool needsPassword: failed && (openDocument.error === DocumentController.NeedsPassword
                                                     || openDocument.error === DocumentController.WrongPassword)
    readonly property bool busy: openDocument.state === DocumentController.Starting
                                 || openDocument.state === DocumentController.Opening

    function errorText(error) {
        switch (error) {
        case DocumentController.EngineFailed: return qsTr("The document engine doesn't start")
        case DocumentController.NotFound: return qsTr("The file is gone")
        case DocumentController.NoAccess: return qsTr("No access to the file")
        case DocumentController.Empty: return qsTr("The file is empty")
        case DocumentController.NoSpace: return qsTr("Not enough space on the phone")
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
        case DocumentController.Protected: return qsTr("FjordOffice doesn't know this kind of protection.")
        case DocumentController.Unsupported: return qsTr("FjordOffice opens text documents, spreadsheets, presentations, and PDF, XPS and DjVu files.")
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

    // Unsaved work from before, kept: asked about before the document opens
    property bool asking
    property bool restoring
    // A new document: written in at once
    property bool startEditing

    function open(password) {
        documentId = restoring ? openDocument.restore(path, password) : openDocument.open(path, password, encoding, delimiter, readOnly)
    }

    // The PDF again, in the PDF editor, at the same place
    function editPdf() {
        place.stay()
        startEditing = true
        var id = openDocument.editPdf()
        if (id)
            documentId = id
    }

    // The middle of what is on the screen, as a place in the document
    function middlePlace() {
        // The Flickable leaves out the ribbon and the find bar already
        var middle = view.mapFromItem(flickable, flickable.width / 2, flickable.height / 2)
        return view.placeAt(Math.max(0, Math.min(middle.x, view.width - 1)), Math.max(0, Math.min(middle.y, view.height - 1)))
    }

    // A PDF's text box, or a signature: in the middle of the screen
    function addTextBox() {
        openDocument.addTextBox(middlePlace())
    }

    function addSignature() {
        var dialog = pageStack.push(Qt.resolvedUrl("SignatureDialog.qml"))
        dialog.signed.connect(function (path, drawn, widthMm) {
            openDocument.addSignature(path, drawn, middlePlace(), widthMm)
        })
    }

    // The next of a PDF's form fields that must be filled in: again and again the one after
    property real _lastField: -1
    function nextField() {
        var here = place.place()
        var from = page._lastField >= 0 && Math.abs(here - page._lastField) < 0.1 ? page._lastField : here - 0.01
        var next = openDocument.nextRequiredField(from)
        if (next < 0)
            return
        page._lastField = next
        place.go(next)
    }

    // A tap in a PDF's combo box lists its options, once the engine says it is one
    property bool _choiceAsked: false
    Timer {
        id: choiceTime
        interval: 2000
        onTriggered: page._choiceAsked = false
    }
    // The same combo box tapped again: the engine's state doesn't change
    Timer {
        id: sameChoice
        interval: 700
        onTriggered: {
            if (page._choiceAsked && openDocument.format.fieldType === "comboBox")
                page.chooseOption()
        }
    }
    function chooseOption() {
        page._choiceAsked = false
        var format = openDocument.format
        var choice = pageStack.push(Qt.resolvedUrl("FieldChoicePage.qml"),
                                    { options: format.fieldOptions || [], chosen: format.fieldChosen || [] })
        choice.picked.connect(function (index) { openDocument.chooseFieldOption(index) })
    }

    // In a PDF the keyboard writes only in a text box or a text field
    readonly property bool writingInPdf: openDocument.pdfEditor && openDocument.editing && !!openDocument.format.textBox
                                         && !openDocument.format.fieldType
    onWritingInPdfChanged: {
        if (!writingInPdf)
            selection.stopTyping()
        else if (ribbon.open)
            ribbon.close(true)
        else
            selection.startTyping()
    }

    function answer(restore) {
        asking = false
        restoring = restore
        if (!restore)
            openDocument.discardRecovery(path)
        open("")
    }

    function chooseTextOptions() {
        var dialog = pageStack.push(Qt.resolvedUrl("TextOptionsDialog.qml"),
                                    { encoding: openDocument.encoding, delimiter: openDocument.delimiter })
        dialog.accepted.connect(function() {
            if (dialog.encoding === openDocument.encoding && dialog.delimiter === openDocument.delimiter)
                return
            encoding = dialog.encoding
            delimiter = dialog.delimiter
            if (listed)
                recentFiles.setTextOptions(path, encoding, delimiter)
            place.stay()
            open("")
        })
    }

    function openContents() {
        // Again: they may have changed
        if (openDocument.canEdit)
            openDocument.askHeadings()
        var contents = pageStack.push(Qt.resolvedUrl("ContentsPage.qml"), { place: place.place() })
        contents.chosen.connect(place.go)
    }

    // As large as the letters of the screen: 11 points (3.88 mm) as Theme.fontSizeMedium
    function setMobileView(on) {
        var pixelsPerMm = Theme.fontSizeMedium / 3.88
        openDocument.setMobileView(on, page.width / pixelsPerMm, (page.height - findBar.height) / pixelsPerMm, 1,
                                   page.pages ? place.place() : -1)
    }

    // A presentation: from its slides one at a time to all of them, to edit, at the same slide
    function editPresentation(slide) {
        openDocument.editing = true
        if (!openDocument.editing)
            return
        openDocument.goToSlide(slide)
        place.show(slide)
    }

    function setEditing(on) {
        if (presentation && !on)
            slideStart = place.place()
        openDocument.editing = on
    }

    // What the header says, but the slide's number
    readonly property string headerState: openDocument.saving ? qsTr("Saving")
                                          : openDocument.modified ? qsTr("Unsaved changes")
                                          : page.fetchingAgain ? qsTr("Fetching from Nextcloud")
                                          : page.readOnly ? qsTr("From Nextcloud, read-only")
                                          : nextcloudState.text(page.path)

    function openFind() {
        if (ribbon.open)
            ribbon.close(false)
        findBar.show()
    }

    function updateLeftEdge() {
        atLeftEdge = flickable.contentX <= 0
    }

    allowedOrientations: Orientation.All
    backNavigation: sheets.item ? !sheets.item.zooming && sheets.item.atLeftEdge
                    : slides.item ? slides.item.canGoBack
                                  : !zoom.zooming && (!zoom.zoomed || atLeftEdge) && !selection.dragging
                                       && !ribbon.open // a swipe there isn't one back

    Component.onCompleted: {
        asking = (listed || fromNextcloud) && !isNaN(openDocument.recoveryTime(path).getTime())
        if (!asking)
            open("")
    }
    // Leaving saves; if that doesn't work, the work is kept
    Component.onDestruction: {
        if (dropChanges)
            openDocument.close(documentId)
        else
            openDocument.leave(documentId)
    }
    onStatusChanged: {
        if (status === PageStatus.Deactivating) {
            // What was written in a spreadsheet's cell bar, into the cell
            if (sheets.item)
                sheets.item.commit()
            savePlace()
        }
    }
    onReadyChanged: {
        if (ready)
            passwordRequest.clear()
        if (ready && startEditing) {
            startEditing = false
            openDocument.editing = true
        }
        // A page on its way out hears of the next document too
        if (ready && listed && status !== PageStatus.Inactive)
            recentFiles.add(path)
        // Is there a newer version in Nextcloud by now?
        if (ready && fromNextcloud)
            nextcloudSync.check(path)
    }

    NextcloudState { id: nextcloudState }

    function openConflict() {
        var conflictPage = pageStack.push(Qt.resolvedUrl("ConflictPage.qml"), { path: page.path })
        conflictPage.useNextcloud.connect(function() {
            pageStack.pop(page, PageStackAction.Immediate)
            page.fetchAgain(true)
        })
    }

    // Nextcloud's version, opened in place of this one; drop: the changes here go
    function fetchAgain(drop) {
        var remote = nextcloudSync.remotePath(page.path)
        if (drop) {
            page.dropChanges = true
            openDocument.discardRecovery(page.path)
            nextcloudSync.discard(page.path)
        }
        page.fetchingAgain = true
        nextcloudFiles.fetch(remote)
    }

    Connections {
        target: nextcloudSync
        onConflict: {
            if (local === page.path && page.status === PageStatus.Active)
                page.openConflict()
        }
        onUploaded: {
            // Saved under another name: the user chose to keep both
            if (local === page.path && name !== openDocument.fileName)
                Notices.show(qsTr("Saved in Nextcloud as %1").arg(name), Notice.Long)
        }
    }

    Connections {
        target: nextcloudFiles
        onFetched: {
            if (!page.fetchingAgain)
                return
            page.fetchingAgain = false
            page.dropChanges = true // nothing to save: it was unchanged, or the user dropped it
            pageStack.replace(Qt.resolvedUrl("DocumentPage.qml"),
                              { path: file, listed: false, readOnly: !nextcloudSync.writable(file) })
        }
        onErrorChanged: {
            if (page.fetchingAgain && nextcloudFiles.error !== 0) {
                page.fetchingAgain = false
                Notices.show(qsTr("Can't fetch the file from Nextcloud"), Notice.Long)
            }
        }
    }

    DocumentPlace {
        id: place

        flickable: flickable
        view: view
        document: openDocument
        ready: page.pages && page.status !== PageStatus.Inactive
        topInset: Theme.paddingLarge + (page.orientation === Orientation.Portrait ? Screen.topCutout.height : 0)
        onArrived: numberStays.restart()
        onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
        Component.onCompleted: start = page.listed ? recentFiles.place(page.path) : 0
    }

    Connections {
        target: openDocument
        onLinkFound: {
            // The user may have gone on since the tap
            if (!page.pages || page.status !== PageStatus.Active)
                return
            link.show(pageNumber, area)
            if (address)
                pageStack.push(Qt.resolvedUrl("LinkDialog.qml"), { address: address })
            else
                place.go(goal)
        }
    }

    // The pages changed: the same text stays in sight
    Connections {
        target: openDocument
        onNavigated: if (page.pages) place.show(at)
    }

    // Turned: pages as wide as the screen again
    onWidthChanged: if (openDocument.mobileView) mobileWidth.restart()
    // Only for a text document's pages
    onPagesChanged: if (!pages) findBar.close()

    Timer {
        id: mobileWidth

        interval: 300
        onTriggered: if (openDocument.mobileView) page.setMobileView(true)
    }

    Connections {
        target: openDocument
        onCopied: {
            Clipboard.text = text
            Notices.show(qsTr("Copied"), Notice.Short)
        }
        onSelectionChanged: {
            if (page._choiceAsked && openDocument.format.fieldType === "comboBox")
                page.chooseOption()
        }
        // A .docx beside a file the engine can't write
        onSaved: {
            // Saved all the same: a form may be filled in bit by bit
            if (result === DocumentController.Saved && openDocument.pdfEditor && openDocument.emptyRequiredFields > 0)
                Notices.show(qsTr("Required fields still empty: %1").arg(openDocument.emptyRequiredFields), Notice.Long)
            if (result !== DocumentController.Saved || !otherFile || openDocument.filePath === page.path)
                return
            page.path = openDocument.filePath
            if (page.listed)
                recentFiles.add(page.path)
        }
    }

    // The app may be closed from there
    Connections {
        target: Qt.application
        onActiveChanged: if (!Qt.application.active) page.savePlace()
    }

    SilicaFlickable {
        id: flickable

        anchors {
            fill: parent
            topMargin: findBar.height
            bottomMargin: ribbon.bottomSpace
            rightMargin: ribbon.sideSpace
        }
        // The ribbon isn't quite opaque: white text on white paper
        clip: ribbon.bottomSpace > 0 || ribbon.sideSpace > 0
        visible: !sheets.active && !slides.active
        contentWidth: page.pages ? Math.max(width, view.width) : width
        contentHeight: content.height
        // Both fingers have to reach the zoom
        pressDelay: 0
        onMovementEnded: {
            page.updateLeftEdge()
            // A presentation: the slide commands are for the one in sight, unless something is chosen
            if (page.presentation && openDocument.editing && !openDocument.hasCursor && !openDocument.hasSelection
                    && view.currentPage >= 0 && view.currentPage !== openDocument.format.slide)
                openDocument.goToSlide(view.currentPage)
        }

        PullDownMenu {
            visible: page.pages

            MenuItem {
                visible: page.ready
                text: qsTr("File")
                onClicked: {
                    selection.finishWord()
                    pageStack.push(Qt.resolvedUrl("FilePage.qml"))
                }
            }
            MenuItem {
                visible: (openDocument.canEdit || openDocument.canEditPdf) && !openDocument.readOnly
                text: openDocument.editing ? qsTr("Stop editing") : qsTr("Edit")
                onClicked: {
                    if (openDocument.canEditPdf)
                        page.editPdf()
                    else
                        page.setEditing(!openDocument.editing)
                }
            }
            MenuItem {
                visible: page.syncState === NextcloudSync.Conflict
                text: qsTr("Choose what to keep")
                onClicked: page.openConflict()
            }
            MenuItem {
                visible: page.syncState === NextcloudSync.Pending
                text: qsTr("Save in Nextcloud now")
                onClicked: nextcloudSync.upload(page.path)
            }
            MenuItem {
                visible: page.syncState === NextcloudSync.Outdated && !openDocument.modified
                enabled: !page.fetchingAgain
                text: qsTr("Get the newer version")
                onClicked: page.fetchAgain(false)
            }
            MenuItem {
                visible: openDocument.canEdit && openDocument.modified
                enabled: !openDocument.saving
                text: qsTr("Save")
                onClicked: {
                    selection.finishWord()
                    openDocument.save()
                }
            }
            MenuItem {
                visible: openDocument.canEdit && openDocument.kind === DocumentController.Text
                text: qsTr("Find")
                onClicked: page.openFind()
            }
            MenuItem {
                visible: openDocument.canEdit && openDocument.kind === DocumentController.Text
                //: Switches from the mobile view back to the document's own pages
                text: openDocument.mobileView ? qsTr("Page view") : qsTr("Mobile view")
                onClicked: page.setMobileView(!openDocument.mobileView)
            }
            MenuItem {
                visible: openDocument.encoding >= 0
                text: qsTr("Encoding")
                onClicked: page.chooseTextOptions()
            }
            MenuItem {
                visible: openDocument.pageCount > 1 || openDocument.contents.length > 0
                text: openDocument.contents.length > 0 ? qsTr("Contents") : qsTr("Go to page")
                onClicked: page.openContents()
            }
        }

        DocumentZoom {
            id: zoom

            width: flickable.contentWidth
            height: Math.max(flickable.contentHeight, flickable.height)
            enabled: page.pages
            flickable: flickable
            view: view
            holdable: openDocument.canEdit
            onZoomingChanged: page.updateLeftEdge()
            onHeld: selection.begin(place)
            onHoldMoved: selection.drag(x, y)
            onHoldEnded: selection.end()
            onTapped: {
                // As in a text field: the keyboard comes
                if (openDocument.editing) {
                    selection.finishWord()
                    openDocument.putCursor(place)
                    // A PDF: an annotation, a form field, or a text box, which then has the keyboard
                    if (openDocument.pdfEditor) {
                        page._choiceAsked = true
                        choiceTime.restart()
                        if (openDocument.format.fieldType === "comboBox")
                            sameChoice.restart()
                        return
                    }
                    if (ribbon.open)
                        ribbon.close(true)
                    else
                        selection.startTyping()
                    return
                }
                if (openDocument.hasSelection) {
                    openDocument.clearSelection()
                    return
                }
                numberStays.restart()
                var number = Math.floor(place.y)
                openDocument.findLink(number, place.x, place.y - number, Theme.paddingLarge / view.width)
            }
        }

        Column {
            id: content

            PageHeader {
                x: flickable.contentX
                width: flickable.width
                title: page.asking ? page.path.split("/").pop() : openDocument.fileName
                description: page.headerState
            }

            PasswordRequest {
                id: passwordRequest

                width: flickable.width
                visible: page.needsPassword
                wrong: openDocument.error === DocumentController.WrongPassword
                onEntered: page.open(password)
            }

            Column {
                width: flickable.width
                visible: page.asking
                spacing: Theme.paddingLarge

                ParagraphLabel {
                    text: qsTr("Changes to this document from %1 weren't saved. FjordOffice kept them.")
                          .arg(page.asking ? Format.formatDate(openDocument.recoveryTime(page.path), Formatter.TimepointRelative) : "")
                }

                ButtonLayout {
                    Button {
                        text: qsTr("Restore")
                        onClicked: page.answer(true)
                    }
                    Button {
                        text: qsTr("Discard")
                        onClicked: Remorse.popupAction(page, qsTr("Changes discarded"), function() { page.answer(false) })
                    }
                }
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

        TextSelection {
            id: selection

            x: view.x
            y: content.y + view.y
            width: view.width
            height: view.height
            visible: page.pages
            document: openDocument
            view: view
            flickable: flickable
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.4)
            handleColor: Theme.highlightBackgroundColor
            cursorColor: "black" // on paper
            handleSize: Theme.iconSizeSmall / 2
            touchSize: Theme.itemSizeSmall
            keepsPlace: ribbon.open
        }

        // A PDF's form fields that must be filled in and are empty
        FieldFrames {
            x: view.x
            y: content.y + view.y
            width: view.width
            height: view.height
            visible: page.pages && openDocument.pdfEditor
            view: view
            color: "#e53935"
            lineWidth: Math.max(2, Math.round(Theme.paddingSmall / 3))
        }

        InkLayer {
            x: view.x
            y: content.y + view.y
            width: view.width
            height: view.height
            document: openDocument
            view: view
            active: page.pages && openDocument.editing && (!!openDocument.format.pen || !!openDocument.format.eraser)
            erasing: !!openDocument.format.eraser
            color: "#" + (openDocument.format.penColor || "000000")
            widthMm: openDocument.format.penWidth || 1
        }

        // The link that was tapped, for a moment
        Rectangle {
            id: link

            function show(pageNumber, area) {
                var from = view.pointOf(Qt.point(area.x, pageNumber + area.y))
                var to = view.pointOf(Qt.point(area.x + area.width, pageNumber + area.y + area.height))
                x = from.x
                y = view.y + from.y
                width = to.x - from.x
                height = to.y - from.y
                fading.restart()
            }

            color: Theme.highlightBackgroundColor
            opacity: 0

            NumberAnimation {
                id: fading

                target: link
                property: "opacity"
                from: 0.5
                to: 0
                duration: 600
            }
        }

        ViewPlaceholder {
            enabled: page.failed && !page.needsPassword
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
            description: openDocument.saving || openDocument.modified || page.fetchingAgain || page.readOnly
                         || (page.fromNextcloud && page.syncState !== NextcloudSync.Synced) ? page.headerState : ""
            syncState: page.syncState
            onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
            onTextOptionsWanted: page.chooseTextOptions()
            onFileWanted: pageStack.push(Qt.resolvedUrl("FilePage.qml"))
            onEditWanted: page.setEditing(!openDocument.editing)
            onSaveWanted: openDocument.save()
            onConflictWanted: page.openConflict()
            onUploadWanted: nextcloudSync.upload(page.path)
            onNewerWanted: page.fetchAgain(false)
            Component.onCompleted: start = page.listed ? recentFiles.place(page.path) : 0
        }
    }

    Loader {
        id: slides

        anchors.fill: parent
        active: page.ready && page.presentation
        sourceComponent: Presentation {
            landscape: page.isLandscape
            // The slide's number, unless there is something to say
            description: openDocument.saving || openDocument.modified || page.fetchingAgain
                         || (page.fromNextcloud && page.syncState !== NextcloudSync.Synced) ? page.headerState : ""
            syncState: page.syncState
            onLeft: if (page.listed) recentFiles.setPlace(page.path, at)
            onSlideChanged: if (!headingShown) numberStays.restart()
            onFileWanted: pageStack.push(Qt.resolvedUrl("FilePage.qml"))
            onEditWanted: page.editPresentation(slide)
            onSaveWanted: openDocument.save()
            onConflictWanted: page.openConflict()
            onUploadWanted: nextcloudSync.upload(page.path)
            onNewerWanted: page.fetchAgain(false)
            Component.onCompleted: start = page.slideStart >= 0 ? page.slideStart : page.listed ? recentFiles.place(page.path) : 0
        }
    }

    Ribbon {
        id: ribbon

        document: openDocument
        selection: selection
        shown: page.pages && (openDocument.editing || openDocument.hasSelection)
        fullHeight: page.isLandscape ? Screen.width : Screen.height
        landscape: page.isLandscape
        onAboutToTurn: place.keep()
        onMobileViewWanted: page.setMobileView(on)
        onPageWanted: {
            switch (command) {
            case "find":
                page.openFind()
                break
            case "headings":
                page.openContents()
                break
            case "openLink":
                openDocument.openLinkAtCursor()
                break
            case "wordCount":
                pageStack.push(Qt.resolvedUrl("WordCountPage.qml"))
                break
            case "insertPicture":
                pageStack.push(picturePicker)
                break
            case "insertPhoto":
                var camera = pageStack.push(Qt.resolvedUrl("CameraPage.qml"))
                camera.taken.connect(function (path) {
                    openDocument.insertPicture(path, true)
                    pageStack.pop(page)
                })
                break
            case "link":
                pageStack.push(Qt.resolvedUrl("LinkAddressDialog.qml"), { address: openDocument.format.link || "" })
                break
            case "textBox":
            case "insertTextBox":
                page.addTextBox()
                break
            case "signature":
                page.addSignature()
                break
            case "nextField":
                page.nextField()
                break
            }
        }
    }

    Component {
        id: picturePicker

        ImagePickerPage {
            onSelectedContentPropertiesChanged: openDocument.insertPicture(selectedContentProperties.filePath)
        }
    }

    FindBar {
        id: findBar

        width: parent.width - ribbon.sideSpace
        document: openDocument
        selection: selection
        onReplacedAll: Notices.show(qsTr("Replaced: %1").arg(count), Notice.Short)
    }


    PageNumber {
        anchors {
            horizontalCenter: parent.horizontalCenter
            horizontalCenterOffset: -ribbon.sideSpace / 2
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge + ribbon.bottomSpace
        }
        number: (slides.item ? slides.item.slide : view.currentPage) + 1
        count: openDocument.pageCount
        shown: page.ready && count > 1 && number > 0 && (flickable.moving || numberStays.running)
        tappable: page.pages
        canGoBack: page.pages && place.canGoBack
        onClicked: page.openContents()
        onBack: place.back()

        Timer {
            id: numberStays

            interval: page.pages ? 3000 : 1000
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
