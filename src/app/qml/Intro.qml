// Intro.qml - animated logo with a short chime. Click to skip.
import QtQuick
import QtQuick.Effects

Item {
    id: intro
    signal finished()

    Item {
        id: logoBox
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -30
        width: 220; height: 220

        // light ring sweeping around the logo
        Rectangle {
            id: ring
            anchors.centerIn: parent
            width: parent.width * 1.25; height: width
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: Style.accent
            opacity: 0
            scale: 0.6
        }

        Image {
            id: logo
            anchors.fill: parent
            source: "qrc:/assets/logo.png"
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            opacity: 0
            scale: 0.4
            rotation: -25
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: Style.accent
                shadowBlur: 1.0
                shadowOpacity: glow.value
                shadowScale: 1.08
            }
        }
        QtObject { id: glow; property real value: 0 }
    }

    Text {
        id: title
        anchors { horizontalCenter: parent.horizontalCenter; top: logoBox.bottom; topMargin: 36 }
        text: "Plasma for Windows"
        color: Style.text
        font { family: Style.font; pixelSize: 38; weight: Font.Bold; letterSpacing: 1 }
        opacity: 0
    }
    Text {
        id: subtitle
        anchors { horizontalCenter: parent.horizontalCenter; top: title.bottom; topMargin: 8 }
        text: "KDE Plasma 6 · " + app.t("native on Windows 11")
        color: Style.textDim
        font { family: Style.font; pixelSize: 16 }
        opacity: 0
    }

    SequentialAnimation {
        id: play
        running: true
        ScriptAction { script: app.playIntroSound() }
        ParallelAnimation {
            NumberAnimation { target: logo; property: "opacity"; to: 1; duration: 700; easing.type: Easing.OutCubic }
            NumberAnimation { target: logo; property: "scale"; to: 1; duration: 1100; easing.type: Easing.OutBack; easing.overshoot: 1.6 }
            NumberAnimation { target: logo; property: "rotation"; to: 0; duration: 1100; easing.type: Easing.OutCubic }
            NumberAnimation { target: glow; property: "value"; to: 0.9; duration: 1100 }
            SequentialAnimation {
                PauseAnimation { duration: 250 }
                ParallelAnimation {
                    NumberAnimation { target: ring; property: "opacity"; from: 0.9; to: 0; duration: 1200; easing.type: Easing.OutQuad }
                    NumberAnimation { target: ring; property: "scale"; from: 0.6; to: 1.5; duration: 1200; easing.type: Easing.OutQuad }
                }
            }
        }
        ParallelAnimation {
            NumberAnimation { target: title; property: "opacity"; to: 1; duration: 500 }
            NumberAnimation { target: title; property: "anchors.topMargin"; from: 60; to: 36; duration: 600; easing.type: Easing.OutCubic }
            SequentialAnimation {
                PauseAnimation { duration: 200 }
                NumberAnimation { target: subtitle; property: "opacity"; to: 1; duration: 500 }
            }
            NumberAnimation { target: glow; property: "value"; to: 0.45; duration: 900 }
        }
        PauseAnimation { duration: 900 }
        NumberAnimation { target: intro; property: "opacity"; to: 0; duration: 450; easing.type: Easing.InQuad }
        ScriptAction { script: intro.finished() }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: { play.stop(); intro.finished() }
    }
}
