// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0
import "pages"
import "cover"

ApplicationWindow {
    id: window

    // In place of whatever is open above the start page
    function openFile(path) {
        pageStack.completeAnimation()
        pageStack.pop(pageStack.find(function(page) { return page.objectName === "startPage" }), PageStackAction.Immediate)
        pageStack.push(Qt.resolvedUrl("pages/DocumentPage.qml"), { path: path }, PageStackAction.Immediate)
    }

    initialPage: Component { StartPage {} }
    cover: Component { CoverPage {} }
    allowedOrientations: defaultAllowedOrientations

    // Also when the document's page is gone: it saves as it goes
    Connections {
        target: openDocument
        onSaved: {
            switch (result) {
            case DocumentController.Saved:
                Notices.show(otherFile ? qsTr("Saved as %1").arg(fileName) : qsTr("Saved"), Notice.Short)
                break
            case DocumentController.SaveNoSpace:
                Notices.show(qsTr("Not saved: not enough space on the phone. The changes are kept."), Notice.Long)
                break
            case DocumentController.SaveNoAccess:
                Notices.show(qsTr("Not saved: no access to the folder. The changes are kept."), Notice.Long)
                break
            default:
                Notices.show(qsTr("Not saved. The changes are kept."), Notice.Long)
            }
        }
    }

    Connections {
        target: openDocument
        onCopySaved: {
            switch (result) {
            case DocumentController.Saved:
                Notices.show(qsTr("Saved %1").arg(fileName), Notice.Short)
                break
            case DocumentController.SaveNoSpace:
                Notices.show(qsTr("Not saved: not enough space on the phone"), Notice.Long)
                break
            case DocumentController.SaveNoAccess:
                Notices.show(qsTr("Not saved: no access to the folder"), Notice.Long)
                break
            default:
                Notices.show(qsTr("Not saved"), Notice.Long)
            }
        }
    }

    // The login in the web browser is done: back to the app
    Connections {
        target: nextcloud
        onLoginFinished: window.activate()
    }

    // From other apps
    Connections {
        target: fileOpener
        onRequested: {
            if (path.length > 0)
                window.openFile(path)
            window.activate()
        }
    }
}
