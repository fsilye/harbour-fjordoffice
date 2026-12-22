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

    // How far the page is turned on the screen, clockwise: the viewfinder turns back by as much, so
    // that it shows what is in front of the phone however the page stands
    property int _pageTurn: 0
    // What turns the viewfinder's pictures straight (anticlockwise) while the phone is held
    // upright: on the phone, a quarter turn more than the sensor's orientation (0.24.1)
    readonly property int _cameraTurn: camera.position === Camera.FrontFace ? (camera.orientation + 270) % 360
                                                                             : (camera.orientation + 90) % 360

    function _measureTurn() {
        var origin = page.mapToItem(null, 0, 0)
        var right = page.mapToItem(null, 100, 0)
        var degrees = Math.round(Math.atan2(right.y - origin.y, right.x - origin.x) * 180 / Math.PI / 90) * 90
        _pageTurn = (degrees + 360) % 360
    }

    allowedOrientations: Orientation.All
    backgroundColor: "black"
    onOrientationChanged: turning.restart()
    onOrientationTransitionRunningChanged: if (!orientationTransitionRunning) _measureTurn()
    onStatusChanged: if (status === PageStatus.Active) _measureTurn()
    Component.onCompleted: _measureTurn()

    // After the page has turned
    Timer {
        id: turning

        interval: 600
        onTriggered: page._measureTurn()
    }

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
        orientation: (page._cameraTurn + page._pageTurn) % 360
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
