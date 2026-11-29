// Windows: no NetworkManager; the network is managed by Windows.
import QtQuick
QtObject {
    property string activeConnections: ""
    property string networkStatus: "Managed by Windows"
    property int connectivity: 4 // full
}
