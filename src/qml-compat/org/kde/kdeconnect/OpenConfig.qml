pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
QtObject {
    function openConfiguration() { NativeBackend.openSettings("phone") }
    function openConfigurationForDevice(id) { NativeBackend.openSettings("phone") }
}
