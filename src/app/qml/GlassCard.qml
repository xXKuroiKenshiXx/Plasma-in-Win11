// GlassCard.qml - a translucent rounded panel with a light top edge.
import QtQuick

Rectangle {
    id: card
    default property alias content: inner.data
    property alias title: heading.text
    property int padding: 20

    radius: Style.radius
    color: Style.glass
    border.width: 1
    border.color: Style.glassBorder

    // the "liquid" sheen: a soft highlight fading down from the top edge
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: parent.radius - 1
        gradient: Gradient {
            GradientStop { position: 0.0; color: Style.glassHighlight }
            GradientStop { position: 0.18; color: Qt.rgba(1, 1, 1, 0.03) }
            GradientStop { position: 1.0; color: "transparent" }
        }
        opacity: 0.55
    }

    Text {
        id: heading
        visible: text.length > 0
        anchors { left: parent.left; top: parent.top; margins: card.padding }
        color: Style.text
        font { family: Style.font; pixelSize: 17; weight: Font.DemiBold }
    }

    Item {
        id: inner
        anchors {
            fill: parent
            margins: card.padding
            topMargin: heading.visible ? card.padding + heading.height + 14 : card.padding
        }
    }
}
