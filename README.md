![Plasma for Windows](assets/banner.png)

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
   language):
   - **Start Plasma**: Plasma next to Explorer.
   - **Test without Explorer**: Explorer OFF, Plasma ON. Explorer comes back
     after the minutes you choose, or with **End test**.
   - **Use Plasma as shell**: Plasma at your next sign-in (this user only).
     **Back to Explorer** undoes it.
   - **Tools**: import your Windows taskbar pins once, check the
     installation, open the logs.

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
| Without Explorer | tray icons and balloon notifications of Windows apps in Plasma, Plasma-style `Alt+Tab`, folders open in Dolphin, minimized windows only in the task manager |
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
| `src/engine/` | `plasma-windows.exe`, the engine: sign-in shell entry, recovery guard, folder verb, command line, fallback panel. One module per job: `session`, `explorer`, `shell`, `trayhost`, `environment`, `location`, `integration`, `installer`, `check`, `i18n` |
| `src/trayhost/` | `trayhost.exe`: Windows tray icons as StatusNotifierItems, balloons as notifications (`windowstrayhost`, `snibridge`), Explorer stand-in settings (`shellintegration`) |
| `src/taskswitcher/` | `pw-taskswitcher.exe`: Plasma-style Alt+Tab with DWM thumbnails |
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
