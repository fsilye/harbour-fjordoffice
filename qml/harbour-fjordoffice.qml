// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

import QtQuick 2.6
import Sailfish.Silica 1.0
import "pages"
import "cover"

ApplicationWindow {
    initialPage: Component { StartPage {} }
    cover: Component { CoverPage {} }
    allowedOrientations: defaultAllowedOrientations
}
