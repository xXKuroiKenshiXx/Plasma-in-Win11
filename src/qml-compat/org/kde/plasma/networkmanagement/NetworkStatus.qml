import QtQuick
import org.kde.plasmawindows.native
// plasma-nm NetworkStatus on Windows: WLAN API and the network list manager
QtObject {
    // "<device>: Connected to <name>" lines, as plasma-nm formats them
    readonly property string activeConnections: NativeBackend.connectedSsid !== ""
        ? "Wi-Fi: Connected to " + NativeBackend.connectedSsid
        : (NativeBackend.wiredConnected ? "Ethernet: Connected to Ethernet" : "Disconnected")
    readonly property string networkStatus: activeConnections
    // NetworkManager connectivity: 1 none, 3 limited, 4 full
    readonly property int connectivity: NativeBackend.internet ? 4
        : (NativeBackend.connectedSsid !== "" || NativeBackend.wiredConnected ? 3 : 1)
}
