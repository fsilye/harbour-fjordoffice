// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A document from Nextcloud was changed there too, after it was fetched (nextcloudSync's
// Conflict): the user chooses what to keep. Nothing is lost until they do: their changes stay on
// the phone, and the version in Nextcloud stays as it is.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    // The copy on the phone
    property string path
    // The user wants the version in Nextcloud: the document page drops the changes and fetches it
    signal useNextcloud()

    readonly property string name: nextcloudSync.remotePath(path).split("/").pop()

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                title: qsTr("Changed in two places")
                description: page.name
            }

            ParagraphLabel {
                text: qsTr("Someone changed %1 in Nextcloud after you opened it. Your changes are kept on the phone, and the version in Nextcloud is as it was. Choose what to keep.")
                      .arg(page.name)
            }

            ButtonLayout {
                preferredWidth: Theme.buttonWidthLarge

                Button {
                    ButtonLayout.newLine: true
                    text: qsTr("Keep both")
                    onClicked: {
                        nextcloudSync.keepBoth(page.path)
                        pageStack.pop()
                    }
                }
                Button {
                    ButtonLayout.newLine: true
                    text: qsTr("Replace the one in Nextcloud")
                    onClicked: Remorse.popupAction(page, qsTr("Replacing"), function() {
                        nextcloudSync.replace(page.path)
                        pageStack.pop()
                    })
                }
                Button {
                    ButtonLayout.newLine: true
                    text: qsTr("Use the one in Nextcloud")
                    onClicked: Remorse.popupAction(page, qsTr("Your changes discarded"), function() {
                        page.useNextcloud()
                    })
                }
            }

            ParagraphLabel {
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("Keep both: your version is saved beside the other one, as %1. Replace: the other changes are lost. Use the one in Nextcloud: your changes are lost.")
                      .arg(nextcloudSync.conflictNameNow(page.name))
            }

            ParagraphLabel {
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("You can also decide later: go back, and the document waits on the start page.")
            }
        }

        VerticalScrollDecorator {}
    }
}
