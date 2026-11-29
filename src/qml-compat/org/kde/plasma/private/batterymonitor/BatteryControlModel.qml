import QtQuick
import org.kde.plasmawindows.native
// the battery Windows reports (GetSystemPowerStatus)
ListModel {
    id: batteries
    enum State { NoCharge, Charging, Discharging, FullyCharged }
    readonly property bool hasBatteries: NativeBackend.batteryPresent
    readonly property bool hasCumulative: NativeBackend.batteryPresent
    readonly property bool hasInternalBatteries: NativeBackend.batteryPresent
    readonly property int percent: NativeBackend.batteryPercent
    readonly property bool pluggedIn: NativeBackend.pluggedIn
    readonly property int state: NativeBackend.charging ? 1
        : (NativeBackend.pluggedIn ? (NativeBackend.batteryPercent >= 99 ? 3 : 0) : 2)
    readonly property real remainingMsec: NativeBackend.batteryMinutesLeft > 0 ? NativeBackend.batteryMinutesLeft * 60000 : 0
    readonly property real smoothedRemainingMsec: remainingMsec
    readonly property int chargeStopThreshold: 100
    function _update() {
        clear()
        if (NativeBackend.batteryPresent)
            append({ Percent: percent, Capacity: 100, Energy: 0, PluggedIn: true, IsPowerSupply: true,
                     ChargeState: state, PrettyName: "Battery", Type: "Battery", Vendor: "", Product: "" })
    }
    property var _sync: Connections {
        target: NativeBackend
        function onBatteryChanged() { batteries._update() }
    }
    Component.onCompleted: _update()
}
