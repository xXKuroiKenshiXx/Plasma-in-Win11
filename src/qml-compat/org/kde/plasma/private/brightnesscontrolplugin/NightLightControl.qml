import QtQuick
import org.kde.plasmawindows.native
// Windows Night light has no public API: the controls open its Settings page
QtObject {
    readonly property bool available: false
    readonly property bool enabled: false
    readonly property bool running: false
    readonly property bool inhibited: false
    readonly property bool inhibitedFromApplet: false
    readonly property bool daylight: true
    readonly property int currentTemperature: 6500
    readonly property int targetTemperature: 6500
    readonly property int mode: 0
    readonly property var currentTransitionEndTime: 0
    readonly property var scheduledTransitionStartTime: 0
    function toggleInhibition() { NativeBackend.openSettings("nightlight") }
}
