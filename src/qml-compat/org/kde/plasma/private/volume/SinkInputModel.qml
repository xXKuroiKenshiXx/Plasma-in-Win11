import QtQuick
import org.kde.plasmawindows.native
// applications playing sound (Windows volume mixer sessions)
NativeFilterModel {
    // assigned once, not bound: a bindable property set while another binding
    // is evaluated (a singleton created on first use) counts as a binding loop
    Component.onCompleted: sourceModel = NativeBackend.streams
}
