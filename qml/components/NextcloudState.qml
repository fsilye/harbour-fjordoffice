// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    NextcloudState - how a document from Nextcloud stands (nextcloudSync), in words.

    Functions:
        text(path) (string) - e.g. "Saved in Nextcloud", "Not in Nextcloud yet: no network";
            "" for a file that isn't from Nextcloud.

    Example:
        NextcloudState { id: syncState }
        Label { text: syncState.text(page.path) }
*/
import QtQuick 2.6
import FjordOffice 1.0

QtObject {
    function problemText(problem, detail) {
        switch (problem) {
        case NextcloudSync.Offline: return qsTr("no connection (%1)").arg(detail)
        case NextcloudSync.LoggedOut: return qsTr("log in to the same Nextcloud account in Settings")
        case NextcloudSync.NoSpaceOnServer: return qsTr("not enough space in Nextcloud")
        case NextcloudSync.Locked: return qsTr("someone has it open in Nextcloud")
        case NextcloudSync.NotAllowed: return qsTr("no permission to change it")
        case NextcloudSync.Failed: return qsTr("error %1").arg(detail)
        default: return ""
        }
    }

    function text(path) {
        // Read again when anything changes
        if (nextcloudSync.revision < 0)
            return ""
        switch (nextcloudSync.state(path)) {
        case NextcloudSync.Synced: return qsTr("Saved in Nextcloud")
        case NextcloudSync.Uploading: return qsTr("Saving in Nextcloud")
        case NextcloudSync.Pending:
            var problem = problemText(nextcloudSync.problem(path), nextcloudSync.problemDetail(path))
            return problem.length > 0 ? qsTr("Not in Nextcloud yet: %1").arg(problem) : qsTr("Not in Nextcloud yet")
        case NextcloudSync.Conflict: return qsTr("Changed in Nextcloud too: choose what to keep")
        case NextcloudSync.Outdated: return qsTr("There is a newer version in Nextcloud")
        default: return ""
        }
    }
}
