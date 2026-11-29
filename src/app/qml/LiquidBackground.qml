// LiquidBackground.qml - slow, blurred color blobs drifting under the glass.
import QtQuick
import QtQuick.Effects

Item {
    id: root
    clip: true

    // darken the Acrylic backdrop a little so white text always reads well
    Rectangle { anchors.fill: parent; color: Style.shade }

    Item {
        id: blobs
        anchors.fill: parent
        visible: false
        Repeater {
            model: [
                { c: Style.accent, x: 0.15, y: 0.2, s: 0.55, t: 17000 },
                { c: Style.accent2, x: 0.75, y: 0.35, s: 0.5, t: 21000 },
                { c: Style.windowsBlue, x: 0.45, y: 0.85, s: 0.6, t: 25000 }
            ]
            Rectangle {
                required property var modelData
                width: root.width * modelData.s
                height: width
                radius: width / 2
                color: modelData.c
                opacity: 0.55
                // drift along a slow ellipse
                property real phase: 0
                NumberAnimation on phase { from: 0; to: Math.PI * 2; duration: modelData.t; loops: Animation.Infinite }
                x: root.width * (modelData.x + 0.08 * Math.cos(phase)) - width / 2
                y: root.height * (modelData.y + 0.07 * Math.sin(phase * 1.3)) - height / 2
            }
        }
    }
    MultiEffect {
        anchors.fill: blobs
        source: blobs
        blurEnabled: true
        blurMax: 64
        blur: 1.0
        opacity: 0.55
    }
}
