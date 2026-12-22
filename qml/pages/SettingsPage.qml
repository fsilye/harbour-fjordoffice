// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's settings: for now the Nextcloud account (nextcloud), whose documents open from the
// start page's pulley menu.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Settings")
            }

            SectionHeader {
                text: qsTr("Nextcloud")
            }

            ParagraphLabel {
                visible: !nextcloud.loggedIn
                text: qsTr("Open documents stored in your Nextcloud. They open read-only: FjordOffice doesn't change them on the server yet.")
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            DetailItem {
                visible: nextcloud.loggedIn
                label: qsTr("Logged in as")
                value: nextcloud.displayName
            }

            DetailItem {
                visible: nextcloud.loggedIn
                label: qsTr("Server")
                value: nextcloud.host
            }

            NextcloudError {
                files: false
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: !nextcloud.loggedIn
                text: qsTr("Log in")
                onClicked: pageStack.push(Qt.resolvedUrl("NextcloudLoginPage.qml"))
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: nextcloud.loggedIn
                text: qsTr("Open from Nextcloud")
                onClicked: pageStack.push(Qt.resolvedUrl("NextcloudFilesPage.qml"))
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: nextcloud.loggedIn
                text: qsTr("Log out")
                onClicked: Remorse.popupAction(page, qsTr("Logged out"), function() { nextcloud.logout() })
            }
        }

        VerticalScrollDecorator {}
    }
}
