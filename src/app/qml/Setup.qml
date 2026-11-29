// Setup.qml - installer: welcome, compatibility check, location, install, done.
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

Item {
    id: setup
    signal done()

    property int step: 0
    property var checks: []
    property bool checking: false
    property bool checksPassed: false
    property string target: app.initialTarget
    property string localZip: app.initialZip
    property int percent: 0
    property string progressText: ""
    property bool installOk: false
    property string installError: ""

    property bool musicOn: true
    Component.onCompleted: app.playMusic(true)
    Component.onDestruction: app.playMusic(false)

    readonly property var steps: [app.t("Welcome"), app.t("Compatibility"), app.t("Location"), app.t("Install"), app.t("Finish")]

    function runChecks() {
        checking = true
        checks = []
        app.checkSystem(target)
    }

    Connections {
        target: app
        function onSystemChecked(results) {
            setup.checks = results
            setup.checking = false
            setup.checksPassed = !results.some(r => r.state === "failed")
        }
        function onInstallProgress(p, text) { setup.percent = p; setup.progressText = text }
        function onInstallFinished(ok, error) {
            setup.installOk = ok
            setup.installError = error
            setup.step = 4
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 24

        // ---- step rail --------------------------------------------------------
        GlassCard {
            Layout.preferredWidth: 250
            Layout.fillHeight: true

            Column {
                anchors.fill: parent
                spacing: 6

                // centered brand: glowing logo above the name
                Column {
                    width: parent.width
                    spacing: 12
                    topPadding: 8
                    bottomPadding: 28
                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "qrc:/assets/logo.png"
                        width: 84; height: 84
                        mipmap: true
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowColor: Style.accent
                            shadowBlur: 1.0
                            shadowOpacity: 0.55
                        }
                        SequentialAnimation on scale {
                            loops: Animation.Infinite
                            NumberAnimation { to: 1.05; duration: 2200; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1.0; duration: 2200; easing.type: Easing.InOutSine }
                        }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "Plasma for Windows"
                        color: Style.text
                        font { family: Style.font; pixelSize: 18; weight: Font.Bold }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "KDE Plasma 6"
                        color: Style.textDim
                        font { family: Style.font; pixelSize: 13 }
                    }
                }

                Repeater {
                    model: setup.steps
                    Rectangle {
                        required property int index
                        required property string modelData
                        width: parent.width
                        height: 44
                        radius: Style.radiusSmall
                        color: index === setup.step ? Style.glassHover : "transparent"
                        Behavior on color { ColorAnimation { duration: Style.normal } }
                        Row {
                            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                            spacing: 12
                            Rectangle {
                                width: 26; height: 26; radius: 13
                                color: index < setup.step ? Style.ok : (index === setup.step ? Style.accent : "transparent")
                                border.width: index > setup.step ? 1 : 0
                                border.color: Style.glassBorder
                                Behavior on color { ColorAnimation { duration: Style.normal } }
                                Text {
                                    anchors.centerIn: parent
                                    text: index < setup.step ? "✓" : (index + 1)
                                    color: index > setup.step ? Style.textDim : "#0b0e1a"
                                    font { family: Style.font; pixelSize: 13; weight: Font.Bold }
                                }
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData
                                color: index <= setup.step ? Style.text : Style.textDim
                                font { family: Style.font; pixelSize: 14 }
                            }
                        }
                    }
                }
            }
        }

        // ---- page ---------------------------------------------------------------
        GlassCard {
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 32

            StackLayout {
                id: stack
                anchors { left: parent.left; right: parent.right; top: parent.top; bottom: nav.top; bottomMargin: 20 }
                currentIndex: setup.step

                // 0 welcome
                Column {
                    spacing: 18
                    Text {
                        text: app.t("Welcome to Plasma for Windows")
                        color: Style.text
                        font { family: Style.font; pixelSize: 30; weight: Font.Bold }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        color: Style.textDim
                        lineHeight: 1.3
                        font { family: Style.font; pixelSize: 15 }
                        text: app.t("KDE Plasma 6 as a native Windows program: desktop, panel, launcher, widgets and Dolphin, next to your Windows apps. It installs for your user only, without administrator rights, and your current desktop does not change until you choose to try Plasma.")
                    }
                    Grid {
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 14
                        topPadding: 10
                        Repeater {
                            model: [
                                ["🪟", app.t("Runs on Windows itself: no Linux, WSL or virtual machine")],
                                ["🛟", app.t("Explorer comes back on its own if anything goes wrong")],
                                ["🎨", app.t("Themes, widgets and Kvantum from the KDE store")],
                                ["🔒", app.t("No telemetry, nothing leaves your PC")]
                            ]
                            Rectangle {
                                required property var modelData
                                width: (stack.width - 14) / 2
                                height: 64
                                radius: Style.radiusSmall
                                color: Style.glass
                                border.width: 1
                                border.color: Style.glassBorder
                                Row {
                                    anchors { fill: parent; margins: 14 }
                                    spacing: 12
                                    Text { text: modelData[0]; font.pixelSize: 22; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        width: parent.width - 46
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData[1]
                                        wrapMode: Text.WordWrap
                                        color: Style.text
                                        font { family: Style.font; pixelSize: 13 }
                                    }
                                }
                            }
                        }
                    }
                }

                // 1 compatibility
                Column {
                    spacing: 14
                    Text {
                        text: app.t("Checking your PC")
                        color: Style.text
                        font { family: Style.font; pixelSize: 26; weight: Font.Bold }
                    }
                    Text {
                        text: setup.checking ? app.t("One moment...") : (setup.checksPassed ? app.t("Everything is ready for Plasma.") : app.t("Plasma cannot be installed on this PC:"))
                        color: Style.textDim
                        font { family: Style.font; pixelSize: 15 }
                    }
                    Repeater {
                        model: setup.checks
                        Rectangle {
                            required property var modelData
                            required property int index
                            width: stack.width
                            height: 58
                            radius: Style.radiusSmall
                            color: Style.glass
                            border.width: 1
                            border.color: Style.glassBorder
                            opacity: 0
                            Component.onCompleted: appear.start()
                            NumberAnimation on opacity { id: appear; running: false; to: 1; duration: Style.normal }
                            Row {
                                anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
                                spacing: 14
                                Rectangle {
                                    width: 28; height: 28; radius: 14
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: modelData.state === "ok" ? Style.ok : (modelData.state === "warning" ? Style.warning : Style.failed)
                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.state === "ok" ? "✓" : (modelData.state === "warning" ? "!" : "✕")
                                        color: "#0b0e1a"
                                        font { pixelSize: 14; weight: Font.Bold }
                                    }
                                }
                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    Text { text: modelData.title; color: Style.text; font { family: Style.font; pixelSize: 15; weight: Font.Medium } }
                                    Text { text: modelData.detail; color: Style.textDim; font { family: Style.font; pixelSize: 13 } }
                                }
                            }
                        }
                    }
                    BusyIndicator { running: setup.checking; visible: running }
                }

                // 2 location
                Column {
                    spacing: 16
                    Text {
                        text: app.t("Where should Plasma be installed?")
                        color: Style.text
                        font { family: Style.font; pixelSize: 26; weight: Font.Bold }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        color: Style.textDim
                        font { family: Style.font; pixelSize: 14 }
                        text: app.t("Any folder works. About 1.2 GB is needed; the package is downloaded from the project's GitHub releases.")
                    }
                    Row {
                        spacing: 12
                        TextField {
                            id: targetField
                            width: stack.width - browse.width - 12
                            height: 42
                            text: setup.target
                            onTextChanged: setup.target = text
                            color: Style.text
                            font { family: Style.font; pixelSize: 14 }
                            leftPadding: 14
                            background: Rectangle { radius: Style.radiusSmall; color: Style.glass; border.width: 1; border.color: targetField.activeFocus ? Style.accent : Style.glassBorder }
                        }
                        GlassButton { id: browse; text: app.t("Browse..."); onClicked: folderDialog.open() }
                    }
                    CheckBox {
                        id: useZip
                        checked: app.initialZip.length > 0
                        text: app.t("Install from a zip file I already downloaded")
                        indicator: Rectangle {
                            x: useZip.leftPadding
                            anchors.verticalCenter: parent.verticalCenter
                            width: 22; height: 22; radius: 6
                            color: useZip.checked ? Style.accent : Style.glass
                            border.width: 1
                            border.color: useZip.checked ? Style.accent : Style.glassBorder
                            Behavior on color { ColorAnimation { duration: Style.fast } }
                            Text { anchors.centerIn: parent; visible: useZip.checked; text: "✓"; color: "#0b0e1a"; font { pixelSize: 14; weight: Font.Bold } }
                        }
                        contentItem: Text { leftPadding: useZip.indicator.width + 8; text: useZip.text; color: Style.text; font.family: Style.font; font.pixelSize: 14; verticalAlignment: Text.AlignVCenter }
                    }
                    Row {
                        visible: useZip.checked
                        spacing: 12
                        Text { width: stack.width - pick.width - 12; text: setup.localZip || app.t("No file chosen"); color: Style.textDim; elide: Text.ElideMiddle; anchors.verticalCenter: parent.verticalCenter; font { family: Style.font; pixelSize: 13 } }
                        GlassButton { id: pick; text: app.t("Choose..."); onClicked: zipDialog.open() }
                    }
                }

                // 3 installing
                Column {
                    spacing: 20
                    Text {
                        text: app.t("Installing Plasma...")
                        color: Style.text
                        font { family: Style.font; pixelSize: 26; weight: Font.Bold }
                    }
                    Rectangle {
                        width: stack.width
                        height: 12
                        radius: 6
                        color: Style.glass
                        Rectangle {
                            width: parent.width * setup.percent / 100
                            height: parent.height
                            radius: 6
                            Behavior on width { NumberAnimation { duration: Style.normal } }
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0; color: Style.accent }
                                GradientStop { position: 1; color: Style.accent2 }
                            }
                        }
                    }
                    Text { text: setup.progressText; color: Style.textDim; font { family: Style.font; pixelSize: 14 } }
                }

                // 4 finish
                Column {
                    spacing: 16
                    Text {
                        text: setup.installOk ? app.t("Plasma is installed.") : app.t("The installation did not finish")
                        color: Style.text
                        font { family: Style.font; pixelSize: 28; weight: Font.Bold }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.WordWrap
                        color: setup.installOk ? Style.textDim : Style.failed
                        font { family: Style.font; pixelSize: 15 }
                        text: setup.installOk ? app.t("A \"Plasma for Windows\" shortcut was added to the Start menu. Open the control panel to try Plasma next to Explorer, or without it.")
                                              : setup.installError + "\n\n" + app.t("Nothing on your system was changed.")
                    }
                }
            }

            // ---- navigation ----------------------------------------------------------
            Row {
                id: nav
                anchors { right: parent.right; bottom: parent.bottom }
                spacing: 12
                GlassButton {
                    text: app.t("< Back")
                    visible: setup.step > 0 && setup.step < 3 || (setup.step === 4 && !setup.installOk)
                    onClicked: setup.step = setup.step === 4 ? 2 : setup.step - 1
                }
                GlassButton {
                    accent: true
                    text: setup.step === 2 ? app.t("Install") : (setup.step === 4 ? (setup.installOk ? app.t("Open control panel") : app.t("Try again")) : app.t("Next >"))
                    visible: setup.step !== 3
                    enabled: !(setup.step === 1 && (setup.checking || !setup.checksPassed)) && !(setup.step === 2 && useZip.checked && !setup.localZip)
                    onClicked: {
                        if (setup.step === 0) { setup.step = 1; setup.runChecks() }
                        else if (setup.step === 1) setup.step = 2
                        else if (setup.step === 2) { setup.percent = 0; setup.step = 3; app.install(setup.target, useZip.checked ? setup.localZip : "") }
                        else if (setup.step === 4) { if (setup.installOk) setup.done(); else setup.step = 2 }
                    }
                }
            }
        }
    }

    // small round mute button, top-right
    Rectangle {
        id: muteButton
        anchors { top: parent.top; right: parent.right; margins: 40 }
        z: 10
        width: 36; height: 36; radius: 18
        color: muteArea.containsMouse ? Qt.rgba(1, 1, 1, 0.18) : Qt.rgba(1, 1, 1, 0.08)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.2)
        Behavior on color { ColorAnimation { duration: Style.fast } }
        Text {
            anchors.centerIn: parent
            text: setup.musicOn ? "♫" : "✕"
            color: Style.text
            font { family: Style.font; pixelSize: setup.musicOn ? 17 : 13 }
        }
        MouseArea {
            id: muteArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: { setup.musicOn = !setup.musicOn; app.playMusic(setup.musicOn) }
        }
        ToolTip.visible: muteArea.containsMouse
        ToolTip.text: setup.musicOn ? app.t("Mute music") : app.t("Play music")
    }

    FolderDialog {
        id: folderDialog
        onAccepted: setup.target = decodeURIComponent(selectedFolder.toString().replace("file:///", "")).replace(/\//g, "\\") + "\\PlasmaWindows"
    }
    FileDialog {
        id: zipDialog
        nameFilters: [app.t("Plasma runtime (*.zip)")]
        onAccepted: setup.localZip = decodeURIComponent(selectedFile.toString().replace("file:///", "")).replace(/\//g, "\\")
    }
}
