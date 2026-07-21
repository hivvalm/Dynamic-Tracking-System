import QtQuick
import QtMultimedia

Item {
    id: root
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    MediaDevices {
        id: mediaDevices
        onVideoInputsChanged: {
            console.log("Camera list changed")
        }
    }

    Camera {
        id: camera
        onErrorOccurred: function(error, errorString) {
            console.log("Camera error:", errorString)
            errorText.text = "Camera error: " + errorString
            errorText.visible = true
        }
    }

    // 1. HIDDEN SOURCE: Grabs raw frames for the C++ backend
    VideoOutput {
        id: sourceOutput
        visible: false
        // UPDATED to targetTracker
        Component.onCompleted: targetTracker.attachSink(sourceOutput.videoSink)
    }

    CaptureSession {
        camera: camera
        videoOutput: sourceOutput
    }

    // 2. VISIBLE DISPLAY: Shows the final, fully processed YOLO frames with baked-in bounding boxes
    VideoOutput {
        id: displayOutput
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectFit

        // UPDATED to targetTracker
        Component.onCompleted: targetTracker.setDisplaySink(displayOutput.videoSink)

        MouseArea {
            anchors.fill: parent
            onClicked: (mouse) => {
                let normX = mouse.x / width
                let normY = mouse.y / height

                // 1. Check if QML registers the click
                console.log("[QML] Clicked at:", normX, normY)

                // UPDATED to targetTracker
                targetTracker.selectTargetAt(normX, normY)
            }
        }
    }

    Text {
        id: errorText
        anchors.centerIn: parent
        color: "tomato"
        font.pixelSize: 16
        visible: false
    }

    Component.onCompleted: {
        let devices = mediaDevices.videoInputs
        let selected = null

        for (let i = 0; i < devices.length; i++) {
            console.log("Camera:", devices[i].description)

            if (devices[i].description.toLowerCase().includes("usb")) {
                selected = devices[i]
                break
            }
        }

        if (!selected && devices.length > 0) {
            selected = devices[0]
        }

        if (selected) {
            camera.cameraDevice = selected
            camera.start()
            console.log("Using camera:", selected.description)
        } else {
            console.log("No camera found")
        }
    }
}