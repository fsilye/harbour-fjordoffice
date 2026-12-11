// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    PasswordRequest - asks for the password of a document that can't be opened without. Place it in
    a full-width Column. It takes the keyboard when it becomes visible.

    Properties:
        wrong (bool) - the last one didn't open it

    Signals:
        entered(string password)

    Functions:
        clear() - forgets what was typed
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

Column {
    id: root

    property bool wrong

    signal entered(string password)

    function clear() {
        field.text = ""
    }

    function _enter() {
        if (field.text.length === 0)
            return
        field.focus = false
        entered(field.text)
    }

    spacing: Theme.paddingLarge
    onVisibleChanged: {
        if (visible) {
            field.forceActiveFocus()
            field.selectAll()
        }
    }

    ParagraphLabel {
        text: qsTr("The document needs a password")
        font.pixelSize: Theme.fontSizeLarge
    }

    PasswordField {
        id: field

        // Until it is changed
        property string refused

        width: parent.width
        errorHighlight: root.wrong && text === refused
        label: errorHighlight ? qsTr("Wrong password") : qsTr("Password")
        placeholderText: qsTr("Password")
        EnterKey.enabled: text.length > 0
        EnterKey.iconSource: "image://theme/icon-m-enter-accept"
        EnterKey.onClicked: root._enter()

        Connections {
            target: root
            onWrongChanged: if (root.wrong) field.refused = field.text
        }
    }

    Button {
        anchors.horizontalCenter: parent.horizontalCenter
        enabled: field.text.length > 0
        text: qsTr("Open")
        onClicked: root._enter()
    }
}
