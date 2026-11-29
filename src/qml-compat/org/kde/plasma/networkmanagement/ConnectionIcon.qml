import QtQuick
import org.kde.plasmawindows.native
QtObject {
    readonly property bool connecting: false
    readonly property bool needsPortal: false
    // set by applets from NetworkStatus.connectivity (NetworkManager numbers)
    property int connectivity: 4
    readonly property string connectionIcon: {
        if (NativeBackend.airplaneMode)
            return "network-flightmode-on"
        if (NativeBackend.wiredConnected)
            return "network-wired-activated"
        if (NativeBackend.connectedSsid !== "") {
            var s = NativeBackend.connectedSignal
            return "network-wireless-connected-" + (s >= 80 ? 100 : s >= 55 ? 75 : s >= 30 ? 50 : s >= 5 ? 25 : 0)
        }
        return NativeBackend.wifiEnabled ? "network-wireless-disconnected" : "network-disconnect"
    }
    readonly property string connectionTooltipIcon: connectionIcon
}
