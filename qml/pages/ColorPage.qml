// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A colour to choose, or none; the current one is framed. Goes back when one is chosen.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property string title
    property var colors: [] // "RRGGBB"
    property string noneText
    property string current // "RRGGBB", or "" for none

    signal chosen(string color)

    function choose(color) {
        chosen(color)
        pageStack.pop()
    }

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width

            PageHeader {
                title: page.title
            }

            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeSmall
                highlighted: down || !page.current
                onClicked: page.choose("")

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    truncationMode: TruncationMode.Fade
                    color: parent.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: page.noneText
                }
            }

            Grid {
                id: grid

                columns: page.isPortrait ? 3 : 5
                width: parent.width

                Repeater {
                    model: page.colors

                    Rectangle {
                        width: grid.width / grid.columns
                        height: Math.min(width, Theme.itemSizeHuge)
                        color: "#" + modelData

                        Rectangle {
                            anchors {
                                fill: parent
                                margins: Theme.paddingMedium
                            }
                            visible: page.current.toUpperCase() === modelData
                            color: "transparent"
                            border.width: Theme.paddingSmall
                            border.color: Theme.highlightColor
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: page.choose(modelData)
                        }
                    }
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
