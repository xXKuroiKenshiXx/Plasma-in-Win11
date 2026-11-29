// StatusChip.qml - small pill with a colored dot: "Plasma running", ...
import QtQuick

Rectangle {
    id: chip
    property alias text: label.text
    property bool active: false
    property color activeColor: Style.ok

    implicitWidth: row.implicitWidth + 24
    implicitHeight: 30
    radius: height / 2
    color: Style.glass
    border.width: 1
    border.color: Style.glassBorder

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 8
        Rectangle {
            width: 8; height: 8; radius: 4
            anchors.verticalCenter: parent.verticalCenter
            color: chip.active ? chip.activeColor : Style.textDim
            SequentialAnimation on opacity {
                running: chip.active
                loops: Animation.Infinite
                NumberAnimation { to: 0.45; duration: 900; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
            }
        }
        Text {
            id: label
            color: Style.text
            font { family: Style.font; pixelSize: 13 }
        }
    }
}
