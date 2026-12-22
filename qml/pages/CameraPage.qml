// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// A photo for the document: the camera's picture fills the page, and a tap on the button takes it.
// It goes into the app's cache; the document gets a copy of it.
import QtQuick 2.6
import QtMultimedia 5.6
import Sailfish.Silica 1.0

Page {
    id: page

    signal taken(string path)

    // As the photo is held: the camera's picture is turned with it
    readonly property int turned: orientation === Orientation.Landscape ? 90
                                  : orientation === Orientation.PortraitInverted ? 180
                                  : orientation === Orientation.LandscapeInverted ? 270 : 0

    allowedOrientations: Orientation.All
    backgroundColor: "black"

    Camera {
        id: camera

        captureMode: Camera.CaptureStillImage
        position: Camera.BackFace
        flash.mode: Camera.FlashOff
        focus.focusMode: Camera.FocusContinuous
        // So that the photo stands as it was taken
        metaData.orientation: (position === Camera.FrontFace ? 360 - page.turned : page.turned) % 360

        imageCapture {
            onImageSaved: page.taken(path)
            onCaptureFailed: failed.text = message || qsTr("The photo could not be taken")
        }

        onError: failed.text = errorString || qsTr("The camera could not be started")
    }

    VideoOutput {
        anchors.fill: parent
        source: camera
        fillMode: VideoOutput.PreserveAspectFit
        orientation: camera.orientation - page.turned * (camera.position === Camera.FrontFace ? -1 : 1)
        autoOrientation: false
    }

    PageHeader {
        title: qsTr("Camera")
    }

    Label {
        id: failed

        anchors.centerIn: parent
        width: parent.width - 2 * Theme.horizontalPageMargin
        visible: !!text
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.highlightColor
    }

    Row {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge * 2
        }
        spacing: Theme.paddingLarge * 2

        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-camera-switch"
            visible: QtMultimedia.availableCameras.length > 1
            onClicked: camera.position = camera.position === Camera.FrontFace ? Camera.BackFace : Camera.FrontFace
        }

        IconButton {
            icon.source: "image://theme/icon-camera-shutter-release"
            enabled: camera.imageCapture.ready
            onClicked: camera.imageCapture.captureToLocation(StandardPaths.cache + "/photo-" + Date.now() + ".jpg")
        }
    }
}
