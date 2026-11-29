import QtQuick
import org.kde.plasmawindows.native
QtObject {
    function play(sinkIndex) { NativeBackend.beep() }
}
