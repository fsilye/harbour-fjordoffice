// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Tries the engine on this phone and measures it, for developers; English only. It goes away
// once the app itself shows that the engine works.
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Page {
    allowedOrientations: Orientation.All

    readonly property bool canStart: engineTest.state === EngineTest.Ready
                                     || engineTest.state === EngineTest.Crashed

    SilicaFlickable {
        id: flickable

        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            visible: engineTest.log.length > 0

            MenuItem {
                text: "Copy log"
                onClicked: engineTest.copyLog()
            }
        }

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                title: "Engine test"
                description: engineTest.state === EngineTest.Running ? "Running, about a minute"
                           : engineTest.state === EngineTest.Done ? "Finished"
                           : engineTest.state === EngineTest.Crashed ? "The last test crashed"
                           : "Not started"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: canStart
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                text: "Opens, draws and edits sample documents with the Euro-Office engine and measures the "
                      + "time and memory. Keep the app open and the screen on.\n\n"
                      + "Run the first test. If it crashes, open the app again and run the second one."
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: canStart
                text: "1. Run the test"
                onClicked: engineTest.startTest(false)
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: canStart
                text: "2. Run without JIT"
                onClicked: engineTest.startTest(true)
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: engineTest.state === EngineTest.Running
                visible: running
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: engineTest.savedTo.length > 0
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                text: "Log and pictures are in " + engineTest.savedTo
                      + (engineTest.state === EngineTest.Done
                         ? "\n\nClose the app and open it again to run another test." : "")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text.length > 0
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
                font { family: "monospace"; pixelSize: Theme.fontSizeExtraSmall }
                text: engineTest.log
            }

            Repeater {
                model: engineTest.pictures

                Image {
                    x: Theme.horizontalPageMargin
                    width: column.width - 2 * x
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    sourceSize.width: width
                    source: modelData
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
