import QtQuick
import org.kde.plasmawindows.native
QtObject {
    readonly property bool wirelessDeviceAvailable: NativeBackend.wifiAvailable
    readonly property bool wiredDeviceAvailable: NativeBackend.wiredConnected
    readonly property bool modemDeviceAvailable: false
    readonly property bool bluetoothAvailable: NativeBackend.bluetoothAvailable
}
