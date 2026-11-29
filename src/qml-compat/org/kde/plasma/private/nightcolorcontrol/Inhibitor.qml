import QtQuick
import org.kde.plasmawindows.native
// Windows Night light has no public API: toggling opens its Settings page
QtObject {
    readonly property int state: 0
    function inhibit() { NativeBackend.openSettings("nightlight") }
    function uninhibit() { NativeBackend.openSettings("nightlight") }
}
