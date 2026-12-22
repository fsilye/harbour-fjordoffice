// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Where a link in the document leads: a web or mail address. For the selected text, the link at
// the cursor, or a new one that shows its address.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog

    property string address // the link's now, if the cursor is in one
    // What the document takes: as TextEdit::isLink. A plain name gets https://, one with an @ mailto:
    readonly property string wanted: {
        var text = field.text.trim()
        if (!text || /\s/.test(text))
            return ""
        if (/^(https?:\/\/|mailto:)\S+$/i.test(text))
            return text
        if (/^[^@:\/]+@[^@:\/]+\.[^@:\/]+$/.test(text))
            return "mailto:" + text
        if (/^[^@:\/]+\.[^@:\/]+/.test(text))
            return "https://" + text
        return ""
    }

    allowedOrientations: Orientation.All
    canAccept: wanted !== ""
    onAccepted: openDocument.run("link", wanted)
    Component.onCompleted: field.forceActiveFocus()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: dialog.address ? qsTr("Change link") : qsTr("Link")
            }

            TextField {
                id: field

                width: parent.width
                label: qsTr("Web or mail address")
                placeholderText: "https://"
                text: dialog.address
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.enabled: dialog.canAccept
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: dialog.accept()
            }

            ParagraphLabel {
                visible: dialog.wanted !== "" && dialog.wanted !== field.text.trim()
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                text: dialog.wanted
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !!dialog.address
                text: qsTr("Remove link")
                onClicked: {
                    openDocument.run("removeLink")
                    pageStack.pop()
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
