// Windows: these actions do nothing; use Windows Settings > Network.
import QtQuick
QtObject {
    property bool hotspotSupported: false
    property bool scanning: false
    property bool airplaneModeEnabled: false
    signal connectionActivationFailed(string connectionPath, string message)
    function enableAirplaneMode(enable) {}
    function enableNetworking(enable) {}
    function enableWireless(enable) {}
    function enableWwan(enable) {}
    function requestScan(interfaceName) {}
    function activateConnection(connection, device, specificObject) {}
    function addAndActivateConnection(device, specificObject, password) {}
    function deactivateConnection(connection, device) {}
    function disconnectAll() {}
    function removeConnection(connection) {}
    function createHotspot() {}
    function stopHotspot() {}
}
