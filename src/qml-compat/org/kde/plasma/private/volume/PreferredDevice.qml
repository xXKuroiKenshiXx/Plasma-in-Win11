pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
// the Windows default output / input device (Core Audio)
QtObject {
    readonly property var sink: NativeBackend.defaultSinkObject
    readonly property var source: NativeBackend.defaultSourceObject
}
