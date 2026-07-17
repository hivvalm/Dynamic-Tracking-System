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


    CaptureSession {
        camera: camera
        videoOutput: videoOutput

    }

    VideoOutput {
        id: videoOutput
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectFit

        Component.onCompleted: {
            ballTracker.attachSink(videoOutput.videoSink)
        }
    }

    // ... your existing VideoOutput { id: videoOutput ... } ...

        // The AI Targeting Reticle
        Rectangle {
            id: targetBox
            visible: false // Hidden until the AI finds a ball
            color: "transparent"
            border.color: "#00FF00" // High-visibility lime green
            border.width: 3
            radius: width / 2       // Forces the rectangle to draw as a perfect circle
        }

        // Listen for the C++ signal
        Connections {
                target: ballTracker

                function onTargetUpdated(x, y, radius, frameWidth, frameHeight, isVisible) {
                    targetBox.visible = isVisible;

                    if (isVisible && frameWidth > 0 && frameHeight > 0) {
                        // 1. Calculate the scale factor VideoOutput is using to fit the frame
                        let scale = Math.min(videoOutput.width / frameWidth, videoOutput.height / frameHeight);

                        // 2. Calculate the size of the actual rendered video on screen
                        let renderedWidth = frameWidth * scale;
                        let renderedHeight = frameHeight * scale;

                        // 3. Calculate the black bar offsets (letterboxing/pillarboxing)
                        let offsetX = (videoOutput.width - renderedWidth) / 2;
                        let offsetY = (videoOutput.height - renderedHeight) / 2;

                        // 4. Map the C++ pixel coordinates to QML screen coordinates
                        let mappedX = offsetX + (x * scale);
                        let mappedY = offsetY + (y * scale);
                        let scaledRadius = radius * scale;

                        // 5. Update the QML Rectangle (x/y is top-left, so subtract radius)
                        targetBox.width = scaledRadius * 2;
                        targetBox.height = scaledRadius * 2;
                        targetBox.x = mappedX - scaledRadius;
                        targetBox.y = mappedY - scaledRadius;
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
    }}
