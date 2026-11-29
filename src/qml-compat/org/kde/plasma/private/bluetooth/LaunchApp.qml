pragma Singleton
import QtQuick
import org.kde.plasmawindows.native
QtObject {
    // pairing happens in Windows Settings; files go through the Windows Bluetooth file transfer wizard
    function launchWizard() { NativeBackend.openSettings("bluetooth") }
    function launchSendFile(ubi) { NativeBackend.openSettings("sendfile") }
    function runCommand(name, args) { NativeBackend.openSettings("bluetooth") }
}
