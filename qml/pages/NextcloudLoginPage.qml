// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Logging in to Nextcloud (nextcloud): the user gives the server's address and logs in as usual in
// the web browser, single sign-on included. FjordOffice notices by itself when that is done and
// comes to the front (harbour-fjordoffice.qml). Opened from Settings; closes itself after the
// login, and leaving it cancels the login. From FjordTalk (the same author).
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property string loginUrl // the login page of the login under way

    function login() {
        loginUrl = ""
        serverField.focus = false
        nextcloud.login(serverField.text)
    }

    allowedOrientations: Orientation.All
    // Not a binding: what the user types must stay
    Component.onCompleted: serverField.text = nextcloud.server
    Component.onDestruction: nextcloud.cancelLogin()

    Connections {
        target: nextcloud
        onBrowserRequested: {
            page.loginUrl = url
            Qt.openUrlExternally(url)
        }
        onLoginFinished: {
            if (page.status === PageStatus.Active)
                pageStack.pop()
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                title: qsTr("Log in to Nextcloud")
            }

            TextField {
                id: serverField

                width: parent.width
                label: qsTr("Nextcloud address")
                placeholderText: "cloud.example.com"
                enabled: !nextcloud.busy
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.enabled: text.trim().length > 0
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: page.login()
            }

            ParagraphLabel {
                text: nextcloud.busy
                      ? qsTr("Complete the login in the web browser. FjordOffice continues by itself when you are done.")
                      : qsTr("The web browser opens your Nextcloud login page. Log in there as you usually do, for example with your work account, and allow access for FjordOffice.")
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Log in")
                enabled: serverField.text.trim().length > 0
                visible: !nextcloud.busy
                onClicked: page.login()
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: nextcloud.busy
                visible: running
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Open browser again")
                visible: nextcloud.busy && page.loginUrl.length > 0
                onClicked: Qt.openUrlExternally(page.loginUrl)
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Cancel")
                visible: nextcloud.busy
                onClicked: nextcloud.cancelLogin()
            }

            NextcloudError {
                files: false
            }
        }

        VerticalScrollDecorator {}
    }
}
