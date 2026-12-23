// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's version and origin, with the notices the licences of ONLYOFFICE's code ask for:
// who made the original, that this is a modified version, and where the licence is.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    readonly property string repoUrl: "https://github.com/fsilye/harbour-fjordoffice"

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                title: qsTr("About")
            }

            Image {
                width: Theme.itemSizeHuge * Math.min(FontScale.factor, 1.5)
                height: width
                anchors.horizontalCenter: parent.horizontalCenter
                source: "../images/logo.png"
                sourceSize.width: width
                sourceSize.height: height
            }

            Column {
                width: parent.width

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "FjordOffice"
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeExtraLarge
                }

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Version %1").arg(appVersion)
                    color: Theme.secondaryHighlightColor
                }
            }

            ParagraphLabel {
                text: qsTr("Text documents, spreadsheets, presentations, and PDF, XPS and DjVu files on Sailfish OS. This early version shows documents, edits text documents, presentations and spreadsheets, and annotates and fills in PDFs.")
            }

            SectionHeader {
                text: qsTr("Based on ONLYOFFICE")
            }

            ParagraphLabel {
                text: qsTr("FjordOffice is a modified version of ONLYOFFICE, originally developed by Ascensio System SIA, as modified by the Euro-Office contributors and, since December 2026, by this project.")
            }

            ParagraphLabel {
                text: qsTr("It is not made, approved or supported by Ascensio System SIA or Euro-Office. ONLYOFFICE is a trademark of Ascensio System SIA.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            SectionHeader {
                text: qsTr("License")
            }

            ParagraphLabel {
                text: qsTr("Free software under the GNU Affero General Public License 3.0, without any warranty. You may use, study, share and change it under that license.")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Licenses")
                onClicked: pageStack.push(Qt.resolvedUrl("LicensesPage.qml"))
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Source code")
                onClicked: Qt.openUrlExternally(repoUrl)
            }

            SectionHeader {
                text: qsTr("Development")
            }

            ParagraphLabel {
                text: qsTr("Made by Frank Paul Silye, developed with Claude (AI).")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: qsTr("Report a problem")
                onClicked: Qt.openUrlExternally(repoUrl + "/issues")
            }
        }

        VerticalScrollDecorator {}
    }
}
