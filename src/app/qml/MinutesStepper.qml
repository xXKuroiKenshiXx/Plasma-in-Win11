// MinutesStepper.qml - "Explorer returns after N min": glass pill with - / +.
import QtQuick

Rectangle {
    id: stepper
    property int value: 10
    implicitHeight: 44
    radius: height / 2
    color: Qt.rgba(1, 1, 1, 0.085)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.18)

    Repeater {
        model: [{ s: "−", d: -1, right: false }, { s: "+", d: 1, right: true }]
        Rectangle {
            required property var modelData
            width: stepper.height - 8; height: width
            radius: width / 2
            anchors.verticalCenter: parent.verticalCenter
            x: modelData.right ? stepper.width - width - 4 : 4
            color: area.containsMouse ? Qt.rgba(1, 1, 1, 0.16) : "transparent"
            Behavior on color { ColorAnimation { duration: Style.fast } }
            Text { anchors.centerIn: parent; text: modelData.s; color: Style.text; font { family: Style.font; pixelSize: 18 } }
            MouseArea {
                id: area
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: stepper.value = Math.max(1, Math.min(120, stepper.value + modelData.d))
            }
        }
    }
    Column {
        anchors.centerIn: parent
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: stepper.value + " min"; color: Style.text; font { family: Style.font; pixelSize: 14; weight: Font.DemiBold } }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: app.t("Explorer returns after"); color: Style.textDim; font { family: Style.font; pixelSize: 10 } }
    }
}
