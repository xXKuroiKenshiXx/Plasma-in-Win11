pragma Singleton
import QtQuick
QtObject {
    enum ConnectionStatus {
        UnknownState = 0,
        Activating = 1,
        Activated = 2,
        Deactivating = 3,
        Deactivated = 4
    }
    enum ConnectionType {
        UnknownConnectionType = 0,
        Adsl = 1,
        Bluetooth = 2,
        Bond = 3,
        Bridge = 4,
        Cdma = 5,
        Gsm = 6,
        Infiniband = 7,
        OLPCMesh = 8,
        Pppoe = 9,
        Vlan = 10,
        Vpn = 11,
        Wimax = 12,
        Wired = 13,
        Wireless = 14,
        Team = 15,
        Generic = 16,
        Tun = 17,
        IpTunnel = 18,
        WireGuard = 19
    }
    enum SecurityType {
        NoneSecurity = 0,
        StaticWep = 1,
        DynamicWep = 2,
        Leap = 3,
        WpaPsk = 4,
        WpaEap = 5,
        Wpa2Psk = 6,
        Wpa2Eap = 7,
        SAE = 8,
        Wpa3SuiteB192 = 9,
        UnknownSecurity = -1
    }
}
