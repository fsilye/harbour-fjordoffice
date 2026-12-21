// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Ribbon - everything to do with the text, at the bottom of the page. A row above the keyboard has
    what is used most; its first button opens the ribbon, which takes the keyboard's place, so the
    document stays where it is and shows each change at once. In landscape the ribbon is beside the
    document. Viewing, the row has only copy and select all.

    Properties:
        document (DocumentController)
        selection (TextSelection) - which has the keyboard
        shown (bool)
        fullHeight (real) - the page's height without the keyboard
        landscape (bool)
        open (bool) - the ribbon, not only the row
        bottomSpace, sideSpace (real) - what it takes of the page

    Functions:
        close(bool typing) - typing: the keyboard comes in its place

    Signals:
        aboutToTurn() - the document is getting another width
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
    readonly property bool _searching: values.item !== null && values.item.searching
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

    function show() {
        selection.finishWord()
        if (landscape)
            aboutToTurn()
        _values = null
        open = true
        selection.stopTyping()
    }

    function close(typing) {
        if (!open)
            return
        if (landscape)
            aboutToTurn()
        _handingOver = typing && !landscape
        open = false
        _values = null
        if (typing)
            selection.startTyping()
        if (_handingOver)
            handOver.restart()
    }

    function run(command, value) {
        selection.finishWord()
        document.run(command.name, value)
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

    readonly property var _home: document.commands("home")

    function _command(name) {
        for (var i = 0; i < _home.length; ++i) {
            if (_home[i].name === name)
                return _home[i]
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
                    model: ["cut", "copy", "paste", "bold", "italic", "underline", "bullets", "numbers", "style", "pasteLast", "selectAll"]

                    Loader {
                        id: button

                        readonly property string name: modelData
                        readonly property var command: ribbon._command(name)
                        readonly property bool selected: ribbon.document.hasSelection
                        readonly property bool possible: name.indexOf("paste") < 0
                                                         || (Clipboard.hasText && (selected || ribbon.document.hasCursor))
                        readonly property string text: name === "cut" ? qsTr("Cut") : name === "copy" ? qsTr("Copy")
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
                            }
                        }

                        active: name === "selectAll" ? true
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

        SilicaFlickable {
            id: tab

            anchors.fill: parent
            contentHeight: groups.height + Theme.paddingMedium
            visible: !ribbon._values

            Column {
                id: groups

                width: parent.width

                Repeater {
                    model: ribbon._groups(ribbon._home)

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

        Loader {
            id: values

            anchors.fill: parent
            active: !!ribbon._values
            sourceComponent: RibbonValues {
                command: ribbon._values
                value: ribbon._values.name === "firstLine" ? TextFormats.firstLine(ribbon.commandStates.firstLine.value)
                                                           : ribbon.commandStates[ribbon._values.name].value
                document: ribbon.document
                onChosen: ribbon.run(command, value)
                onBack: ribbon._values = null
            }
        }
    }
}
