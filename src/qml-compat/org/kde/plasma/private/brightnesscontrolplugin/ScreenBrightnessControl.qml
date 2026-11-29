import QtQuick
import org.kde.plasmawindows.native
// monitors through DDC/CI, a laptop panel through WMI
QtObject {
    enum StepAction { Increase, Decrease, IncreaseSmall, DecreaseSmall }
    readonly property bool isBrightnessAvailable: NativeBackend.brightnessAvailable
    property bool isSilent: false
    readonly property var displays: NativeBackend.displays
    function setBrightness(displayName, value) { NativeBackend.setBrightness(displayName, value) }
    function adjustBrightnessRatio(ratio) {
        for (var i = 0; i < displays.count; ++i) {
            var d = displays.get(i)
            NativeBackend.setBrightness(d.displayName, Math.round(d.maxBrightness * ratio))
        }
    }
    function adjustBrightnessStep(action) {
        var up = action === 0 || action === 2
        var step = action <= 1 ? 0.05 : 0.01
        for (var i = 0; i < displays.count; ++i) {
            var d = displays.get(i)
            var v = d.brightness + Math.round(d.maxBrightness * step) * (up ? 1 : -1)
            NativeBackend.setBrightness(d.displayName, Math.max(0, Math.min(d.maxBrightness, v)))
        }
    }
}
