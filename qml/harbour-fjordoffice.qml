// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

import QtQuick 2.6
import Sailfish.Silica 1.0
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
