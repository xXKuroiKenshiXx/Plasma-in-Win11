// Main.qml - window: intro, then the installer (no Plasma yet) or the
// dashboard (Plasma installed).
import QtQuick
import QtQuick.Window

Window {
    id: window
    width: 1120
    height: 720
    minimumWidth: 940
    minimumHeight: 640
    visible: true
    title: "Plasma for Windows"
    color: "#101321" // replaced by the Acrylic backdrop on Windows 11

    property string page: "intro"

    LiquidBackground { anchors.fill: parent }

    Loader {
        id: pages
        anchors.fill: parent
        sourceComponent: window.page === "intro" ? introPage : (window.page === "setup" ? setupPage : dashboardPage)
        onLoaded: {
            item.opacity = 0
            fadeIn.restart()
        }
        NumberAnimation { id: fadeIn; target: pages.item; property: "opacity"; to: 1; duration: Style.slow; easing.type: Easing.OutCubic }
    }

    Component {
        id: introPage
        Intro { onFinished: window.page = app.installed && !app.forceSetup ? "dashboard" : "setup" }
    }
    Component {
        id: setupPage
        Setup { onDone: window.page = "dashboard" }
    }
    Component {
        id: dashboardPage
        Dashboard { onReinstall: window.page = "setup" }
    }
}
