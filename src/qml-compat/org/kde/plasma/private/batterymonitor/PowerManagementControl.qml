import QtQuick
import org.kde.plasmawindows.native
// inhibition = a Windows power request that keeps the PC and screen awake
QtObject {
    readonly property bool isManuallyInhibited: NativeBackend.sleepInhibited
    readonly property bool isManuallyInhibitedError: false
    readonly property var inhibitions: []
    readonly property var blockedInhibitions: []
    readonly property bool isLidPresent: NativeBackend.lidPresent
    readonly property bool triggersLidAction: false
    readonly property bool hasInhibition: NativeBackend.sleepInhibited
    property bool isSilent: false
    function inhibit(reason) { NativeBackend.inhibitSleep(reason) }
    function uninhibit() { NativeBackend.uninhibitSleep() }
}
