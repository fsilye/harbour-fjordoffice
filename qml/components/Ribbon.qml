// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Ribbon - everything to do with the text, at the bottom of the page. A row above the keyboard has
    what is used most; its first button opens the ribbon, which takes the keyboard's place, so the
    document stays where it is and shows each change at once. Its tabs: Home, Insert, Layout, References,
    View; Table first while the cursor is in a table, Picture while a picture is selected, and Header and
    footer while the cursor is in one; References comes when the cursor goes into a note; a search finds a command in any of them. In landscape the ribbon
    is beside the document. Viewing, the row has only copy and select all. A PDF in the PDF editor has only
    the tab Annotate, and its row the marks, the pen, the eraser and text boxes. A presentation has the tabs
    Slides, Home and Insert, with Picture and Table as a document has them, and New slide in its row.

    Properties:
        document (DocumentController)
        selection (TextSelection) - which has the keyboard
        shown (bool)
        fullHeight (real) - the page's height without the keyboard
        landscape (bool)
        open (bool) - the ribbon, not only the row
        bottomSpace, sideSpace (real) - what it takes of the page

    Functions:
        show(string tab) - opens it, on that tab ("home" if none)
        close(bool typing) - typing: the keyboard comes in its place

    Signals:
        aboutToTurn() - the document is getting another width
        pageWanted(string command) - a command of DocumentController.Page: insertPicture, insertPhoto, link,
            find, headings, wordCount, openLink, textBox
        mobileViewWanted(bool on) - the page needs the screen's size for it
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Item {
    id: ribbon

    property QtObject document
    property Item selection
    property bool shown
    property real fullHeight
    property bool landscape
    property bool open
    readonly property real bottomSpace: _beside ? 0 : Math.max(0, parent.height - y)
    readonly property real sideSpace: _beside ? width : 0

    readonly property bool editing: document.editing
    readonly property bool formatShown: editing && !!document.format.known
    readonly property var commandStates: document.commandState

    property var _values: null // the command whose values are shown
    property string _tab: "home"
    readonly property bool _inTable: !!document.format.inTable
    readonly property bool _picture: !!document.format.picture
    readonly property bool _inHeader: !!document.format.inHeaderFooter
    readonly property bool _inNote: !!document.format.inNote
    readonly property bool _pdf: document.pdfEditor
    readonly property bool _presentation: document.kind === DocumentController.Presentation
    readonly property var _tabs: _pdf ? ["annotate"]
                                 : _presentation ? (_picture ? ["picture"] : []).concat(_inTable ? ["table"] : []).concat(["slides", "home", "insert"])
                                 : (_inHeader ? ["header"] : []).concat(_picture ? ["picture"] : []).concat(_inTable ? ["table"] : [])
                                   .concat(["home", "insert", "layout", "references", "view"])
    property bool _finding // a command, by its name
    // The colours of a PDF's marks, the last ones chosen
    property var _markColors: ({ markHighlight: "FFFF00", markUnderline: "0000FF", markStrikeout: "FF0000" })
    readonly property bool _searching: (values.item !== null && values.item.searching) || finder.activeFocus
    readonly property bool _beside: landscape && open
    // Of the page, by the keyboard; animated as it comes and goes
    readonly property real _covered: Math.max(0, fullHeight - parent.height)
    // As high as the keyboard was, for each orientation
    property real _portraitKeyboard: 0
    property real _landscapeKeyboard: 0
    readonly property real _wanted: (landscape ? _landscapeKeyboard : _portraitKeyboard) || fullHeight * 0.4
    // The keyboard is on its way up again: the ribbon stays until it is there
    property bool _handingOver
    property real _height: open || _handingOver ? _wanted : 0
    readonly property real _panelHeight: _beside ? height - row.height
                                         : _searching ? Math.min(_wanted, Math.max(0, parent.height * 0.6 - row.height))
                                                      : Math.max(0, _height - _covered)

    signal aboutToTurn()
    signal pageWanted(string command)
    signal mobileViewWanted(bool on)

    function show(tab) {
        selection.finishWord()
        if (landscape && !open)
            aboutToTurn()
        _values = null
        _finding = false
        if (tab)
            _tab = tab
        else if (_tabs.indexOf(_tab) < 0)
            _tab = _tabs[_tabs.length - 1]
        open = true
        selection.stopTyping()
    }

    function tabName(tab) {
        switch (tab) {
        case "home": return qsTr("Home")
        case "insert": return qsTr("Insert")
        case "table": return qsTr("Table")
        case "picture": return qsTr("Picture")
        case "layout": return qsTr("Layout")
        //: The ribbon's tab with footnotes, endnotes and the table of contents
        case "references": return qsTr("References")
        //: The ribbon's tab with the mobile view, the headings and the word count
        case "view": return qsTr("View")
        //: The ribbon's tab while writing in a header or footer
        case "header": return qsTr("Header")
        //: The ribbon's tab of a PDF: highlight, pen, text boxes
        case "annotate": return qsTr("Annotate")
        //: The ribbon's tab of a presentation: new slide, move, hide, delete, layout
        case "slides": return qsTr("Slides")
        }
        return tab
    }

    // A copy that takes a whole line, for the search's list
    function _line(command) {
        var copy = {}
        for (var key in command)
            copy[key] = command[key]
        copy.columns = 8
        return copy
    }

    function _found(text) {
        var wanted = text.trim().toLowerCase()
        if (!wanted)
            return []
        return _all.filter(function (command) {
            // Those of this kind of document only (commands() has them)
            return (command.text.toLowerCase().indexOf(wanted) >= 0 || command.group.toLowerCase().indexOf(wanted) >= 0)
        }).map(_line)
    }

    function close(typing) {
        if (!open)
            return
        if (landscape)
            aboutToTurn()
        _handingOver = typing && !landscape
        open = false
        _values = null
        _finding = false
        if (typing)
            selection.startTyping()
        if (_handingOver)
            handOver.restart()
    }

    function run(command, value) {
        selection.finishWord()
        if (command.type === DocumentController.Page) {
            pageWanted(command.name)
            return
        }
        if (command.name === "mobileView") {
            mobileViewWanted(value)
            return
        }
        if (_markColors[command.name] && value) {
            var colors = _markColors
            colors[command.name] = value
            _markColors = colors
        }
        document.run(command.name, value)
        // The new table is there to be changed
        if (command.name === "insertTable") {
            _values = null
            _finding = false
            _tab = "table"
        }
    }

    function _groups(commands) {
        var groups = []
        for (var i = 0; i < commands.length; ++i) {
            if (!groups.length || groups[groups.length - 1].name !== commands[i].group)
                groups.push({ name: commands[i].group, commands: [] })
            groups[groups.length - 1].commands.push(commands[i])
        }
        return groups
    }

    // Those of the kind of document that is open
    property var _all: document.commands("")
    readonly property int _kind: document.kind
    on_KindChanged: _all = document.commands("")

    function _commands(tab) {
        return _all.filter(function (command) { return command.tab === tab })
    }

    function _command(name) {
        for (var i = 0; i < _all.length; ++i) {
            if (_all[i].name === name)
                return _all[i]
        }
        return null
    }

    x: parent.width - width
    y: _beside ? 0 : parent.height - height * _up
    width: _beside ? Math.round(parent.width * 0.45) : parent.width
    height: _beside ? parent.height : row.height + _panelHeight
    visible: _beside || _up > 0

    property real _up: shown ? 1 : 0

    Behavior on _up { NumberAnimation { duration: 200; easing.type: Easing.InOutQuad } }
    Behavior on _height { NumberAnimation { duration: 200; easing.type: Easing.InOutQuad } }

    on_CoveredChanged: {
        // Not while a search has it: some keyboards are lower then
        if (!open && !_handingOver && selection.typing) {
            if (landscape)
                _landscapeKeyboard = Math.max(_landscapeKeyboard, _covered)
            else
                _portraitKeyboard = Math.max(_portraitKeyboard, _covered)
        }
        if (_handingOver && _covered >= _wanted - 1)
            _handingOver = false
    }
    onFormatShownChanged: if (!formatShown) close(false)
    // The table's tab goes with the table
    on_TabsChanged: if (_tabs.indexOf(_tab) < 0) _tab = _pdf ? "annotate" : "home"
    // A picture just put in, from Insert, is there to be changed
    on_PictureChanged: if (_picture && open && _tab === "insert" && !_values) _tab = "picture"
    // And a header or footer, to close it again
    on_InHeaderChanged: if (_inHeader && open && _tab === "insert" && !_values) _tab = "header"
    // And a note, to go back to the text from it
    on_InNoteChanged: if (_inNote && open && !_values) _tab = "references"

    // No keyboard came: a real one, perhaps
    Timer {
        id: handOver

        interval: 1000
        onTriggered: ribbon._handingOver = false
    }

    PanelBackground {
        anchors.fill: parent
        position: ribbon._beside ? Dock.Right : Dock.Bottom
    }

    // So that taps don't go through to the page
    MouseArea {
        anchors.fill: parent
    }

    Item {
        id: row

        width: parent.width
        height: Theme.itemSizeSmall

        BackgroundItem {
            id: opener

            width: visible ? row.height : 0
            height: row.height
            visible: ribbon.formatShown
            highlighted: down || ribbon.open
            onClicked: {
                if (ribbon.open)
                    ribbon.close(true)
                else
                    ribbon.show()
            }

            Icon {
                anchors.centerIn: parent
                width: Theme.iconSizeSmall
                height: width
                sourceSize: Qt.size(width, height)
                source: Qt.resolvedUrl("../icons/ribbon.png")
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
            }
        }

        // What suits the selection comes first
        SilicaFlickable {
            id: buttons

            anchors {
                left: opener.right
                right: history.left
            }
            height: row.height
            clip: true
            contentWidth: content.width
            flickableDirection: Flickable.HorizontalFlick

            Connections {
                target: ribbon.document
                onSelectionChanged: if (buttons.selected !== ribbon.document.hasSelection) buttons.contentX = 0
            }
            property bool selected: ribbon.document.hasSelection

            Row {
                id: content

                Repeater {
                    model: ribbon._pdf ? ["copy", "markHighlight", "markUnderline", "markStrikeout", "pen", "eraser", "textBox", "deleteAnnotation"]
                           : ribbon._presentation ? ["pictureTab", "tableTab", "cut", "copy", "paste", "bold", "italic", "underline", "bullets", "numbers", "addSlide", "pasteLast", "selectAll"]
                                       : ["headerTab", "pictureTab", "tableTab", "cut", "copy", "paste", "bold", "italic", "underline", "bullets", "numbers", "style", "pasteLast", "selectAll"]

                    Loader {
                        id: button

                        readonly property string name: modelData
                        readonly property var command: ribbon._command(name)
                        readonly property bool selected: ribbon.document.hasSelection
                        readonly property bool possible: name.indexOf("paste") < 0
                                                         || (Clipboard.hasText && (selected || ribbon.document.hasCursor))
                        readonly property string text: name === "tableTab" ? ribbon.tabName("table")
                                                       : name === "pictureTab" ? ribbon.tabName("picture")
                                                       : name === "headerTab" ? ribbon.tabName("header")
                                                       : name === "cut" ? qsTr("Cut") : name === "copy" ? qsTr("Copy")
                                                       : name === "selectAll" ? qsTr("Select all")
                                                       : name === "style" ? TextFormats.valueText(name, ribbon.document.format.style)
                                                                          : qsTr("Paste")

                        function run() {
                            var document = ribbon.document
                            ribbon.selection.finishWord()
                            switch (name) {
                            case "cut": document.cut(); break
                            case "copy": document.copy(); break
                            case "selectAll": document.selectAll(); break
                            case "style":
                                if (!ribbon.open)
                                    ribbon.show()
                                ribbon._values = command
                                break
                            case "tableTab":
                                ribbon.show("table")
                                break
                            case "pictureTab":
                                ribbon.show("picture")
                                break
                            case "headerTab":
                                ribbon.show("header")
                                break
                            default:
                                ribbon.selection.reveal()
                                document.paste(Clipboard.text)
                            }
                        }

                        // The clipboard's, and the style, are only a text
                        Component {
                            id: textButton

                            BackgroundItem {
                                width: name.implicitWidth + 2 * Theme.paddingMedium
                                height: row.height
                                enabled: button.possible
                                onClicked: button.run()

                                Label {
                                    id: name

                                    anchors.centerIn: parent
                                    font.pixelSize: Theme.fontSizeSmall
                                    color: !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                                           : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                                    text: button.text
                                }
                            }
                        }

                        Component {
                            id: commandButton

                            RibbonItem {
                                command: button.command
                                current: ribbon.commandStates[command.name]
                                columnWidth: row.height
                                onRun: ribbon.run(command, value)
                                // A PDF's marks in the colour of the last time; the ribbon has the others
                                onWanted: {
                                    if (ribbon._markColors[command.name]) {
                                        ribbon.run(command, ribbon._markColors[command.name])
                                        return
                                    }
                                    if (!ribbon.open)
                                        ribbon.show()
                                    ribbon._values = command
                                }
                            }
                        }

                        active: name === "tableTab" ? ribbon.formatShown && ribbon._inTable
                                : name === "pictureTab" ? ribbon.formatShown && ribbon._picture
                                : name === "headerTab" ? ribbon.formatShown && ribbon._inHeader
                                : name === "selectAll" ? true
                                : name === "copy" ? selected
                                : !ribbon.editing ? false
                                : name === "cut" || name === "paste" ? selected
                                : name === "pasteLast" ? !selected
                                                       : ribbon.formatShown
                        visible: active
                        sourceComponent: command && name !== "style" ? commandButton : textButton
                    }
                }
            }
        }

        Row {
            id: history

            anchors.right: parent.right
            visible: ribbon.editing
            width: visible ? implicitWidth : 0

            Repeater {
                model: ["undo", "redo"]

                BackgroundItem {
                    width: row.height
                    height: row.height
                    enabled: modelData === "undo" ? ribbon.document.canUndo : ribbon.document.canRedo
                    onClicked: {
                        ribbon.selection.finishWord()
                        ribbon.selection.reveal()
                        if (modelData === "undo")
                            ribbon.document.undo()
                        else
                            ribbon.document.redo()
                    }

                    Icon {
                        anchors.centerIn: parent
                        width: Theme.iconSizeSmall
                        height: width
                        sourceSize: Qt.size(width, height)
                        source: Qt.resolvedUrl("../icons/" + modelData + ".png")
                        color: !parent.enabled ? Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                               : parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: 1
            anchors.bottom: parent.bottom
            visible: ribbon._panelHeight > 0
            color: Theme.rgba(Theme.primaryColor, 0.15)
        }
    }

    Item {
        id: panel

        anchors.top: row.bottom
        width: parent.width
        height: ribbon._panelHeight
        clip: true
        visible: height > 0

        // The tabs, or the search for a command
        Item {
            id: tabRow

            width: parent.width
            height: Theme.itemSizeSmall
            visible: !ribbon._values

            BackgroundItem {
                id: findButton

                width: Theme.itemSizeSmall
                height: parent.height
                onClicked: {
                    ribbon._finding = !ribbon._finding
                    if (ribbon._finding) {
                        finder.text = ""
                        finder.forceActiveFocus()
                    } else {
                        finder.focus = false
                    }
                }

                Icon {
                    anchors.centerIn: parent
                    width: Theme.iconSizeSmall
                    height: width
                    sourceSize: Qt.size(width, height)
                    source: Qt.resolvedUrl("../icons/" + (ribbon._finding ? "back" : "search") + ".png")
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
            }

            SearchField {
                id: finder

                anchors {
                    left: findButton.right
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }
                visible: ribbon._finding
                canHide: false
                placeholderText: qsTr("Find a command")
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }

            Row {
                anchors {
                    left: findButton.right
                    top: parent.top
                    bottom: parent.bottom
                }
                visible: !ribbon._finding

                Repeater {
                    model: ribbon._tabs

                    BackgroundItem {
                        readonly property bool current: modelData === ribbon._tab

                        width: tabLabel.implicitWidth + 2 * Theme.paddingLarge
                        height: parent.height
                        onClicked: ribbon._tab = modelData

                        Label {
                            id: tabLabel

                            anchors.centerIn: parent
                            color: parent.current || parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                            text: ribbon.tabName(modelData)
                        }

                        Rectangle {
                            anchors {
                                left: tabLabel.left
                                right: tabLabel.right
                                bottom: parent.bottom
                                bottomMargin: Theme.paddingSmall
                            }
                            height: Math.max(2, Theme.paddingSmall / 2)
                            visible: parent.current
                            color: Theme.highlightColor
                        }
                    }
                }
            }
        }

        // One tab after the other, to swipe between
        SilicaListView {
            id: tabs

            anchors {
                top: tabRow.bottom
                bottom: parent.bottom
            }
            width: parent.width
            visible: !ribbon._values && !ribbon._finding
            clip: true
            orientation: ListView.Horizontal
            snapMode: ListView.SnapOneItem
            highlightRangeMode: ListView.StrictlyEnforceRange
            // A tapped tab comes at once
            highlightMoveDuration: 200
            highlightMoveVelocity: -1
            boundsBehavior: Flickable.StopAtBounds
            model: ribbon._tabs
            currentIndex: Math.max(0, ribbon._tabs.indexOf(ribbon._tab))
            onMovementEnded: ribbon._tab = ribbon._tabs[currentIndex]

            delegate: SilicaFlickable {
                id: tab

                readonly property string name: modelData

                width: tabs.width
                height: tabs.height
                contentHeight: groups.height + Theme.paddingMedium
                clip: true

                Column {
                    id: groups

                    width: parent.width

                    Repeater {
                        model: ribbon._groups(ribbon._commands(tab.name))

                        Column {
                            id: group

                            readonly property var commands: modelData.commands

                            width: parent.width

                            Label {
                                x: Theme.horizontalPageMargin
                                width: parent.width - 2 * x
                                height: implicitHeight + Theme.paddingSmall
                                horizontalAlignment: Text.AlignRight
                                verticalAlignment: Text.AlignBottom
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.highlightColor
                                text: modelData.name
                            }

                            Flow {
                                x: Theme.paddingSmall
                                width: parent.width - 2 * x

                                Repeater {
                                    model: group.commands

                                    RibbonItem {
                                        command: modelData
                                        current: ribbon.commandStates[modelData.name]
                                        columnWidth: Math.floor(parent.width / 8)
                                        onRun: ribbon.run(command, value)
                                        onWanted: ribbon._values = command
                                    }
                                }
                            }
                        }
                    }
                }

                VerticalScrollDecorator {}
            }
        }

        SilicaListView {
            id: found

            anchors {
                top: tabRow.bottom
                bottom: parent.bottom
            }
            width: parent.width
            visible: !ribbon._values && ribbon._finding
            clip: true
            model: ribbon._finding ? ribbon._found(finder.text) : []

            delegate: RibbonItem {
                x: Theme.paddingSmall
                command: modelData
                current: ribbon.commandStates[modelData.name]
                columnWidth: Math.floor((found.width - 2 * Theme.paddingSmall) / 8)
                onRun: ribbon.run(command, value)
                onWanted: {
                    finder.focus = false
                    ribbon._values = command
                }
            }

            ViewPlaceholder {
                enabled: ribbon._finding && finder.text.trim() !== "" && found.count === 0
                text: qsTr("No command found")
            }

            VerticalScrollDecorator {}
        }

        Loader {
            id: values

            anchors.fill: parent
            active: !!ribbon._values
            sourceComponent: RibbonValues {
                command: ribbon._values
                value: ribbon._values.name === "firstLine" ? TextFormats.firstLine(ribbon.commandStates.firstLine.value)
                       : ribbon._values.name === "insertTable" ? ""
                                                           : ribbon.commandStates[ribbon._values.name].value
                document: ribbon.document
                onChosen: ribbon.run(command, value)
                onBack: ribbon._values = null
            }
        }
    }
}
