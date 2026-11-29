import QtQuick
import org.kde.plasmawindows.native
QtObject {
    readonly property bool networkingEnabled: true
    readonly property bool wirelessEnabled: NativeBackend.wifiEnabled
    readonly property bool wirelessHwEnabled: NativeBackend.wifiAvailable
    readonly property bool wwanEnabled: false
    readonly property bool wwanHwEnabled: false
}
