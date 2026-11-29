import QtQuick
import org.kde.plasmawindows.native
// plasma-nm Handler on Windows: WLAN API and Windows.Devices.Radios
QtObject {
    readonly property bool scanning: NativeBackend.scanning
    readonly property bool hotspotSupported: false
    signal connectionActivationFailed(string connectionPath, string message)
    signal hotspotCreated()
    signal hotspotDisabled()
    signal wifiCodeReceived(string data, string ssid)

    property var _failures: Connections {
        target: NativeBackend
        function onConnectionFailed(ssid, message) { connectionActivationFailed(ssid, message) }
    }

    function enableWireless(enable) { NativeBackend.setWifiEnabled(enable) }
    function enableAirplaneMode(enable) { NativeBackend.setAirplaneMode(enable) }
    function enableNetworking(enable) { NativeBackend.setWifiEnabled(enable) }
    function enableWwan(enable) {}
    function requestScan(interfaceName) { NativeBackend.scan() }
    // connection and specific paths are SSIDs here (see NetworkModel)
    function activateConnection(connectionPath, devicePath, specificPath) {
        NativeBackend.connectWifi(specificPath || connectionPath, "")
    }
    function addAndActivateConnection(devicePath, specificPath, password) {
        NativeBackend.connectWifi(specificPath, password || "")
    }
    function deactivateConnection(connectionPath, devicePath) { NativeBackend.disconnectWifi() }
    function disconnectAll() { NativeBackend.disconnectWifi() }
    function removeConnection(connectionPath) { NativeBackend.forgetWifi(connectionPath) }
    function requestWifiCode(connectionPath, ssid, securityType) { NativeBackend.openSettings("wifi") }
    function createHotspot() { NativeBackend.openSettings("hotspot") }
    function stopHotspot() { NativeBackend.openSettings("hotspot") }
}
