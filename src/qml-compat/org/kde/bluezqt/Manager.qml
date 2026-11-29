// Windows: no BlueZ; no adapters. Bluetooth is managed in Windows Settings.
pragma Singleton
import QtQuick
QtObject {
    readonly property bool initialized: true
    readonly property bool operational: false
    readonly property bool bluetoothOperational: false
    property bool bluetoothBlocked: true
    readonly property var adapters: []
    readonly property var devices: []
    readonly property var usableAdapter: null
    signal adapterAdded(var adapter)
    signal adapterRemoved(var adapter)
    signal deviceAdded(var device)
    signal deviceRemoved(var device)
    signal deviceChanged(var device)
    function adapterForAddress(address) { return null }
    function adapterForUbi(ubi) { return null }
    function deviceForAddress(address) { return null }
    function deviceForUbi(ubi) { return null }
}
