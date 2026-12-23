// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    RibbonValues - the values of a command, in the ribbon's place: fonts, sizes, styles, lists,
    colours, a table's size or its style, a slide's layout, a picture's wrapping, symbols. A tap changes the document at once, and the values stay,
    to try another.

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
    readonly property bool _pdf: command.tab === "annotate"
    readonly property bool fonts: command.name === "font"
    // Columns and rows, as a grid: from where the finger went down to where it is
    readonly property bool tableSize: command.name === "insertTable"
    // Pictures, which the engine draws: as wide as a page, or as a slide
    readonly property bool pictures: command.name === "tableStyle" || command.name === "slideLayout"
    readonly property string previewKind: command.name === "slideLayout" ? "layouts" : "tableStyles"
    readonly property real pictureRatio: command.name === "slideLayout" && document.pageSize.width > 0
                                         ? document.pageSize.height / document.pageSize.width : 210 / 297
    property point _size: Qt.point(-1, -1) // the cell under the finger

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
                text: values.tableSize && values._size.x >= 0
                      //: A table's size: columns by rows
                      ? qsTr("%1 × %2").arg(values._size.x + 1).arg(values._size.y + 1)
                      : values.command.text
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
        readonly property int columns: values.command.name === "symbol" ? 6
                                       : ["size", "lineSpacing"].indexOf(values.command.name) >= 0 ? 4
                                       : values.command.name === "list" ? 2 : 1

        anchors {
            top: heading.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        clip: true
        visible: !values.colors && !values.tableSize && !values.pictures
        cellWidth: Math.floor(width / columns)
        cellHeight: Theme.itemSizeSmall
        currentIndex: -1 // the search field keeps the keyboard
        model: values.colors || values.tableSize || values.pictures ? null : values.options()
        // Where it is now
        Component.onCompleted: {
            for (var i = 0; model && i < model.length; ++i) {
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

    Item {
        id: sizes

        readonly property int columns: 8
        readonly property int rows: 6
        readonly property real cell: Math.min(Math.floor((width - 2 * Theme.horizontalPageMargin) / columns),
                                              Math.floor((height - Theme.paddingLarge) / rows))

        anchors.fill: grid
        visible: values.tableSize

        Grid {
            id: cells

            x: Theme.horizontalPageMargin
            y: Theme.paddingMedium
            columns: sizes.columns

            Repeater {
                model: sizes.columns * sizes.rows

                Item {
                    readonly property bool chosen: index % sizes.columns <= values._size.x
                                                   && Math.floor(index / sizes.columns) <= values._size.y

                    width: sizes.cell
                    height: sizes.cell

                    Rectangle {
                        anchors {
                            fill: parent
                            margins: Theme.paddingSmall / 2
                        }
                        color: parent.chosen ? Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity)
                                             : "transparent"
                        border.width: 1
                        border.color: parent.chosen ? Theme.highlightColor : Theme.rgba(Theme.primaryColor, Theme.opacityLow)
                    }
                }
            }
        }

        MouseArea {
            function cellAt(mouse) {
                var at = mapToItem(cells, mouse.x, mouse.y)
                return Qt.point(Math.max(0, Math.min(sizes.columns - 1, Math.floor(at.x / sizes.cell))),
                                Math.max(0, Math.min(sizes.rows - 1, Math.floor(at.y / sizes.cell))))
            }

            anchors.fill: parent
            preventStealing: true
            onPressed: values._size = cellAt(mouse)
            onPositionChanged: values._size = cellAt(mouse)
            onReleased: {
                var size = cellAt(mouse)
                values._size = Qt.point(-1, -1)
                values.chosen((size.x + 1) + "x" + (size.y + 1))
            }
            onCanceled: values._size = Qt.point(-1, -1)
        }
    }

    SilicaGridView {
        id: gallery

        readonly property var items: values.pictures ? values.document.previews[values.previewKind] || [] : []
        property bool placed

        anchors.fill: grid
        clip: true
        visible: values.pictures
        cellWidth: Math.floor(width / 3)
        cellHeight: Math.round((cellWidth - 2 * Theme.paddingSmall) * values.pictureRatio) + Theme.paddingSmall + Theme.fontSizeExtraSmall * 1.6
        model: items
        Component.onCompleted: if (values.pictures) values.document.askPreviews(values.previewKind, cellWidth - 2 * Theme.paddingSmall)
        // Where it is now, once there is a list
        onCountChanged: {
            for (var i = 0; !placed && i < items.length; ++i) {
                if (items[i].id === values.value) {
                    positionViewAtIndex(i, GridView.Center)
                    placed = true
                }
            }
        }

        delegate: BackgroundItem {
            readonly property bool current: modelData.id === values.value

            width: gallery.cellWidth
            height: gallery.cellHeight
            highlighted: down || current
            onClicked: values.chosen(modelData.id)

            Rectangle {
                id: frame

                x: Theme.paddingSmall - border.width
                y: Theme.paddingSmall - border.width
                width: gallery.cellWidth - 2 * Theme.paddingSmall + 2 * border.width
                height: picture.height + 2 * border.width
                color: "white"
                border.width: parent.current ? Math.max(2, Theme.paddingSmall / 2) : 0
                border.color: Theme.highlightColor

                Image {
                    id: picture

                    x: parent.border.width
                    y: parent.border.width
                    width: gallery.cellWidth - 2 * Theme.paddingSmall
                    height: Math.round(width * values.pictureRatio)
                    source: modelData.source
                    fillMode: Image.PreserveAspectFit
                }
            }

            Label {
                anchors {
                    top: frame.bottom
                    left: frame.left
                    right: frame.right
                }
                font.pixelSize: Theme.fontSizeExtraSmall
                truncationMode: TruncationMode.Fade
                color: parent.highlighted ? Theme.highlightColor : Theme.secondaryColor
                text: values.previewKind === "layouts" ? TextFormats.layoutName(modelData.name) : modelData.name
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: values.pictures && gallery.count === 0
            size: BusyIndicatorSize.Medium
        }

        VerticalScrollDecorator {}
    }

    SilicaFlickable {
        id: palette

        // What the document's own colours are for: they change with its theme
        readonly property bool themed: values.command.name !== "highlight" && !values._pdf && values.document.themeColors.length > 0
        readonly property bool highlights: values.command.name === "highlight" || values.command.name === "markHighlight"

        anchors.fill: grid
        clip: true
        visible: values.colors
        contentHeight: column.height + Theme.paddingMedium

        Column {
            id: column

            width: parent.width

            // A PDF's marks and ink always have a colour
            BackgroundItem {
                width: parent.width
                height: visible ? Theme.itemSizeExtraSmall : 0
                visible: !values._pdf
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
                    { colors: palette.highlights ? TextFormats.highlights : TextFormats.colors, theme: false,
                      columns: palette.highlights ? 5 : 6 }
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
