// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    RibbonValues - the values of a command, in the ribbon's place: fonts, sizes, styles, lists or
    colours. A tap changes the document at once, and the values stay, to try another.

    Properties:
        command (var) - one of DocumentController.commands(): a choice or a colour
        value - the one it has now
        document (DocumentController)
        searching (bool) - the keyboard writes in the search field (fonts only)

    Signals: chosen(var value), back()
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Item {
    id: values

    property var command
    property var value
    property QtObject document
    readonly property bool searching: search.activeFocus
    readonly property bool colors: command.type === DocumentController.Color
    readonly property bool fonts: command.name === "font"

    signal chosen(var value)
    signal back()

    function options() {
        if (!fonts)
            return TextFormats.options(command.name, document.styles)
        var wanted = search.text.trim().toLowerCase()
        var list = []
        var add = function (names, note) {
            for (var i = 0; i < names.length; ++i) {
                if (!wanted || names[i].toLowerCase().indexOf(wanted) >= 0)
                    list.push({ value: names[i], text: names[i], note: note })
            }
        }
        add(document.documentFonts, qsTr("In this document"))
        add(document.fonts.filter(function (name) { return document.documentFonts.indexOf(name) < 0 }), "")
        return list
    }

    Row {
        id: heading

        width: parent.width
        height: Theme.itemSizeSmall

        BackgroundItem {
            width: values.fonts ? Theme.itemSizeSmall : parent.width
            height: parent.height
            onClicked: values.back()

            Icon {
                id: arrow

                x: (Theme.itemSizeSmall - width) / 2
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeSmall
                height: width
                sourceSize: Qt.size(width, height)
                source: Qt.resolvedUrl("../icons/back.png")
                color: Theme.highlightColor
            }

            Label {
                x: Theme.itemSizeSmall
                width: parent.width - x - Theme.paddingMedium
                anchors.verticalCenter: parent.verticalCenter
                visible: !values.fonts
                truncationMode: TruncationMode.Fade
                color: Theme.highlightColor
                text: values.command.text
            }
        }

        SearchField {
            id: search

            width: parent.width - Theme.itemSizeSmall
            visible: values.fonts
            canHide: false
            placeholderText: values.command.text
            EnterKey.iconSource: "image://theme/icon-m-enter-close"
            EnterKey.onClicked: focus = false
        }
    }

    SilicaGridView {
        id: grid

        // Short values stand beside each other
        readonly property int columns: ["size", "lineSpacing"].indexOf(values.command.name) >= 0 ? 4
                                       : values.command.name === "list" ? 2 : 1

        anchors {
            top: heading.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        clip: true
        visible: !values.colors
        cellWidth: Math.floor(width / columns)
        cellHeight: Theme.itemSizeSmall
        currentIndex: -1 // the search field keeps the keyboard
        model: values.colors ? null : values.options()
        // Where it is now
        Component.onCompleted: {
            for (var i = 0; !values.colors && i < model.length; ++i) {
                if (model[i].value === values.value) {
                    positionViewAtIndex(i, GridView.Center)
                    break
                }
            }
        }

        delegate: BackgroundItem {
            width: grid.cellWidth
            height: grid.cellHeight
            highlighted: down || modelData.value === values.value
            onClicked: values.chosen(modelData.value)

            Label {
                id: name

                x: grid.columns > 2 ? 0 : Theme.horizontalPageMargin
                width: parent.width - x - (note.visible ? note.width + 2 * Theme.horizontalPageMargin : 0)
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: grid.columns > 2 ? Text.AlignHCenter : Text.AlignLeft
                truncationMode: grid.columns > 2 ? TruncationMode.None : TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: modelData.text
            }

            Label {
                id: note

                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                visible: !!text
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
                text: modelData.note || ""
            }
        }

        Label {
            anchors.centerIn: parent
            visible: values.fonts && grid.count === 0
            color: Theme.secondaryHighlightColor
            text: qsTr("No fonts found")
        }

        VerticalScrollDecorator {}
    }

    SilicaFlickable {
        id: palette

        // What the document's own colours are for: they change with its theme
        readonly property bool themed: values.command.name !== "highlight" && values.document.themeColors.length > 0

        anchors.fill: grid
        clip: true
        visible: values.colors
        contentHeight: column.height + Theme.paddingMedium

        Column {
            id: column

            width: parent.width

            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeExtraSmall
                highlighted: down || !values.value
                onClicked: values.chosen("")

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    truncationMode: TruncationMode.Fade
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: values.command.name === "textColor" ? qsTr("Automatic") : qsTr("None")
                }
            }

            Repeater {
                model: values.colors ? [
                    // Each with its shades below it
                    { colors: palette.themed ? values.document.themeColors : [], theme: true, columns: 10 },
                    { colors: values.command.name === "highlight" ? TextFormats.highlights : TextFormats.colors, theme: false,
                      columns: values.command.name === "highlight" ? 5 : 6 }
                ] : []

                Grid {
                    id: swatches

                    readonly property var part: modelData

                    x: Theme.horizontalPageMargin - Theme.paddingSmall / 2
                    width: parent.width - 2 * x
                    columns: part.columns
                    bottomPadding: Theme.paddingMedium
                    visible: part.colors.length > 0

                    Repeater {
                        model: swatches.part.colors

                        MouseArea {
                            // In themeColors the shades follow their colour
                            readonly property int place: swatches.part.theme
                                                         ? index % swatches.columns * (swatches.part.colors.length / swatches.columns)
                                                           + Math.floor(index / swatches.columns)
                                                         : index
                            readonly property string value: swatches.part.colors[place]

                            width: Math.floor(swatches.width / swatches.columns)
                            height: swatches.columns > 6 ? width : Theme.itemSizeExtraSmall
                            onClicked: values.chosen(swatches.part.theme ? "theme:" + place : value)

                            Rectangle {
                                anchors {
                                    fill: parent
                                    margins: Theme.paddingSmall / 2
                                }
                                radius: Theme.paddingSmall / 2
                                color: "#" + parent.value
                                border.width: values.value === parent.value ? Math.max(2, Theme.paddingSmall / 2) : 1
                                border.color: values.value === parent.value ? Theme.highlightColor
                                                                         : Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                            }
                        }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
