import QtQuick
import org.kde.plasmawindows.native
// Windows output devices
NativeFilterModel {
    // assigned once, not bound: a bindable property set while another binding
    // is evaluated (a singleton created on first use) counts as a binding loop
    Component.onCompleted: sourceModel = NativeBackend.sinks
    readonly property var preferredSink: NativeBackend.defaultSinkObject
}
