// Style.qml - colors, radii and motion shared by every view ("Liquid Glass":
// translucent layers over the Windows Acrylic backdrop, Plasma blue accent).
pragma Singleton
import QtQuick

QtObject {
    readonly property color accent: "#3daee9"        // Plasma / Breeze blue
    readonly property color accent2: "#7b5cff"       // violet for gradients
    readonly property color windowsBlue: "#0067c0"
    readonly property color ok: "#3ddc97"
    readonly property color warning: "#ffc857"
    readonly property color failed: "#ff6b6b"

    readonly property color text: "#f4f6fb"
    readonly property color textDim: Qt.rgba(1, 1, 1, 0.62)
    readonly property color glass: Qt.rgba(1, 1, 1, 0.075)
    readonly property color glassHover: Qt.rgba(1, 1, 1, 0.13)
    readonly property color glassBorder: Qt.rgba(1, 1, 1, 0.16)
    readonly property color glassHighlight: Qt.rgba(1, 1, 1, 0.22)
    readonly property color shade: Qt.rgba(0.03, 0.04, 0.09, 0.74)

    readonly property int radius: 18
    readonly property int radiusSmall: 12
    readonly property int spacing: 16
    readonly property int fast: 140
    readonly property int normal: 260
    readonly property int slow: 520

    readonly property string font: "Segoe UI Variable Display"
    // Windows 11 icon font (Windows 10: Segoe MDL2 Assets has the same codes)
    readonly property string iconFont: Qt.fontFamilies().indexOf("Segoe Fluent Icons") >= 0 ? "Segoe Fluent Icons" : "Segoe MDL2 Assets"
}
