import QtQuick
import QtQuick.Controls
import QtQuick.Shapes

Item {
    id: root
    // ---- API ----
    property real value: 0
    property real from: 0
    property real to: 100
    property int  thickness: 16
    property real startAngle: -90
    property color trackColor: "#1f232b"
    property bool animate: true
    // color ramp (green→yellow→red)
    property color lowColor:  "#27c93f"
    property color midColor:  "#ffd166"
    property color highColor: "#ff3b30"
    property real midAt: 0.5
    property real highAt: 0.85
    // center labels
    property alias valueText: centerValue.text
    property alias subText: centerSub.text
    // cosmetics
    property real cornerRadius: 12
    property real tickOpacity: 0.25
    property int  tickCount: 12
    property int  tickMinor: 48
    property bool showTicks: true
    property bool showGlow: true

    // expose current accent color for parent theming
    readonly property color currentColor: rampColor(progressPath.r)

    implicitWidth: 240
    implicitHeight: 240

    // normalized ratio 0..1
    property real r: Math.min(1, Math.max(0, (value - from) / Math.max(1e-6, (to - from))))

    function lerpColor(c1, c2, t) {
        return Qt.rgba(
            c1.r + (c2.r - c1.r) * t,
            c1.g + (c2.g - c1.g) * t,
            c1.b + (c2.b - c1.b) * t,
            c1.a + (c2.a - c1.a) * t
        )
    }
    function rampColor(rr) {
        if (rr < midAt) {
            var t1 = rr / Math.max(1e-6, midAt)
            return lerpColor(lowColor, midColor, t1)
        } else {
            var t2 = (rr - midAt) / Math.max(1e-6, (1 - midAt))
            return lerpColor(midColor, highColor, t2)
        }
    }

    // card background
    Rectangle {
        id: card
        anchors.fill: parent
        radius: cornerRadius
        color: "#121418"
        border.color: "#2b3038"
        border.width: 1
        layer.enabled: true
        layer.smooth: true

        Rectangle {
            anchors.fill: parent
            radius: card.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#00000000" }
                GradientStop { position: 1.0; color: "#10000000" }
            }
        }
    }

    // ticks
    Item {
        id: ticksLayer
        anchors.fill: parent
        visible: showTicks

        Repeater {
            model: tickCount
            delegate: Rectangle {
                width: 2; height: 10; radius: 1
                color: "#ffffff"; opacity: tickOpacity
                transform: [
                    Translate { x: ticksLayer.width/2; y: ticksLayer.height/2 },
                    Rotation  { origin.x: 0; origin.y: 0; angle: 360 * (index/model) },
                    Translate { x: 0; y: -(Math.min(ticksLayer.width, ticksLayer.height)/2 - 14) }
                ]
            }
        }
        Repeater {
            model: tickMinor
            delegate: Rectangle {
                width: 1; height: 6; radius: 0.5
                color: "#ffffff"; opacity: tickOpacity * 0.6
                transform: [
                    Translate { x: ticksLayer.width/2; y: ticksLayer.height/2 },
                    Rotation  { origin.x: 0; origin.y: 0; angle: 360 * (index/model) },
                    Translate { x: 0; y: -(Math.min(ticksLayer.width, ticksLayer.height)/2 - 14) }
                ]
            }
        }
    }

    // ring (track + progress)
    Shape {
        anchors.fill: parent

        ShapePath {
            id: trackPath
            strokeWidth: thickness
            strokeColor: trackColor
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap

            startX: width/2; startY: height/2
            PathAngleArc {
                centerX: width/2; centerY: height/2
                radiusX: Math.min(width, height)/2 - trackPath.strokeWidth/2 - 10
                radiusY: radiusX
                startAngle: 0
                sweepAngle: 360
            }
        }

        ShapePath {
            id: progressPath
            strokeWidth: thickness
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap

            property real rTarget: root.r
            property real r: rTarget
            strokeColor: rampColor(r)

            startX: width/2; startY: height/2
            PathAngleArc {
                centerX: width/2; centerY: height/2
                radiusX: Math.min(width, height)/2 - progressPath.strokeWidth/2 - 10
                radiusY: radiusX
                startAngle: startAngle
                sweepAngle: 360 * progressPath.r
            }

            NumberAnimation on r {
                id: anim
                duration: animate ? 220 : 0
                easing.type: Easing.InOutQuad
                running: false
            }
            onRTargetChanged: {
                if (animate) {
                    anim.from = progressPath.r
                    anim.to   = progressPath.rTarget
                    anim.restart()
                } else {
                    progressPath.r = progressPath.rTarget
                }
            }
        }
    }

    // glow (toggleable)
    Shape {
        anchors.fill: parent
        visible: showGlow

        ShapePath {
            id: glowArc
            strokeWidth: thickness + 10
            strokeColor: Qt.rgba(
                rampColor(progressPath.r).r,
                rampColor(progressPath.r).g,
                rampColor(progressPath.r).b, 0.15)
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap

            startX: width/2; startY: height/2
            PathAngleArc {
                centerX: width/2; centerY: height/2
                radiusX: Math.min(width, height)/2 - (glowArc.strokeWidth/2) - 6
                radiusY: radiusX
                startAngle: startAngle
                sweepAngle: 360 * progressPath.r
            }
        }
    }

    // inner glass
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(root.width, root.height) * 0.62
        height: width
        radius: width/2
        color: "#0dffffff"
        border.color: "#20ffffff"
        border.width: 1
    }

    // labels
    Column {
        anchors.centerIn: parent
        spacing: 6
        Text {
            id: centerValue
            text: Math.round(value).toString()
            color: "white"
            font.pixelSize: 30
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
        }
        Text {
            id: centerSub
            text: from + "–" + to
            color: "#a0a7b1"
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
