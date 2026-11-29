# Linux QML modules on Windows

Third-party Plasma widgets import QML modules that, on Linux, talk to system
services Windows does not have (NetworkManager, BlueZ, PulseAudio, UPower,
power-profiles-daemon, ksystemstats). Each folder here is a module with the
same name and the same QML API, implemented on the Windows counterpart, so
those widgets load and work unchanged:

| Linux module | Linux service | Windows implementation |
|---|---|---|
| `org.kde.plasma.networkmanagement`, `org.kde.networkmanager` | NetworkManager | WLAN API (Wi-Fi list, connect with saved or new profile, disconnect, forget), network list manager (internet), `Windows.Devices.Radios` (Wi-Fi on/off, airplane mode) |
| `org.kde.bluezqt`, `org.kde.plasma.private.bluetooth` | BlueZ | `Windows.Devices.Radios` (on/off), `Windows.Devices.Bluetooth` (paired classic and LE devices, connection state); pairing and connecting open Windows Settings, sending files opens `fsquirt` |
| `org.kde.plasma.private.volume` | PulseAudio / PipeWire | Core Audio: output and input devices, default device, volume and mute, per-application volume (mixer sessions) |
| `org.kde.plasma.private.brightnesscontrolplugin` | PowerDevil | DDC/CI for external monitors, WMI for a laptop panel; Night light opens its Settings page (no public API) |
| `org.kde.plasma.private.batterymonitor` | UPower, power-profiles-daemon | `GetSystemPowerStatus`, Windows power mode, power requests to keep the PC awake |
| `org.kde.kdeconnect` | KDE Connect | opens Phone Link |
| `org.kde.ksysguard.sensors` | ksystemstats | `Sensor` and `SensorDataModel` with ksystemstats ids: CPU total, per core and frequency, memory and page file, network rates, system drive, uptime, system and Plasma versions |
| `org.kde.plasma.private.nightcolorcontrol` | KWin Night Color | opens the Night light Settings page |

The Windows code is one plugin, `native/` (module
`org.kde.plasmawindows.native`, singleton `NativeBackend`); every module here
re-exports it (`import ... auto` in its `qmldir`) and adds the Linux names in
QML. All Windows calls run on a worker thread and are polled every few
seconds. `scripts/build.ps1` builds it into `build/qml`, `scripts/package.ps1`
ships it in the runtime's `qml` folder.

Two more Linux services are bridged outside this folder: media players
(MPRIS over D-Bus) by the tray host (`src/trayhost/mprisbridge.cpp`, from
Windows' media sessions), and the Plasma5Support data engines are built
(`patches/plasma5support`).

Not available on Windows: temperature sensors (no API without
administrator rights), Bluetooth media player controls (AVRCP), mobile
broadband, hotspot and VPN management (they open Windows Settings), keyboard
backlight, Night light control.
