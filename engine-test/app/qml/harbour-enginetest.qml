// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

import QtQuick 2.6
import Sailfish.Silica 1.0

ApplicationWindow {
    initialPage: Qt.resolvedUrl("TestPage.qml")
    cover: Component {
        CoverBackground {
            CoverPlaceholder {
                text: "Engine test"
                icon.source: "image://theme/icon-l-document"
            }
        }
    }
    allowedOrientations: defaultAllowedOrientations
}
