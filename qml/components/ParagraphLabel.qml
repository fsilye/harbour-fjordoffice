// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    ParagraphLabel - a wrapped paragraph of text inside the page margins.
    Place it in a full-width Column; it fills the column's width minus
    Theme.horizontalPageMargin on both sides.

    Properties: those of Label. Defaults: wrapMode Text.Wrap and
    color Theme.highlightColor.

    Example:
        Column {
            width: parent.width
            ParagraphLabel { text: qsTr("Some explanation.") }
        }
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

Label {
    x: Theme.horizontalPageMargin
    width: (parent ? parent.width : implicitWidth) - 2 * Theme.horizontalPageMargin
    wrapMode: Text.Wrap
    color: Theme.highlightColor
}
