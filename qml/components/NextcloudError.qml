// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    NextcloudError - what went wrong with Nextcloud (nextcloud, nextcloudFiles), as a wrapped
    paragraph inside the page margins; empty and hidden when nothing did.

    Properties: those of Label, and
        files (bool) - also the folder list's and the fetched file's errors. Default true.

    Example:
        Column { width: parent.width; NextcloudError {} }
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Label {
    property bool files: true

    function accountText(error, detail) {
        switch (error) {
        case NextcloudAccount.NoError: return ""
        case NextcloudAccount.BadAddress: return qsTr("Enter the address of your Nextcloud, such as cloud.example.com. It must use https.")
        case NextcloudAccount.Unreachable: return qsTr("Can't reach the server: %1").arg(detail)
        case NextcloudAccount.NotNextcloud: return qsTr("There is no Nextcloud login at this address.")
        case NextcloudAccount.TimedOut: return qsTr("The login wasn't completed in time. Try again.")
        case NextcloudAccount.Refused: return qsTr("Nextcloud didn't allow access.")
        case NextcloudAccount.Expired: return qsTr("Nextcloud no longer accepts the login. Log in again in Settings.")
        default: return qsTr("Can't log in to Nextcloud")
        }
    }

    function filesText(error, detail) {
        switch (error) {
        case NextcloudFiles.NoError: return ""
        case NextcloudFiles.ReadFailed: return qsTr("Can't read the folder: %1").arg(detail)
        case NextcloudFiles.FetchFailed: return qsTr("Can't fetch the file: %1").arg(detail)
        case NextcloudFiles.NoSpace: return qsTr("Not enough space on the phone")
        default: return qsTr("Can't read the folder")
        }
    }

    x: Theme.horizontalPageMargin
    width: (parent ? parent.width : implicitWidth) - 2 * Theme.horizontalPageMargin
    wrapMode: Text.Wrap
    color: Theme.errorColor
    text: accountText(nextcloud.error, nextcloud.errorDetail)
          || (files ? filesText(nextcloudFiles.error, nextcloudFiles.errorDetail) : "")
    visible: text.length > 0
}
