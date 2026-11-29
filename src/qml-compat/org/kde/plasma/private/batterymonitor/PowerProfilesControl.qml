import QtQuick
import org.kde.plasmawindows.native
// Windows power mode (Settings > System > Power) as power-profiles-daemon profiles
QtObject {
    readonly property string activeProfile: NativeBackend.powerProfile
    readonly property string configuredProfile: NativeBackend.powerProfile
    readonly property string profileError: ""
    readonly property bool isPowerProfileDaemonInstalled: NativeBackend.powerProfilesAvailable
    readonly property bool isTlpInstalled: false
    readonly property var profiles: ["power-saver", "balanced", "performance"]
    readonly property string inhibitionReason: ""
    readonly property string degradationReason: ""
    readonly property var profileHolds: []
    property bool isSilent: false
    function setProfile(profile) { NativeBackend.setPowerProfile(profile) }
}
