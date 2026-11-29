import QtQuick
QtObject {
    property bool audioFeedback: true
    property bool globalMute: false
    property int volumeStep: 5
    property bool raiseMaximumVolume: false
    property bool showVirtualDevices: false
    function save() {}
}
