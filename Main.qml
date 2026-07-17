import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtMultimedia
import "."

Window {
    id: window
    width: 1280
    height: 720
    visible: true
    title: "DTS-1"

    Shortcut {
        sequence: "Esc"
        onActivated: Qt.quit()
    }

    Item {
        id: focusSink
        focus: true
        Component.onCompleted: forceActiveFocus()
    }

    // ---------------- STATE ----------------
    property int potValue: serialManager ? serialManager.potValue : 512
    property bool isConnected: serialManager ? serialManager.connected : false

    property int servo1Deg: 90
    property int servo2Deg: 90

    Theme { id: theme }

    property color accentLow:  "#27c93f"
    property color accentMid:  "#ffd166"
    property color accentHigh: "#ff3b30"

    property real cameraRatio: 0.6
    property real sectionH: height / 3
    property real gaugeSize: Math.max(140, sectionH * 0.7)
    property real dialSize:  Math.max(96,  sectionH * 0.45)

    Rectangle {
        anchors.fill: parent
        color: theme.bg
        gradient: Gradient {
            GradientStop { position: 0; color: theme.bgHi }
            GradientStop { position: 1; color: theme.bg }
        }
    }

    // ---------------- MAIN LAYOUT ----------------
    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        // LEFT: CAMERA
        Frame {
            Layout.preferredWidth: window.width * cameraRatio
            Layout.fillHeight: true
            padding: 8
            background: Rectangle {
                anchors.fill: parent
                radius: 12
                color: theme.card
                border.color: theme.cardBorder
            }

             CameraPane { anchors.fill: parent }
        }

        // RIGHT PANEL
        Frame {
            Layout.preferredWidth: window.width * (1 - cameraRatio)
            Layout.fillHeight: true
            padding: 16
            background: Rectangle {
                anchors.fill: parent
                radius: 12
                color: theme.card
                border.color: theme.cardBorder
            }

            // Controls content
            ColumnLayout {
                id: rightPanelContent
                anchors.fill: parent
                spacing: 10
                opacity: isConnected ? 1.0 : 0.25
                Behavior on opacity { NumberAnimation { duration: 400 } }

                // 1) POTENTIOMETER
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: sectionH

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle { width: 10; height: 22; radius: 5; color: potGaugeAccent }
                            Label {
                                text: "Potentiometer"
                                font.pixelSize: 16
                                font.bold: true
                                color: theme.text
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            FallbackCircularGauge {
                                id: potGauge
                                anchors.centerIn: parent
                                width: gaugeSize
                                height: gaugeSize
                                from: 0
                                to: 1023
                                value: potValue
                                lowColor: accentLow
                                midColor: accentMid
                                highColor: accentHigh
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 3
                            radius: 2
                            color: potGaugeAccent
                            opacity: 0.55
                        }
                    }
                }

                // 2) TIMER
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: sectionH

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle { width: 10; height: 22; radius: 5; color: potGaugeAccent }
                            Label {
                                text: "Countdown"
                                font.pixelSize: 16
                                font.bold: true
                                color: theme.text
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            FallbackCircularTimer {
                                id: timerGauge
                                anchors.centerIn: parent
                                width: gaugeSize
                                height: gaugeSize
                                themeRef: theme
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 12

                            Button {
                                id: btnStart
                                text: timerGauge.running ? "Pause"
                                      : (timerGauge.remainingSeconds === timerGauge.totalSeconds ? "Start"
                                         : "Resume")
                                implicitWidth: 120
                                implicitHeight: 40
                                hoverEnabled: true
                                focusPolicy: Qt.NoFocus
                                activeFocusOnTab: false

                                background: Item {
                                    anchors.fill: parent
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 10
                                        opacity: (btnStart.hovered || timerGauge.remainingSeconds < 10) ? 0.25 : 0.0
                                        color: timerGauge.remainingSeconds < 10 ? accentHigh : potGaugeAccent
                                    }
                                    Rectangle {
                                        anchors.fill: parent
                                        anchors.margins: 1
                                        radius: 8
                                        color: "#1a1d22"
                                        border.color: timerGauge.running ? potGaugeAccent : theme.cardBorder
                                    }
                                }

                                contentItem: Text {
                                    text: btnStart.text
                                    color: timerGauge.running ? potGaugeAccent : theme.text
                                    font.bold: true
                                    font.pixelSize: 14
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }

                                onClicked: {
                                    if (!timerGauge.running && timerGauge.remainingSeconds > 0)
                                        timerGauge.start()
                                    else
                                        timerGauge.pause()
                                }
                            }

                            Button {
                                id: btnReset
                                text: "Reset"
                                implicitWidth: 120
                                implicitHeight: 40
                                hoverEnabled: true
                                focusPolicy: Qt.NoFocus
                                activeFocusOnTab: false

                                background: Item {
                                    anchors.fill: parent
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 10
                                        opacity: btnReset.hovered ? 0.18 : 0.0
                                        color: potGaugeAccent
                                    }
                                    Rectangle {
                                        anchors.fill: parent
                                        anchors.margins: 1
                                        radius: 8
                                        color: btnReset.hovered ? "#242b33" : "#1a1d22"
                                        border.color: "#2d353f"
                                    }
                                }

                                contentItem: Text {
                                    text: btnReset.text
                                    color: theme.subtext
                                    font.bold: true
                                    font.pixelSize: 14
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }

                                onClicked: timerGauge.reset()
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 3
                            radius: 2
                            color: potGaugeAccent
                            opacity: 0.55
                        }
                    }
                }

                // 3) SERVOS
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(dialSize * 1.6, 220)

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle { width: 10; height: 22; radius: 5; color: potGaugeAccent }
                            Label {
                                text: "Servos"
                                font.pixelSize: 16
                                font.bold: true
                                color: theme.text
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignHCenter
                            columns: 2
                            columnSpacing: 24
                            rowSpacing: 4

                            // S1
                            ColumnLayout {
                                Layout.alignment: Qt.AlignHCenter
                                spacing: 4
                                Label {
                                    text: "S1"
                                    color: theme.subtext
                                    font.pixelSize: 13
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Item {
                                    Layout.alignment: Qt.AlignHCenter
                                    width:  dialSize * 1.25
                                    height: dialSize * 1.25

                                    Dial {
                                        id: dialS1
                                        anchors.centerIn: parent
                                        from: 0; to: 180; stepSize: 1
                                        value: servo1Deg
                                        focusPolicy: Qt.NoFocus
                                        activeFocusOnTab: false
                                        onMoved: {
                                            servo1Deg = Math.round(value)
                                            serialManager.sendServo1(servo1Deg)
                                        }
                                        implicitWidth: dialSize
                                        implicitHeight: dialSize

                                        background: Rectangle {
                                            anchors.fill: parent
                                            radius: width / 2
                                            color: "#0f1319"
                                            border.color: "#2b3038"
                                        }

                                        contentItem: Canvas {
                                            id: s1Canvas
                                            anchors.fill: parent
                                            onPaint: {
                                                const ctx = getContext("2d")
                                                const w = width, h = height, cx = w/2, cy = h/2
                                                const r = Math.min(w,h)/2 - 8
                                                ctx.reset(); ctx.clearRect(0,0,w,h)
                                                ctx.lineWidth = 6
                                                ctx.strokeStyle = "#242a33"
                                                ctx.beginPath(); ctx.arc(cx,cy,r,0,2*Math.PI); ctx.stroke()
                                                const ratio = (dialS1.value - dialS1.from)/(dialS1.to - dialS1.from)
                                                ctx.strokeStyle = potGaugeAccent
                                                ctx.beginPath()
                                                ctx.arc(cx,cy,r,-Math.PI/2,-Math.PI/2+2*Math.PI*ratio)
                                                ctx.stroke()
                                            }
                                        }
                                    }

                                    Connections {
                                        target: dialS1
                                        function onValueChanged() { s1Canvas.requestPaint() }
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        text: Math.round(servo1Deg) + "°"
                                        color: theme.text
                                        font.pixelSize: 16
                                        font.bold: true
                                    }
                                }
                            }

                            // S2
                            ColumnLayout {
                                Layout.alignment: Qt.AlignHCenter
                                spacing: 4
                                Label {
                                    text: "S2"
                                    color: theme.subtext
                                    font.pixelSize: 13
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                Item {
                                    Layout.alignment: Qt.AlignHCenter
                                    width:  dialSize * 1.25
                                    height: dialSize * 1.25

                                    Dial {
                                        id: dialS2
                                        anchors.centerIn: parent
                                        from: 0; to: 180; stepSize: 1
                                        value: servo2Deg
                                        focusPolicy: Qt.NoFocus
                                        activeFocusOnTab: false
                                        onMoved: {
                                            servo2Deg = Math.round(value)
                                            serialManager.sendServo2(servo2Deg)
                                        }
                                        implicitWidth: dialSize
                                        implicitHeight: dialSize

                                        background: Rectangle {
                                            anchors.fill: parent
                                            radius: width / 2
                                            color: "#0f1319"
                                            border.color: "#2b3038"
                                        }

                                        contentItem: Canvas {
                                            id: s2Canvas
                                            anchors.fill: parent
                                            onPaint: {
                                                const ctx = getContext("2d")
                                                const w = width, h = height, cx = w/2, cy = h/2
                                                const r = Math.min(w,h)/2 - 8
                                                ctx.reset(); ctx.clearRect(0,0,w,h)
                                                ctx.lineWidth = 6
                                                ctx.strokeStyle = "#242a33"
                                                ctx.beginPath(); ctx.arc(cx,cy,r,0,2*Math.PI); ctx.stroke()
                                                const ratio = (dialS2.value - dialS2.from)/(dialS2.to - dialS2.from)
                                                ctx.strokeStyle = potGaugeAccent
                                                ctx.beginPath()
                                                ctx.arc(cx,cy,r,-Math.PI/2,-Math.PI/2+2*Math.PI*ratio)
                                                ctx.stroke()
                                            }
                                        }
                                    }

                                    Connections {
                                        target: dialS2
                                        function onValueChanged() { s2Canvas.requestPaint() }
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        text: Math.round(servo2Deg) + "°"
                                        color: theme.text
                                        font.pixelSize: 16
                                        font.bold: true
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ---- DISCONNECTED OVERLAY ----
            Rectangle {
                anchors.fill: parent
                anchors.margins: -16
                radius: 12
                color: "#88000000"
                visible: !isConnected
                opacity: isConnected ? 0.0 : 1.0
                Behavior on opacity { NumberAnimation { duration: 400 } }

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 10

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "⚠"
                        font.pixelSize: 36
                        color: "#ff3b30"
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Disconnected"
                        font.pixelSize: 18
                        font.bold: true
                        color: "#dfe6ee"
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Waiting for Arduino…"
                        font.pixelSize: 13
                        color: "#a0a7b1"
                    }
                }
            }
        }
    }

    // ---------------- HELPERS ----------------
    function potAccentColor() {
        const r = Math.min(1, Math.max(0, potValue / 1023))
        if (r < 0.5) {
            const t = r / 0.5
            return Qt.rgba(
                accentLow.r  + (accentMid.r  - accentLow.r)  * t,
                accentLow.g  + (accentMid.g  - accentLow.g)  * t,
                accentLow.b  + (accentMid.b  - accentLow.b)  * t,  // fixed: was accentHigh.b
                1)
        } else {
            const t2 = (r - 0.5) / 0.5
            return Qt.rgba(
                accentMid.r + (accentHigh.r - accentMid.r) * t2,
                accentMid.g + (accentHigh.g - accentMid.g) * t2,
                accentMid.b + (accentHigh.b - accentMid.b) * t2,
                1)
        }
    }

    readonly property color potGaugeAccent: potAccentColor()

    // ---- FALLBACK COMPONENTS ----
    component FallbackCircularGauge: Item {
        property color lowColor:  "#27c93f"
        property color midColor:  "#ffd166"
        property color highColor: "#ff3b30"
        property real  from: 0
        property real  to: 100
        property real  value: 50

        implicitWidth: 200
        implicitHeight: 200

        Canvas {
            id: potCanvas
            anchors.fill: parent
            onPaint: {
                const ctx = getContext("2d")
                const w = width, h = height, cx = w/2, cy = h/2
                const r = Math.min(w,h)/2 - 12
                ctx.reset(); ctx.clearRect(0,0,w,h)
                ctx.lineWidth = 16
                ctx.strokeStyle = theme.track
                ctx.beginPath(); ctx.arc(cx,cy,r,0,2*Math.PI); ctx.stroke()
                const ratio = (value - from) / Math.max(1, to - from)
                ctx.strokeStyle = potGaugeAccent
                ctx.beginPath()
                ctx.arc(cx,cy,r,-Math.PI/2,-Math.PI/2+2*Math.PI*ratio)
                ctx.stroke()
                ctx.fillStyle = theme.text
                ctx.font = Math.round(w*0.13) + "px sans-serif"
                ctx.textAlign = "center"; ctx.textBaseline = "middle"
                ctx.fillText(Math.round(value).toString(), cx, cy)
            }
        }

        onValueChanged:  potCanvas.requestPaint()
        onWidthChanged:  potCanvas.requestPaint()
        onHeightChanged: potCanvas.requestPaint()
    }

    component FallbackCircularTimer: Item {
        property int totalSeconds: 10 * 60
        property int remainingSeconds: totalSeconds
        property bool running: false
        property Theme themeRef
        property color lowColor:  "#27c93f"
        property color midColor:  "#ffd166"
        property color highColor: "#ff3b30"
        readonly property real ratio: Math.min(1, Math.max(0, remainingSeconds / Math.max(1, totalSeconds)))

        function lerpColor(c1, c2, t) {
            return Qt.rgba(c1.r+(c2.r-c1.r)*t, c1.g+(c2.g-c1.g)*t, c1.b+(c2.b-c1.b)*t, 1)
        }
        function currentColor() {
            if (ratio > 0.5) return lerpColor(midColor, lowColor, (ratio-0.5)/0.5)
            return lerpColor(highColor, midColor, ratio/0.5)
        }
        function start()  { running = true;  t.start() }
        function pause()  { running = false; t.stop()  }
        function reset()  { running = false; t.stop(); remainingSeconds = totalSeconds }

        Timer {
            id: t
            interval: 1000; repeat: true
            onTriggered: {
                if (remainingSeconds > 0) remainingSeconds--
                else { t.stop(); running = false }
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: currentColor()
            opacity: ratio < 0.1 ? 0.10 : 0.0
        }

        Canvas {
            id: canvas
            anchors.fill: parent
            onPaint: {
                const ctx = getContext("2d")
                const w = width, h = height, cx = w/2, cy = h/2
                const r = Math.min(w,h)/2 - 12
                ctx.reset(); ctx.clearRect(0,0,w,h)
                ctx.lineWidth = 16
                ctx.strokeStyle = themeRef.track
                ctx.beginPath(); ctx.arc(cx,cy,r,0,2*Math.PI); ctx.stroke()
                const col = currentColor()
                ctx.strokeStyle = col
                ctx.beginPath()
                ctx.arc(cx,cy,r,-Math.PI/2,-Math.PI/2+2*Math.PI*ratio)
                ctx.stroke()
                const mm = Math.floor(remainingSeconds/60)
                const ss = remainingSeconds % 60
                ctx.fillStyle = col
                ctx.font = Math.round(w*0.13) + "px sans-serif"
                ctx.textAlign = "center"; ctx.textBaseline = "middle"
                ctx.fillText(mm.toString().padStart(2,"0")+":"+ss.toString().padStart(2,"0"), cx, cy)
            }
        }

        onRemainingSecondsChanged: canvas.requestPaint()
        onWidthChanged:  canvas.requestPaint()
        onHeightChanged: canvas.requestPaint()
    }
}
