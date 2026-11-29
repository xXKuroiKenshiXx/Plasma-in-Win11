// Dashboard.qml - control panel: status, session, Explorer, sign-in shell,
// tools and the activity log.
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: dash
    signal reinstall()

    ListModel { id: logModel }
    Connections {
        target: app
        function onLogLine(line) {
            logModel.append({ line: line })
            logView.positionViewAtEnd()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 20

        // ---- header ---------------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Image { source: "qrc:/assets/logo.png"; Layout.preferredWidth: 52; Layout.preferredHeight: 52; mipmap: true }
            Column {
                Text { text: "Plasma for Windows"; color: Style.text; font { family: Style.font; pixelSize: 24; weight: Font.Bold } }
                Text { text: app.windowsVersion; color: Style.textDim; font { family: Style.font; pixelSize: 13 } }
            }
            Item { Layout.fillWidth: true }
            StatusChip { text: app.plasmaRunning ? app.t("Plasma running") : app.t("Plasma stopped"); active: app.plasmaRunning }
            StatusChip { text: app.explorerRunning ? app.t("Explorer running") : app.t("Explorer closed"); active: app.explorerRunning; activeColor: Style.accent }
            StatusChip { visible: app.testMode; text: app.t("Test mode"); active: true; activeColor: Style.warning }
            StatusChip { visible: app.plasmaIsShell; text: app.t("Plasma is your shell"); active: true; activeColor: Style.accent2 }
        }

        // ---- cards: 2 x 2, every card a 2-column grid of equal buttons --------------
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 20
            rowSpacing: 20
            uniformCellWidths: true

            GlassCard {
                title: app.t("Plasma session")
                Layout.fillWidth: true
                Layout.preferredHeight: 176
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 12
                    uniformCellWidths: true
                    GlassButton { Layout.fillWidth: true; accent: !app.plasmaRunning; text: app.t("Start Plasma"); enabled: !app.busy && !app.plasmaRunning; onClicked: app.startPlasma() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Stop Plasma"); enabled: !app.busy && app.plasmaRunning; onClicked: app.stopPlasma() }
                    GlassButton { Layout.fillWidth: true; text: app.testMode ? app.t("End test") : app.t("Test without Explorer"); enabled: !app.busy; onClicked: app.testMode ? app.stopTest() : app.startTest(minutes.value) }
                    MinutesStepper { id: minutes; Layout.fillWidth: true }
                }
            }

            GlassCard {
                title: app.t("Windows Explorer")
                Layout.fillWidth: true
                Layout.preferredHeight: 176
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 12
                    uniformCellWidths: true
                    GlassButton { Layout.fillWidth: true; text: app.t("Close Explorer"); enabled: !app.busy && app.explorerRunning; onClicked: app.closeExplorer() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Start Explorer"); enabled: !app.busy && !app.explorerRunning; onClicked: app.startExplorer() }
                    GlassButton { Layout.fillWidth: true; Layout.columnSpan: 2; text: app.t("Restart Explorer"); enabled: !app.busy && app.explorerRunning; onClicked: app.restartExplorer() }
                }
            }

            GlassCard {
                title: app.t("Shell at sign-in (this user only)")
                Layout.fillWidth: true
                Layout.preferredHeight: 176
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 12
                    uniformCellWidths: true
                    GlassButton { Layout.fillWidth: true; accent: !app.plasmaIsShell; text: app.t("Use Plasma as shell"); enabled: !app.busy && !app.plasmaIsShell; onClicked: confirmShell.open() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Back to Explorer"); enabled: !app.busy && app.plasmaIsShell; onClicked: app.useExplorerAsShell() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Back up setting"); enabled: !app.busy; onClicked: app.backupShell() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Restore backup"); enabled: !app.busy && app.hasShellBackup; onClicked: app.restoreShell() }
                }
            }

            GlassCard {
                title: app.t("Tools")
                Layout.fillWidth: true
                Layout.preferredHeight: 176
                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 12
                    uniformCellWidths: true
                    GlassButton { Layout.fillWidth: true; text: app.t("Import Windows taskbar pins"); enabled: !app.busy && app.plasmaRunning; onClicked: app.importTaskbarPins() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Check installation"); enabled: !app.busy; onClicked: app.checkRuntime() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Open logs folder"); onClicked: app.openLogsFolder() }
                    GlassButton { Layout.fillWidth: true; text: app.t("Reinstall..."); enabled: !app.busy && !app.plasmaRunning; onClicked: dash.reinstall() }
                }
            }
        }

        // ---- activity log ------------------------------------------------------------------
        GlassCard {
            title: app.t("Activity")
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: logView
                anchors.fill: parent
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
