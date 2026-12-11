// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

CoverBackground {
    CoverPlaceholder {
        // The open document's name, or the app's
        text: openDocument.state === DocumentController.Ready ? openDocument.fileName : "FjordOffice"
        icon.source: "../images/logo.png"
        icon.width: Theme.iconSizeLarge
        icon.height: Theme.iconSizeLarge
    }
}
