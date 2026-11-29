// GlassButton.qml - "liquid glass" pill: a translucent body with a bright top
// edge, a specular highlight that follows the pointer, and a soft lift and
// glow on hover. "accent" fills it with the Plasma gradient.
import QtQuick
import QtQuick.Effects

Item {
    id: button
    property alias text: label.text
    // Segoe Fluent Icons glyph (Windows 11), e.g. ""
    property string icon: ""
    property bool accent: false
    property bool danger: false
    signal clicked()

    implicitWidth: Math.max(140, content.implicitWidth + 44)
    implicitHeight: 44
    opacity: enabled ? 1 : 0.38
    Behavior on opacity { NumberAnimation { duration: Style.normal } }

    readonly property bool hovered: mouse.containsMouse && enabled
    scale: mouse.pressed ? 0.97 : (hovered ? 1.025 : 1)
    Behavior on scale { NumberAnimation { duration: Style.normal; easing.type: Easing.OutBack; easing.overshoot: 2 } }

    // glow under the glass on hover
    RectangularShadow {
        anchors.fill: body
        radius: body.radius
        blur: 22
        spread: -2
        offset.y: 6
        color: button.accent ? Qt.rgba(0.24, 0.68, 0.91, 0.55) : Qt.rgba(0, 0, 0, 0.35)
        opacity: button.hovered ? 1 : 0.35
        Behavior on opacity { NumberAnimation { duration: Style.normal } }
    }

    Rectangle {
        id: body
        anchors.fill: parent
        radius: height / 2
        clip: true
        color: button.accent ? "transparent" : (button.hovered ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(1, 1, 1, 0.085))
        Behavior on color { ColorAnimation { duration: Style.normal } }
        border.width: 1
        border.color: button.danger ? Qt.rgba(1, 0.42, 0.42, 0.6) : Qt.rgba(1, 1, 1, button.hovered ? 0.34 : 0.18)

        // accent fill
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            visible: button.accent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Style.accent }
                GradientStop { position: 1; color: Style.accent2 }
            }
        }
        // bright upper half: the curved glass catching light
        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 1 }
            height: parent.height * 0.52
            radius: parent.radius
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.rgba(1, 1, 1, button.accent ? 0.38 : 0.22) }
                GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0) }
            }
        }
        // specular highlight following the pointer
        Rectangle {
            width: parent.height * 2.4
            height: width
            radius: width / 2
            x: mouse.mouseX - width / 2
            y: mouse.mouseY - height / 2
            opacity: button.hovered ? 0.55 : 0
            Behavior on opacity { NumberAnimation { duration: Style.normal } }
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.0) }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.16) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, 0.0) }
            }
        }
    }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 9
        Text {
            visible: button.icon.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: button.icon
            color: button.danger ? Style.failed : Style.text
            font { family: Style.iconFont; pixelSize: 15 }
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            color: button.danger ? Style.failed : Style.text
            font { family: Style.font; pixelSize: 14; weight: button.accent ? Font.DemiBold : Font.Medium }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: button.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: if (button.enabled) button.clicked()
    }
}
