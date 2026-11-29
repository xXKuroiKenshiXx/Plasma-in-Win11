import QtQuick
QtObject {
    property string name: ""
    property string address: ""
    property bool powered: false
    property bool discoverable: false
    property bool discovering: false
    readonly property var devices: []
}
