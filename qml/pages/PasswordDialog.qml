// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A password for the open document, from the next saving on.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog

    allowedOrientations: Orientation.All
    canAccept: password.text.length > 0 && password.text === repeated.text
    onAccepted: openDocument.setPassword(password.text)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content

            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                acceptText: qsTr("Set")
                title: openDocument.hasPassword ? qsTr("Change password") : qsTr("Set password")
            }

            ParagraphLabel {
                text: qsTr("The document can be opened only with the password once it is saved. If the password is lost, so is the document.")
            }

            PasswordField {
                id: password

                width: parent.width
                label: qsTr("Password")
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: repeated.focus = true
            }

            PasswordField {
                id: repeated

                width: parent.width
                label: text.length > 0 && text !== password.text ? qsTr("Not the same password") : qsTr("The password again")
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: if (dialog.canAccept) dialog.accept()
            }
        }

        VerticalScrollDecorator {}
    }
}
