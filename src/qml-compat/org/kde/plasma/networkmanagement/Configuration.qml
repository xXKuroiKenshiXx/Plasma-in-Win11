pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
QtObject {
    property bool airplaneModeEnabled: NativeBackend.airplaneMode
    onAirplaneModeEnabledChanged: if (airplaneModeEnabled !== NativeBackend.airplaneMode) NativeBackend.setAirplaneMode(airplaneModeEnabled)
    property var _sync: Connections {
        target: NativeBackend
        function onNetworkChanged() { airplaneModeEnabled = NativeBackend.airplaneMode }
    }
    property string hotspotConnectionPath: ""
    property string hotspotName: ""
    property string hotspotPassword: ""
    property bool unlockModemOnDetection: false
    property bool manageVirtualConnections: false
    property bool showPasswordDialog: true
    property bool systemConnectionsByDefault: false
}
