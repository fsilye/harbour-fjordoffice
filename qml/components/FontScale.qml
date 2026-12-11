// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    FontScale (singleton) - how much larger than normal the user's system text
    size is (Settings > Display > Text size: Normal, Large, Huge, Gigantic).

    Silica's Theme.fontSize* values follow that setting, while the
    Theme.fontSize*Base values do not, so their ratio is the scale factor.
    Use it to grow fixed-size things (icons, row heights) along with the text
    and to adjust layout when the text is very large. The category is only an
    estimate: never hide content with it.

    Properties (all read-only):
        factor (real)   - 1.0 at Normal; larger for bigger text.
        category (int)  - FontScale.normal, .large, .huge or .gigantic,
                          estimated from factor.
        normal, large, huge, gigantic (int) - the category values, in order.

    Example:
        LineIcon { name: "team"; size: Theme.iconSizeMedium * FontScale.factor }
        Label { wrapMode: FontScale.category >= FontScale.huge ? Text.Wrap : Text.NoWrap }
*/
pragma Singleton
import QtQuick 2.0
import Sailfish.Silica 1.0

QtObject {
    readonly property int normal: 0
    readonly property int large: 1
    readonly property int huge: 2
    readonly property int gigantic: 3

    // Older Sailfish OS versions have no Base sizes; treat them as Normal.
    readonly property real factor: Theme.fontSizeMediumBase > 0
                                   ? Theme.fontSizeMedium / Theme.fontSizeMediumBase : 1.0

    readonly property int category: factor < 1.1 ? normal
                                  : factor < 1.3 ? large
                                  : factor < 1.6 ? huge
                                  : gigantic
}
