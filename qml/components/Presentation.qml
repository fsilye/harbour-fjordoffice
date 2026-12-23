// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    Presentation - the open presentation: one slide at a time, with a strip of all of them at the
    bottom. Fill the page with it. With the phone on its side the slide has the whole screen, and a
    tap shows the rest.

    Properties:
        start (real) - the slide to show at first
        landscape (bool) - the phone is on its side
        slide (int) - the one that is shown, from 0
        canGoBack (bool) - a swipe to the right can leave the page
        headingShown (bool) - the header, which has the slide's number
        description (string) - for the header instead of the slide's number, such as "Unsaved changes"
        syncState (int) - NextcloudSync's state of the file

    Signals:
        left(real at) - another slide is shown
        fileWanted(), editWanted(), saveWanted() - from the pull-down menu
        conflictWanted(), uploadWanted(), newerWanted() - Nextcloud's, from the menu too
*/
import QtQuick 2.6
import Sailfish.Silica 1.0
import FjordOffice 1.0

Item {
    id: presentation

    property real start
    property bool landscape
    readonly property alias slide: slides.slide
    readonly property bool canGoBack: slide === 0 && !slides.zoomed && !slides.zooming
    readonly property bool headingShown: !landscape || _asked
    property string description
    property int syncState

    // With a tap
    property bool _asked

    signal left(real at)
    signal fileWanted()
    signal editWanted()
    signal saveWanted()
    signal conflictWanted()
    signal uploadWanted()
    signal newerWanted()

    onLandscapeChanged: _asked = false
    Component.onCompleted: first.start()

    // When the list has its slides, and start its value
    Timer {
        id: first

        property bool done

        interval: 1
        onTriggered: {
            slides.show(Math.floor(presentation.start))
            done = true
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: presentation.landscape
        color: "black"
    }

    SilicaFlickable {
        id: flickable

        anchors.fill: parent
        contentHeight: height

        PullDownMenu {
            MenuItem {
                text: qsTr("File")
                onClicked: presentation.fileWanted()
            }
            MenuItem {
                visible: openDocument.canEdit && !openDocument.readOnly
                text: qsTr("Edit")
                onClicked: presentation.editWanted()
            }
            MenuItem {
                visible: presentation.syncState === NextcloudSync.Conflict
                text: qsTr("Choose what to keep")
                onClicked: presentation.conflictWanted()
            }
            MenuItem {
                visible: presentation.syncState === NextcloudSync.Pending
                text: qsTr("Save in Nextcloud now")
                onClicked: presentation.uploadWanted()
            }
            MenuItem {
                visible: presentation.syncState === NextcloudSync.Outdated && !openDocument.modified
                text: qsTr("Get the newer version")
                onClicked: presentation.newerWanted()
            }
            MenuItem {
                visible: openDocument.canEdit && openDocument.modified
                enabled: !openDocument.saving
                text: qsTr("Save")
                onClicked: presentation.saveWanted()
            }
            MenuItem {
                text: qsTr("Details")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/DetailsPage.qml"))
            }
        }

        Slides {
            id: slides

            y: presentation.landscape ? 0 : header.height
            width: parent.width
            height: flickable.height - y - (presentation.landscape ? 0 : strip.height)
            document: openDocument
            clip: true
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.maximumFlickVelocity
            onSlideChanged: if (first.done) presentation.left(slide)
            onTapped: if (presentation.landscape) presentation._asked = !presentation._asked
        }

        Item {
            id: heading

            width: parent.width
            height: header.height
            enabled: presentation.headingShown
            opacity: enabled ? 1.0 : 0.0

            Behavior on opacity { FadeAnimator {} }

            Rectangle {
                anchors.fill: parent
                visible: presentation.landscape
                color: Theme.rgba(Theme.highlightDimmerColor, 0.8)
            }

            PageHeader {
                id: header

                width: parent.width
                // Beside the button
                leftMargin: back.visible ? back.x + back.width : Theme.horizontalPageMargin
                title: openDocument.fileName
                description: presentation.description ? presentation.description
                             : openDocument.pageCount > 0 ? qsTr("%1 / %2").arg(slides.slide + 1).arg(openDocument.pageCount) : ""
            }

            // Silica hides its own where a swipe doesn't go back
            IconButton {
                id: back

                x: Theme.paddingMedium
                anchors {
                    bottom: parent.bottom
                    bottomMargin: (Theme.itemSizeSmall - height) / 2
                }
                visible: !presentation.canGoBack
                icon.source: "image://theme/icon-m-back"
                onClicked: pageStack.pop()
            }
        }

        Item {
            anchors.bottom: parent.bottom
            width: parent.width
            height: strip.height
            enabled: presentation.headingShown
            opacity: enabled ? 1.0 : 0.0

            Behavior on opacity { FadeAnimator {} }

            Rectangle {
                anchors.fill: parent
                visible: presentation.landscape
                color: Theme.rgba(Theme.highlightDimmerColor, 0.8)
            }

            SlideStrip {
                id: strip

                width: parent.width
                height: visible ? Theme.itemSizeLarge : 0
                visible: openDocument.pageCount > 1
                document: openDocument
                slide: slides.slide
                spacing: Theme.paddingMedium
                frameColor: Theme.highlightColor
                frameWidth: Theme.paddingSmall / 2
                onChosen: slides.show(index)
            }
        }

        ViewPlaceholder {
            enabled: openDocument.state === DocumentController.Ready && openDocument.pageCount === 0
            text: qsTr("No slides")
        }
    }
}
