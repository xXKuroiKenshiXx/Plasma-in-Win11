![Plasma for Windows](assets/banner.png)

<p align="center">
  <a href="https://github.com/xXKuroiKenshiXx/Plasma-in-Win11/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/xXKuroiKenshiXx/Plasma-in-Win11?style=flat-square&color=3daee9"></a>
  <a href="https://github.com/xXKuroiKenshiXx/Plasma-in-Win11/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/xXKuroiKenshiXx/Plasma-in-Win11/total?style=flat-square&color=7b5cff"></a>
  <a href="https://github.com/xXKuroiKenshiXx/Plasma-in-Win11/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/xXKuroiKenshiXx/Plasma-in-Win11?style=flat-square"></a>
  <a href="https://github.com/xXKuroiKenshiXx/Plasma-in-Win11/network/members"><img alt="Forks" src="https://img.shields.io/github/forks/xXKuroiKenshiXx/Plasma-in-Win11?style=flat-square"></a>
  <img alt="Windows 11 24H2/25H2" src="https://img.shields.io/badge/Windows%2011-24H2%20%7C%2025H2-0067c0?style=flat-square&logo=windows11">
  <img alt="KDE Plasma 6.7" src="https://img.shields.io/badge/KDE%20Plasma-6.7-1d99f3?style=flat-square&logo=kde">
  <a href="LICENSE"><img alt="License GPL-2.0" src="https://img.shields.io/badge/license-GPL--2.0-lightgrey?style=flat-square"></a>
</p>

<img src="assets/demo.gif" width="100%" alt="Plasma on Windows 11: the desktop, KRunner finding Dolphin and the Windows Calculator">

<img src="assets/app-demo.gif" width="100%" alt="Installer and control panel: intro, compatibility check, install, dashboard">

# Plasma for Windows 11

KDE Plasma 6 running as a native Windows program, able to replace
`explorer.exe` as the desktop shell. No Linux, WSL, VM, Wine or X11:
Plasma talks to Win32 and DWM directly, and Windows programs keep working
as usual.

Fork of [ChPu437/plasma-windows](https://github.com/ChPu437/plasma-windows)
(Windows 10 IoT LTSC 2021), retargeted at Windows 11 24H2/25H2 (builds
26100/26200). Built with KDE Craft: Qt 6, KDE Frameworks 6.28, Plasma
6.7.4, MSVC v143, Windows SDK 26100.

## Install

1. Download **`PlasmaForWindows.exe`** from the
   [latest release](https://github.com/xXKuroiKenshiXx/Plasma-in-Win11/releases/latest)
   and run it. It is a single file with everything it needs (no Qt or other
   downloads first).
2. After a short intro it checks your PC (Windows 11, x64, free space,
   access to the download), asks where to install and installs KDE Plasma
   for your user only (any folder, no administrator rights). The runtime is
   downloaded from this repository's releases and its SHA-256 is verified.
3. The control panel opens (English or Spanish, following your Windows
   language). It has four sections:
   - **Home**: **Start Plasma** (next to Explorer), **Test without
     Explorer** (Explorer comes back after the minutes you choose, or with
     **End test**), Explorer controls and quick actions (Dolphin, search,
     screenshot, settings).
   - **Services**: every part of the session (desktop and panel, tray,
     Alt+Tab, shortcuts, KRunner, Dolphin, System Settings) with its state
     and Start / Restart / Stop or Open / Close, plus screenshot buttons.
   - **System**: **Use Plasma as shell** at your next sign-in (this user
     only; **Back to Explorer** undoes it), Windows Security, taskbar pins
     import, installation check.
   - **Activity**: what each action did, **Copy log** and the logs folder.

### Windows Security and SmartScreen

Plasma for Windows does not need Microsoft Defender turned off, and you
should keep it on.

- **SmartScreen** may warn about `PlasmaForWindows.exe` because it is not
  signed: *More info* > *Run anyway*.
- **Controlled folder access** (Windows Security > Ransomware protection),
  when it is on, blocks unknown programs from writing to Documents,
  Pictures or Desktop: Dolphin copies and screenshots fail. The control
  panel shows this under **System > Windows Security**; **Allow Plasma
  programs** adds Dolphin, the tray host, plasmashell and the other Plasma
  programs to its allowed apps after one administrator prompt. The
  protection stays on. Until then, screenshots are saved in your user
  folder's `Screenshots` and the notification says so.

**Recovery, at any time:** `Ctrl+Shift+Esc` > *Run new task* >
`explorer.exe`, or `plasma-windows.exe --stop-test` / `--shell explorer`.
As the sign-in shell, Plasma restarts itself after a crash and hands over to
Explorer after three crashes in two minutes.

## What you get

| | |
|---|---|
| Desktop | folder view of your Desktop folder, wallpapers, widgets |
| Panel | Kickoff with your Windows programs and icons, task manager with live thumbnails, clock, system tray |
| Search | KRunner (`Alt+Space`), Kickoff (`Alt+F1`) |
| Without Explorer | tray icons and balloon notifications of Windows apps in Plasma, Plasma-style `Alt+Tab`, folders open in Dolphin, minimized windows only in the task manager, screenshots (`Print Screen` screen, `Alt+Print Screen` window, `Win+Shift+S` region) |
| Apps | Dolphin (file manager), System Settings |
| Customization | Plasma styles, global themes, colors, icons and widgets from the KDE store, extra Plasma widgets (kdeplasma-addons), Kvantum, plasmoidviewer |

Status per feature, measured on Windows 11 25H2:
[docs/windows11-test-matrix.md](docs/windows11-test-matrix.md).
Known gaps: [docs/plasma-compatibility-gaps.md](docs/plasma-compatibility-gaps.md).

### Themes and "dots"

Everything that is Plasma or Qt works: global themes, Plasma styles,
color schemes, icon and cursor themes, wallpapers, QML widgets and Kvantum
themes. Parts of a dot that depend on KWin, the Linux window manager, do
not apply on Windows: window decorations (Aurorae), KWin effects such as
blur or rounded corners, and KWin scripts. Windows draws the window frames.

### Linux widgets on Windows

Plasma widgets and themes are QML; most run as they are. Some import QML
modules that, on Linux, talk to system services Windows does not have.
Plasma for Windows ships those modules with the same names and APIs,
implemented on the Windows counterpart (`src/qml-compat`), so such widgets
(for example the KdeControlStation and Plasma Control Hub "control
centers") load and work unchanged:

| Linux module | Linux service | On Windows |
|---|---|---|
| `org.kde.plasma.networkmanagement` | NetworkManager | Wi-Fi list, connect (saved networks or a new password), disconnect, Wi-Fi on/off, airplane mode, wired and internet state |
| `org.kde.bluezqt`, `org.kde.plasma.private.bluetooth` | BlueZ | Bluetooth on/off, paired devices and their connection state; pairing and connecting open Windows Settings |
| `org.kde.plasma.private.volume` | PulseAudio / PipeWire | output and input devices, default device, volume, mute, per-application volume |
| `org.kde.plasma.private.brightnesscontrolplugin` | PowerDevil | monitor brightness (DDC/CI), laptop panel brightness |
| `org.kde.plasma.private.batterymonitor` | UPower, power-profiles-daemon | battery, Windows power mode, keep the PC awake |
| `org.kde.kdeconnect` | KDE Connect | opens Phone Link |
| `org.kde.ksysguard.sensors` | ksystemstats | CPU (total, per core, frequency), memory, page file, network rates, system drive, uptime |
| MPRIS media players (D-Bus) | the players' own MPRIS service | what Windows lists as playing (Spotify, browsers, Media Player...): title, artist, cover, play/pause/next/seek |
| Plasma5Support data engines | Plasma's data engines | built for Windows: time, executable (commands), power, devices, places, weather... |

Not available: temperature sensors (Windows exposes them only to
administrators), Bluetooth media controls, Night light control (no public
Windows API; it opens its Settings page), keyboard backlight, mobile
broadband, VPN and hotspot management. A widget that ships its own
compiled Linux plugin (a `.so` file) needs that plugin rebuilt for Windows;
commands a widget runs (`executable` engine) run in Windows' `cmd`, so Linux
shell commands in them do not work. Other Linux-only modules still fail
with `module "..." is not installed`:

| Needs | Examples | Why |
|---|---|---|
| global menu (`org.kde.plasma.appmenu`) | layouts with a top bar menu | needs apps that export their menus over D-Bus, which Windows apps do not |
| KWin | window decorations, effects, scripts, tiling | Windows draws and manages the windows |
| KScreen | display layout applets | Windows Settings manages displays |

Every widget runs inside `plasmashell`, as on Linux: a widget that hangs
freezes the desktop. Plasma for Windows restarts `plasmashell` by itself
after 20 seconds "not responding"; your programs stay open.

To add a widget to the panel, open the panel's own edit mode (right click
the panel > *Add Widgets*) or drag the widget onto the panel; double
clicking it in the desktop's widget list places it on the desktop.

## Performance

Measured on Windows 11 25H2 (build 26200), one 2560x1440 monitor, the same
programs open in both cases. Each shell is started fresh, left 60 s to
settle and sampled for 60 s.

| | Windows shell | Plasma | |
|---|---|---|---|
| Memory (private bytes) | 357 MB | **248 MB** | **31 % less** |
| Working set (orientative: shared DLLs are counted per process) | 574 MB | 532 MB | 7 % less |
| CPU while idle | 0.19 s per minute | 0.44 s per minute | Plasma uses more (0.7 % of one core) |
| Start until the taskbar shows | 0.3 s (warm restart) | 11.8 s | Explorer is faster |

Windows shell = `explorer` + `StartMenuExperienceHost` + `SearchHost` +
`ShellExperienceHost` (+ `Widgets` when enabled). Plasma = `plasmashell`,
`kded6`, `kactivitymanagerd`, `kglobalacceld`, `dbus-daemon`, `kioworker`,
the tray host and the Alt+Tab switcher, plus any Windows shell process still
running. KRunner starts on the first `Alt+Space` (as on Linux) and the Search
box UI is closed while Plasma replaces Explorer; both count in the numbers
above when they run.

## How it works with Windows

Plasma only changes per-user settings, each one undone automatically:

| While Plasma replaces Explorer | Undone when |
|---|---|
| a tray host owns the notification area (`Shell_TrayWnd`) and the shell window | Explorer comes back |
| `Alt+Tab` drawn by `pw-taskswitcher` (only while Explorer is not running) | Explorer comes back |
| folders opened by Windows programs go to Dolphin (`HKCU\Software\Classes`, old value backed up) | Explorer comes back or Plasma stops |
| minimized windows are hidden from the desktop (session setting, not saved) | sign-out |
| sign-in shell (`HKCU\...\Winlogon\Shell`, only with **Use Plasma as shell**) | **Back to Explorer** |

Nothing touches `HKLM`, no drivers, no DLL injection, no services.

## Privacy

- No telemetry, accounts or analytics.
- Network use: the installer downloads the release zip from this
  repository's GitHub releases. KDE components reach the network only when
  you ask them to (KDE store downloads, weather widget, ...).
- Local data: settings under `HKCU\Software\plasma-windows`, logs in
  `%LOCALAPPDATA%\plasma-win-session`, KDE settings in `%LOCALAPPDATA%`.
  Nothing leaves your machine.
- Release packages contain only runtime files; build-machine settings are
  excluded by `scripts/package.ps1`.

## Build

[docs/build-windows11.md](docs/build-windows11.md) has the full guide. In
short:

```powershell
powershell -File scripts\craft-setup.ps1 -CraftRoot <CraftRoot>   # overlay recipes + Craft settings
. <CraftRoot>\craft\craftenv.ps1
craft kde/plasma/plasma-desktop kde/plasma/systemsettings           # KDE stack (hours, once)
powershell -File scriptsuild.ps1 -CraftRoot <CraftRoot>          # this project's programs -> buildin
powershell -File scripts\package.ps1 -CraftRoot <CraftRoot>        # runtime zip + PlasmaForWindows.exe -> dist
```

## Layout

| Path | Contents |
|---|---|
| `src/app/` | `plasma-windows-app.exe`: the Qt Quick app (intro, compatibility check, installer, control panel) |
| `src/setup/` | the self-extracting stub of `PlasmaForWindows.exe` |
| `src/engine/` | `plasma-windows.exe`, the engine: sign-in shell entry, recovery guard, folder verb, command line, fallback panel. One module per job: `session`, `explorer`, `shell`, `startmenu`, `trayhost`, `environment`, `location`, `integration`, `installer`, `check`, `components` (start/restart/stop each part of the session, Windows Security allow list), `i18n` |
| `src/trayhost/` | `trayhost.exe`: Windows tray icons as StatusNotifierItems, balloons as notifications (`windowstrayhost`, `snibridge`), Explorer stand-in settings (`shellintegration`), hang watch (`hangwatch`), screenshots (`screenshot`) |
| `src/taskswitcher/` | `pw-taskswitcher.exe`: Plasma-style Alt+Tab with DWM thumbnails |
| `src/qml-compat/` | Linux-only QML modules (NetworkManager, BlueZ, PulseAudio, PowerDevil...) implemented on Windows APIs; `native/` is the C++ plugin ([README](src/qml-compat/README.md)) |
| `src/windows/` | Windows version and build detection |
| `patches/` | patches to KDE and Qt sources, per component ([patches/PATCHES.md](patches/PATCHES.md)) |
| `craft/` | Craft overlay recipes (pinned versions plus patches) and settings |
| `scripts/` | for developers: `craft-setup.ps1`, `build.ps1`, `package.ps1` |
| `docs/` | audit, build guide, test matrix, porting notes |

## License

New code and patches follow the licenses of the KDE components they belong
to (LGPL/GPL). Release packages contain binaries of Qt, KDE Frameworks,
Plasma, Dolphin and Kvantum; their sources are the upstream tarballs in
`upstream-versions.json` and the Craft recipes, plus the patches in this
repository.
