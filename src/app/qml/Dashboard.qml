// Dashboard.qml - control panel: a sidebar with four sections.
//   Home      the Plasma session, Windows Explorer, quick actions
//   Services  each part of the session (open / restart / stop) and screenshots
//   System    sign-in shell, Windows Security, maintenance tools
//   Activity  what the actions did; copy it or open the logs folder
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: dash
    signal reinstall()

    property int section: 0
    readonly property var sections: [
        { icon: "\uE80F", title: app.t("Home") },
        { icon: "\uE71D", title: app.t("Services") },
        { icon: "\uE713", title: app.t("System") },
        { icon: "\uE81C", title: app.t("Activity") }
    ]

    // ---- inline components ----------------------------------------------------------
    component SectionTitle: Text {
        color: Style.text
        font { family: Style.font; pixelSize: 24; weight: Font.Bold }
    }

    component NavItem: Rectangle {
        id: nav
        property string icon
        property string text
        property bool selected: false
        signal clicked()
        implicitHeight: 44
        radius: Style.radiusSmall
        color: selected ? Qt.rgba(0.24, 0.68, 0.91, 0.22) : (navMouse.containsMouse ? Style.glass : "transparent")
        border.width: selected ? 1 : 0
        border.color: Qt.rgba(0.24, 0.68, 0.91, 0.5)
        Row {
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 12
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: nav.icon
                color: nav.selected ? Style.accent : Style.text
                font { family: Style.iconFont; pixelSize: 16 }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: nav.text
                color: Style.text
                font { family: Style.font; pixelSize: 14; weight: nav.selected ? Font.DemiBold : Font.Normal }
            }
        }
        MouseArea { id: navMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: nav.clicked() }
    }

    component ServiceRow: Rectangle {
        id: row
        property string componentId
        property string title
        property bool service
        readonly property bool on: app.running[componentId] === true
        implicitHeight: 48
        radius: Style.radiusSmall
        color: Style.glass
        border.width: 1
        border.color: Style.glassBorder
        RowLayout {
            anchors { fill: parent; leftMargin: 16; rightMargin: 10 }
            spacing: 10
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 10; radius: 5; color: row.on ? Style.ok : Style.textDim }
            Column {
                Layout.fillWidth: true
                Text { text: row.title; color: Style.text; font { family: Style.font; pixelSize: 14; weight: Font.DemiBold } }
                Text {
                    text: (row.service ? app.t("Service") : app.t("App")) + " - " + (row.on ? app.t("Running") : app.t("Stopped"))
                    color: Style.textDim; font { family: Style.font; pixelSize: 12 }
                }
            }
            GlassButton {
                Layout.preferredWidth: 140
                icon: row.service ? "\uE72C" : "\uE8A7"
                accent: !row.on
                text: row.service ? (row.on ? app.t("Restart") : app.t("Start")) : app.t("Open")
                enabled: !app.busy && app.installed
                onClicked: row.service && row.on ? app.restartComponent(row.componentId) : app.startComponent(row.componentId)
            }
            GlassButton {
                Layout.preferredWidth: 140
                icon: "\uE71A"
                text: row.service ? app.t("Stop") : app.t("Close")
                enabled: !app.busy && row.on
                onClicked: app.stopComponent(row.componentId)
            }
        }
    }

    // ---- log ----------------------------------------------------------------------------
    ListModel { id: logModel }
    Connections {
        target: app
        function onLogLine(line) {
            logModel.append({ line: line })
            logView.positionViewAtEnd()
        }
    }
    function logText() {
        var lines = []
        for (var i = 0; i < logModel.count; ++i) lines.push(logModel.get(i).line)
        return lines.join("\n")
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 20

        // ---- sidebar ------------------------------------------------------------------
        GlassCard {
            Layout.preferredWidth: 230
            Layout.fillHeight: true
            padding: 16

            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                Image { Layout.alignment: Qt.AlignHCenter; source: "qrc:/assets/logo.png"; Layout.preferredWidth: 60; Layout.preferredHeight: 60; mipmap: true }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Plasma for Windows"
                    color: Style.text
                    font { family: Style.font; pixelSize: 16; weight: Font.Bold }
                }
                Text {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 16
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: app.windowsVersion
                    color: Style.textDim
                    font { family: Style.font; pixelSize: 11 }
                }

                Repeater {
                    model: dash.sections
                    NavItem {
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        icon: modelData.icon
                        text: modelData.title
                        selected: dash.section === index
                        onClicked: dash.section = index
                    }
                }

                Item { Layout.fillHeight: true }

                StatusChip { Layout.fillWidth: true; text: app.plasmaRunning ? app.t("Plasma running") : app.t("Plasma stopped"); active: app.plasmaRunning }
                StatusChip { Layout.fillWidth: true; text: app.explorerRunning ? app.t("Explorer running") : app.t("Explorer closed"); active: app.explorerRunning; activeColor: Style.accent }
                StatusChip { Layout.fillWidth: true; visible: app.testMode; text: app.t("Test mode"); active: true; activeColor: Style.warning }
                StatusChip { Layout.fillWidth: true; visible: app.plasmaIsShell; text: app.t("Plasma is your shell"); active: true; activeColor: Style.accent2 }
            }
        }

        // ---- sections -----------------------------------------------------------------
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: dash.section

            // Home
            ColumnLayout {
                spacing: 20
                SectionTitle { text: app.t("Home") }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2; columnSpacing: 20; rowSpacing: 20; uniformCellWidths: true
                    GlassCard {
                        title: app.t("Plasma session")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 176
                        GridLayout {
                            anchors.fill: parent
                            columns: 2; columnSpacing: 12; rowSpacing: 12; uniformCellWidths: true
                            GlassButton { Layout.fillWidth: true; icon: "\uE768"; accent: !app.plasmaRunning; text: app.t("Start Plasma"); enabled: !app.busy && !app.plasmaRunning; onClicked: app.startPlasma() }
                            GlassButton { Layout.fillWidth: true; icon: "\uE71A"; text: app.t("Stop Plasma"); enabled: !app.busy && app.plasmaRunning; onClicked: app.stopPlasma() }
                            GlassButton { Layout.fillWidth: true; icon: "\uE7E8"; text: app.testMode ? app.t("End test") : app.t("Test without Explorer"); enabled: !app.busy; onClicked: app.testMode ? app.stopTest() : app.startTest(minutes.value) }
                            MinutesStepper { id: minutes; Layout.fillWidth: true }
                        }
                    }
                    GlassCard {
                        title: app.t("Windows Explorer")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 176
                        GridLayout {
                            anchors.fill: parent
                            columns: 2; columnSpacing: 12; rowSpacing: 12; uniformCellWidths: true
                            GlassButton { Layout.fillWidth: true; icon: "\uE711"; text: app.t("Close Explorer"); enabled: !app.busy && app.explorerRunning; onClicked: app.closeExplorer() }
                            GlassButton { Layout.fillWidth: true; icon: "\uEC50"; text: app.t("Start Explorer"); enabled: !app.busy && !app.explorerRunning; onClicked: app.startExplorer() }
                            GlassButton { Layout.fillWidth: true; Layout.columnSpan: 2; icon: "\uE72C"; text: app.t("Restart Explorer"); enabled: !app.busy && app.explorerRunning; onClicked: app.restartExplorer() }
                        }
                    }
                }
                GlassCard {
                    title: app.t("Quick actions")
                    Layout.fillWidth: true
                    Layout.preferredHeight: 120
                    GridLayout {
                        anchors.fill: parent
                        columns: 4; columnSpacing: 12; uniformCellWidths: true
                        GlassButton { Layout.fillWidth: true; icon: "\uE8B7"; text: "Dolphin"; enabled: app.installed; onClicked: app.startComponent("dolphin") }
                        GlassButton { Layout.fillWidth: true; icon: "\uE721"; text: app.t("Search"); enabled: app.installed; onClicked: app.startComponent("krunner") }
                        GlassButton { Layout.fillWidth: true; icon: "\uE722"; text: app.t("Screenshot"); enabled: app.plasmaRunning; onClicked: app.takeScreenshot(2) }
                        GlassButton { Layout.fillWidth: true; icon: "\uE713"; text: app.t("Settings"); enabled: app.installed; onClicked: app.startComponent("systemsettings") }
                    }
                }
                Item { Layout.fillHeight: true }
            }

            // Services
            ColumnLayout {
                spacing: 20
                SectionTitle { text: app.t("Services") }
                GlassCard {
                    title: app.t("Parts of the Plasma session")
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ListView {
                        anchors.fill: parent
                        clip: true
                        spacing: 6
                        model: app.components
                        delegate: ServiceRow {
                            required property var modelData
                            width: ListView.view.width
                            componentId: modelData.id
                            title: modelData.title
                            service: modelData.service
                        }
                    }
                }
                GlassCard {
                    title: app.t("Screenshots")
                    Layout.fillWidth: true
                    Layout.preferredHeight: 120
                    GridLayout {
                        anchors.fill: parent
                        columns: 3; columnSpacing: 12; uniformCellWidths: true
                        GlassButton { Layout.fillWidth: true; icon: "\uE7F4"; text: app.t("Whole screen"); enabled: app.plasmaRunning; onClicked: app.takeScreenshot(0) }
                        GlassButton { Layout.fillWidth: true; icon: "\uE737"; text: app.t("Active window"); enabled: app.plasmaRunning; onClicked: app.takeScreenshot(1) }
                        GlassButton { Layout.fillWidth: true; icon: "\uE722"; text: app.t("Region"); enabled: app.plasmaRunning; onClicked: app.takeScreenshot(2) }
                    }
                }
            }

            // System
            ColumnLayout {
                spacing: 20
                SectionTitle { text: app.t("System") }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2; columnSpacing: 20; rowSpacing: 20; uniformCellWidths: true
                    GlassCard {
                        title: app.t("Shell at sign-in (this user only)")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 176
                        GridLayout {
                            anchors.fill: parent
                            columns: 2; columnSpacing: 12; rowSpacing: 12; uniformCellWidths: true
                            GlassButton { Layout.fillWidth: true; icon: "\uE80F"; accent: !app.plasmaIsShell; text: app.t("Use Plasma as shell"); enabled: !app.busy && !app.plasmaIsShell; onClicked: confirmShell.open() }
                            GlassButton { Layout.fillWidth: true; icon: "\uEC50"; text: app.t("Back to Explorer"); enabled: !app.busy && app.plasmaIsShell; onClicked: app.useExplorerAsShell() }
                            GlassButton { Layout.fillWidth: true; icon: "\uE74E"; text: app.t("Back up setting"); enabled: !app.busy; onClicked: app.backupShell() }
                            GlassButton { Layout.fillWidth: true; icon: "\uE777"; text: app.t("Restore backup"); enabled: !app.busy && app.hasShellBackup; onClicked: app.restoreShell() }
                        }
                    }
                    GlassCard {
                        title: app.t("Windows Security")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 176
                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 10
                            Text {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                wrapMode: Text.WordWrap
                                elide: Text.ElideRight
                                color: Style.textDim
                                font { family: Style.font; pixelSize: 12 }
                                text: app.folderProtection
                                      ? app.t("Controlled folder access is on and can block Dolphin and screenshots. Allow the Plasma programs; the protection stays on.")
                                      : app.t("Controlled folder access is off: nothing to allow.")
                            }
                            GlassButton { Layout.fillWidth: true; icon: "\uEA18"; accent: app.folderProtection; text: app.t("Allow Plasma programs"); enabled: !app.busy && app.folderProtection && app.installed; onClicked: app.allowInWindowsSecurity() }
                        }
                    }
                }
                GlassCard {
                    title: app.t("Tools")
                    Layout.fillWidth: true
                    Layout.preferredHeight: 120
                    GridLayout {
                        anchors.fill: parent
                        columns: 3; columnSpacing: 12; uniformCellWidths: true
                        GlassButton { Layout.fillWidth: true; icon: "\uE8A5"; text: app.t("Import Windows taskbar pins"); enabled: !app.busy && app.plasmaRunning; onClicked: app.importTaskbarPins() }
                        GlassButton { Layout.fillWidth: true; icon: "\uE73E"; text: app.t("Check installation"); enabled: !app.busy; onClicked: app.checkRuntime() }
                        GlassButton { Layout.fillWidth: true; icon: "\uE896"; text: app.t("Reinstall..."); enabled: !app.busy && !app.plasmaRunning; onClicked: dash.reinstall() }
                    }
                }
                Item { Layout.fillHeight: true }
            }

            // Activity
            ColumnLayout {
                spacing: 20
                SectionTitle { text: app.t("Activity") }
                GlassCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ListView {
                        id: logView
                        anchors { fill: parent; bottomMargin: 60 }
                        clip: true
                        model: logModel
                        spacing: 4
                        delegate: Text {
                            required property string line
                            width: logView.width
                            text: line
                            wrapMode: Text.WrapAnywhere
                            color: line.indexOf("ERROR") === 0 ? Style.failed : (line.indexOf("WARNING") === 0 || line.indexOf("AVISO") === 0 ? Style.warning : Style.text)
                            font { family: "Cascadia Mono, Consolas"; pixelSize: 13 }
                        }
                        Text {
                            anchors.centerIn: parent
                            visible: logModel.count === 0
                            text: app.busy ? app.t("Working...") : app.t("Nothing yet - actions show their progress here.")
                            color: Style.textDim
                            font { family: Style.font; pixelSize: 13 }
                        }
                    }
                    GridLayout {
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        columns: 2; columnSpacing: 12; uniformCellWidths: true
                        GlassButton { Layout.fillWidth: true; icon: "\uE8C8"; text: app.t("Copy log"); enabled: logModel.count > 0; onClicked: app.copyText(dash.logText()) }
                        GlassButton { Layout.fillWidth: true; icon: "\uE838"; text: app.t("Open logs folder"); onClicked: app.openLogsFolder() }
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmShell
        anchors.centerIn: parent
        modal: true
        width: 520
        padding: 24
        background: Rectangle { radius: Style.radius; color: "#1b1f33"; border.color: Style.glassBorder }
        contentItem: Text {
            wrapMode: Text.WordWrap
            color: Style.text
            font { family: Style.font; pixelSize: 14 }
            text: app.t("Make Plasma your shell for this Windows user?\n\nIt takes effect at your next sign-in. If Plasma keeps crashing, Explorer is started automatically. To undo: run this program and choose \"Back to Explorer\" (Ctrl+Shift+Esc > Run new task opens it).")
        }
        footer: Row {
            layoutDirection: Qt.RightToLeft
            spacing: 10
            padding: 18
            GlassButton { accent: true; text: app.t("Use Plasma as shell"); onClicked: { confirmShell.close(); app.usePlasmaAsShell() } }
            GlassButton { text: app.t("Cancel"); onClicked: confirmShell.close() }
        }
    }
}
