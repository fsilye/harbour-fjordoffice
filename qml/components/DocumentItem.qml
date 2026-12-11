// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    DocumentItem - a document in a list: its icon, and two lines of text.

    Properties: those of ListItem, and
        kind (string) - as in DocumentIcon
        title (string), description (string)
        faded (bool) - it can't be opened now

    Example:
        DocumentItem { kind: "pdf"; title: "Report.pdf"; description: "Downloads" }
*/
import QtQuick 2.6
import Sailfish.Silica 1.0

ListItem {
    id: item

    property alias kind: icon.kind
    property alias title: titleLabel.text
    property alias description: descriptionLabel.text
    property bool faded

    contentHeight: Math.max(Theme.itemSizeMedium, texts.height + 2 * Theme.paddingSmall)

    DocumentIcon {
        id: icon

        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        highlighted: item.highlighted
        opacity: item.faded ? Theme.opacityLow : 1.0
    }

    Column {
        id: texts

        anchors {
            left: icon.right
            leftMargin: Theme.paddingMedium
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        opacity: item.faded ? Theme.opacityHigh : 1.0

        Label {
            id: titleLabel

            width: parent.width
            truncationMode: TruncationMode.Fade
            color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
        }

        Label {
            id: descriptionLabel

            width: parent.width
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
        }
    }
}
