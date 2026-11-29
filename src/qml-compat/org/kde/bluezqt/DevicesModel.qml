import QtQuick
import org.kde.plasmawindows.native
// paired Bluetooth devices (classic and Low Energy)
NativeFilterModel {
    // assigned once, not bound: a bindable property set while another binding
    // is evaluated (a singleton created on first use) counts as a binding loop
    Component.onCompleted: sourceModel = NativeBackend.bluetoothDevices
}
