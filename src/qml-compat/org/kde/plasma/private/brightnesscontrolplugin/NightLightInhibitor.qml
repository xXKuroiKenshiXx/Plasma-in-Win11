pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
QtObject {
    readonly property bool inhibited: false
    function toggleInhibition() { NativeBackend.openSettings("nightlight") }
    function inhibit() { NativeBackend.openSettings("nightlight") }
    function uninhibit() { NativeBackend.openSettings("nightlight") }
}
