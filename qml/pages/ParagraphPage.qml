// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The format of the paragraphs at the cursor or of the selected text, to change: style, list,
// alignment, spacing, first line and direction. Each change is made at once.
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0
import "../components"

Page {
    id: page

    readonly property var format: openDocument.format

    function listName() {
        if (format.list === DocumentController.Bullets)
            return qsTr("Bullets")
        if (format.list === DocumentController.Numbers)
            return qsTr("Numbers")
        return qsTr("No list")
    }

    allowedOrientations: Orientation.All

    // Editing stopped, or the document went
    onFormatChanged: if (!format.known && status === PageStatus.Active) pageStack.pop()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width

            PageHeader {
                title: qsTr("Paragraph")
            }

            ValueButton {
                label: qsTr("Style")
                value: page.format.style ? TextFormats.styleName(page.format.style) : qsTr("Several styles")
                onClicked: pageStack.push(Qt.resolvedUrl("StylePage.qml"))
            }

            ComboBox {
                label: qsTr("Alignment")
                currentIndex: [DocumentController.AlignLeft, DocumentController.AlignCenter, DocumentController.AlignRight,
                               DocumentController.AlignJustify].indexOf(page.format.align)

                menu: ContextMenu {
                    MenuItem {
                        text: qsTr("Left")
                        onClicked: openDocument.setAlign(DocumentController.AlignLeft)
                    }
                    MenuItem {
                        text: qsTr("Centre")
                        onClicked: openDocument.setAlign(DocumentController.AlignCenter)
                    }
                    MenuItem {
                        text: qsTr("Right")
                        onClicked: openDocument.setAlign(DocumentController.AlignRight)
                    }
                    MenuItem {
                        text: qsTr("Justified")
                        onClicked: openDocument.setAlign(DocumentController.AlignJustify)
                    }
                }
            }

            SectionHeader {
                text: qsTr("List")
            }

            ValueButton {
                label: qsTr("List")
                value: page.listName()
                onClicked: pageStack.push(Qt.resolvedUrl("ListPage.qml"))
            }

            ActionItem {
                text: qsTr("Restart numbering")
                visible: page.format.list === DocumentController.Numbers
                onClicked: openDocument.restartNumbering()
            }

            ActionItem {
                text: qsTr("Continue numbering")
                visible: page.format.list === DocumentController.Numbers
                onClicked: openDocument.continueNumbering()
            }

            // In a list: its level
            ActionItem {
                text: qsTr("More indent")
                onClicked: openDocument.indent(true)
            }

            ActionItem {
                text: qsTr("Less indent")
                onClicked: openDocument.indent(false)
            }

            SectionHeader {
                text: qsTr("Spacing")
            }

            ComboBox {
                id: lineSpacing

                readonly property real current: Math.round(page.format.lineSpacing * 100) / 100
                readonly property var values: TextFormats.withValue(TextFormats.lineSpacings, current)

                label: qsTr("Line spacing")
                currentIndex: values.indexOf(current)

                menu: ContextMenu {
                    Repeater {
                        model: lineSpacing.values

                        MenuItem {
                            text: Number(modelData).toLocaleString(Qt.locale(), "f", 2).replace(/\D?0+$/, "")
                            onClicked: openDocument.setLineSpacing(modelData)
                        }
                    }
                }
            }

            ComboBox {
                id: spaceBefore

                readonly property real current: Math.round(page.format.spaceBefore)
                readonly property var values: TextFormats.withValue(TextFormats.spaces, current)

                label: qsTr("Space before")
                currentIndex: values.indexOf(current)

                menu: ContextMenu {
                    Repeater {
                        model: spaceBefore.values

                        MenuItem {
                            //: Points, the size of type
                            text: qsTr("%1 pt").arg(modelData)
                            onClicked: openDocument.setSpaceBefore(modelData)
                        }
                    }
                }
            }

            ComboBox {
                id: spaceAfter

                readonly property real current: Math.round(page.format.spaceAfter)
                readonly property var values: TextFormats.withValue(TextFormats.spaces, current)

                label: qsTr("Space after")
                currentIndex: values.indexOf(current)

                menu: ContextMenu {
                    Repeater {
                        model: spaceAfter.values

                        MenuItem {
                            text: qsTr("%1 pt").arg(modelData)
                            onClicked: openDocument.setSpaceAfter(modelData)
                        }
                    }
                }
            }

            ComboBox {
                label: qsTr("First line")
                currentIndex: page.format.firstLine > 0 ? 1 : page.format.firstLine < 0 ? 2 : 0

                menu: ContextMenu {
                    MenuItem {
                        text: qsTr("No indent")
                        onClicked: openDocument.setFirstLine(0)
                    }
                    MenuItem {
                        text: qsTr("Indented")
                        onClicked: openDocument.setFirstLine(TextFormats.firstLineIndent)
                    }
                    MenuItem {
                        text: qsTr("Hanging")
                        onClicked: openDocument.setFirstLine(-TextFormats.firstLineIndent)
                    }
                }
            }

            TextSwitch {
                automaticCheck: false
                checked: !!page.format.rtl
                text: qsTr("Right to left")
                description: qsTr("For languages such as Arabic and Hebrew")
                onClicked: openDocument.setRtl(!checked)
            }
        }

        VerticalScrollDecorator {}
    }
}
