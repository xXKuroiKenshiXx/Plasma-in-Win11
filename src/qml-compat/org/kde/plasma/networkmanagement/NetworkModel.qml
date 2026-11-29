import QtQuick
import org.kde.plasmawindows.native
// plasma-nm NetworkModel: the Wi-Fi networks Windows sees (one row per SSID)
NativeFilterModel {
    // assigned once, not bound: a bindable property set while another binding
    // is evaluated (a singleton created on first use) counts as a binding loop
    Component.onCompleted: sourceModel = NativeBackend.networks
    // role ids of NativeBackend.networks (Qt.UserRole + 1 + role position)
    enum Roles { SectionRole = 271, DelayModelUpdatesRole = 281 }
    function setDeviceStatisticsRefreshRateMs(devicePath, ms) {}
}
