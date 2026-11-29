# QML compatibility modules

Inert stand-ins for Linux-only QML modules that third-party Plasma widgets
import. Windows has no NetworkManager or BlueZ, so these report "nothing
available" instead of making the whole widget fail to load. They do not
control the network or Bluetooth: use Windows Settings for that.

| Module | Real backend on Linux | Here |
|---|---|---|
| `org.kde.plasma.networkmanagement` | NetworkManager | no connections listed, networking reported enabled |
| `org.kde.bluezqt` | BlueZ | no adapters, Bluetooth reported unavailable |

`scripts/package.ps1` copies them into the runtime's `qml` folder.
