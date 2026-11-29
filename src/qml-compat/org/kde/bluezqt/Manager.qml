pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
// BluezQt::Manager on Windows: Windows.Devices.Radios and Windows.Devices.Bluetooth
QtObject {
    id: manager
    readonly property bool initialized: true
    readonly property bool operational: NativeBackend.bluetoothAvailable
    readonly property bool bluetoothOperational: NativeBackend.bluetoothAvailable && NativeBackend.bluetoothEnabled
    // writing it switches the Bluetooth radio, as rfkill does on Linux
    property bool bluetoothBlocked: !NativeBackend.bluetoothEnabled
    onBluetoothBlockedChanged: if (bluetoothBlocked === NativeBackend.bluetoothEnabled) NativeBackend.setBluetoothEnabled(!bluetoothBlocked)
    property var _sync: Connections {
        target: NativeBackend
        function onBluetoothChanged() { manager.bluetoothBlocked = !NativeBackend.bluetoothEnabled }
    }
    readonly property var adapters: NativeBackend.bluetoothAvailable ? [NativeBackend.adapter] : []
    readonly property var usableAdapter: adapters.length > 0 ? adapters[0] : null
    readonly property var devices: NativeBackend.deviceObjects
    readonly property var connectedDevices: NativeBackend.deviceObjects.filter(function (d) { return d.connected })
    readonly property var rfkill: QtObject {
        // Rfkill.State: Unblocked, SoftBlocked, HardBlocked, Unknown
        readonly property int state: NativeBackend.bluetoothAvailable ? (NativeBackend.bluetoothEnabled ? 0 : 1) : 3
    }
    signal adapterAdded(var adapter)
    signal adapterRemoved(var adapter)
    signal deviceAdded(var device)
    signal deviceRemoved(var device)
    signal deviceChanged(var device)
    function adapterForAddress(address) { return usableAdapter }
    function adapterForUbi(ubi) { return usableAdapter }
    function deviceForAddress(address) { return devices.find(function (d) { return d.address === address }) || null }
    function deviceForUbi(ubi) { return devices.find(function (d) { return d.ubi === ubi }) || null }
}
