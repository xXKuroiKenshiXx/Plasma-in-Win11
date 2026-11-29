# Windows 11 port audit

Baseline: upstream fork at `7078fc7` (Qt 6.11.1, KF 6.28, Plasma 6.7.4, MSVC v143,
SDK 10.0.19041). Target: Windows 11 24H2/25H2 (build 26100/26200), x64.

Method: repository-wide search for version strings (`19041`, `LTSC`, `Win10`,
`Windows 10`), version APIs (`GetVersionEx`, `RtlGetVersion`, `VersionHelpers`),
DWM attributes, shell/appbar APIs (`SHAppBarMessage`, `SPI_SETWORKAREA`,
`RegisterShellHookWindow`) and hardcoded paths (`D:\Projects\CraftRoot`).

## Headline finding

The port is **almost entirely version-independent**. No source file or patch
branches on the Windows version, and every Win32/DWM API in use exists unchanged
on build 26100. The Windows 10 dependency is limited to:

1. The SDK pin `CMAKE_SYSTEM_VERSION 10.0.19041` in `CMakeLists.txt`.
2. `patches/qtbase/0001-modernwindows-style-sdk19041-fallback.patch`, which only
   exists because SDK 19041 lacks `DWMWA_WINDOW_CORNER_PREFERENCE`. It is guarded
   by `#if defined(...)`, so it is harmless (a no-op) under SDK 26100.
3. The VM-only guard in `tools/switch-shell.cmd` (`install` refuses to run outside
   VMware without `/force`). That is a dev-environment policy, not a port issue.

The real portability problems are **environment**, not Windows version:
hardcoded `D:\Projects\CraftRoot` / `D:\Projects\plasma-windows` in build scripts,
`src/titlebar-qml/main.cpp:113`, and the Craft-compiled install prefix
(see `tools/deploy-vm.cmd:43-52`).

Classification legend (phase 2): **A** works the same on 11 · **B** needs
adaptation · **C** needs build detection · **D** obsolete · **E** depends on
Explorer behaviour · **F** needs a modern alternative.

## Component table

| Component | Windows 10 specific | Windows 11 compatible | Requires change | Priority |
|---|---|---|---|---|
| Build: SDK pin (`CMakeLists.txt:12`) | Yes (19041) | Yes with 26100 | Bump default to 26100 (M2) | High |
| qtbase 0001 corner-preference fallback | Yes (SDK<22000 workaround) | Yes (no-op on 26100) | Keep; becomes D once SDK 26100 is mandatory | Low |
| KWindowSystem Windows backend (`patches/kwindowsystem/0001`) | No | A (EnumWindows, DWMWA_CLOAKED, DWMWA_EXTENDED_FRAME_BOUNDS all exist) | Verify UWP/WinUI cloaking on 26100 | High |
| plasma-workspace / plasmashell (0001-0007) | No | A | Runtime validation only | High |
| plasma-desktop (0001 minimal scope) | No | A | None | Medium |
| libtaskmanager / taskbar (WindowsWindowTasksModel) | No | A | Verify virtual-desktop cloaked windows | High |
| PopupPlasmaWindow / popup positioning (libplasma 0003) | No | A | Per-monitor DPI check | Medium |
| Titlebar (`src/titlebar`, `src/titlebar-qml`) | No | A; Win11 adds rounded corners/Mica it can opt into | Remove hardcoded `QT_PLUGIN_PATH` (M3) | Medium |
| trayhost / SNI bridge | No | A (Shell_NotifyIcon protocol unchanged) | 26100: Explorer-less tray overflow untested | Medium |
| DBus / kded6 / kactivitymanagerd | No | A | None (no Win32 surface) | Low |
| KIO Windows backend / Dolphin | No | A | None | Low |
| Icon loading (kiconthemes 0001, `fix-icon-redirects.py`) | No | A | Known Breeze panel-icon bug; not version related (M7) | High |
| DWM integration (blur, frame bounds, cloak) | No | A; B for optional Mica/backdrop (`DWMWA_SYSTEMBACKDROP_TYPE`, 22621+) | Gate new attributes behind `WindowsVersion::supportsFeature` | Medium |
| Work area / `SPI_SETWORKAREA` (plasma-workspace 0004/0006) | No | A, E (Explorer resets work area if alive) | Validate with Explorer OFF (M5/M6) | High |
| Window enumeration / foreground / z-order | No | A; E (foreground lock rules) | Validate Explorer-free | High |
| HWND ownership (owned/tool windows filter) | No | A | None | Medium |
| Taskbar thumbnails (libplasma 0004-0006, `DwmRegisterThumbnail`) | No | A (already native DWM, merged in PR #1) | None; M8 reduces to validation | Low |
| IME / TextInputHost (`docs/input-method.md`) | No | E: TextInputHost expects Explorer's shell; Win11 IME UI is WinUI-hosted | Investigate (M9) | High |
| Notifications (NIF_INFO capture) | No | B/F: Win11 toasts go through WNS/Action Center, not NIF_INFO | Design bridge (M10) | Medium |
| Global shortcuts (kglobalaccel) | No | F: not started; Win key reserved by Explorer/system | M11 | Medium |
| Shell switching (`switch-shell.cmd`, `shell-registry.ps1`) | No (HKCU Winlogon\Shell works on 11) | A | Add `plasma`/`explorer`/`backup` verbs, drop VM-only guard in favour of explicit confirm (M12) | High |
| Session bootstrap (`start-plasma-session.cmd`, `plasma-common.cmd`) | No | A | Remove hardcoded defaults, detect CraftRoot (M3) | High |
| Build scripts (`tools/build-*.cmd`) | No | A | Hardcoded `D:\` paths (M3) | Medium |

## API inventory (phase 2)

| API / pattern | Where | Class | Note |
|---|---|---|---|
| `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)` | kwindowsystem 0001, titlebar.c:95 | A | Vista+ |
| `DwmGetWindowAttribute(DWMWA_CLOAKED)` | kwindowsystem 0001 | A | Win8+; required on 11 to hide virtual-desktop/UWP ghost windows |
| `DWMWA_WINDOW_CORNER_PREFERENCE` | qtbase 0001 | C | 22000+; attribute silently fails on Win10 |
| `DwmRegisterThumbnail` / `DwmUpdateThumbnailProperties` | libplasma 0006 | A | Vista+ |
| `SystemParametersInfo(SPI_SETWORKAREA)` | plasma-workspace 0004/0006 | A, E | Explorer overrides it when running |
| `EnumWindows`, `GetForegroundWindow`, `SetForegroundWindow` | kwindowsystem 0001 | A, E | Foreground lock still applies; shell process gets exemption only as the real shell |
| `RegisterShellHookWindow` | kwindowsystem 0001 | A | Works without Explorer |
| Winlogon `Shell` (HKCU) | shell-registry.ps1 | A | Honoured per user on 11 |
| Version detection | none | — | Nothing in the tree detects the OS version; M1 adds `src/windows` |

## Upstream patches created by the project

All patches under `patches/` (listed in `patches/PATCHES.md`) are build fixes,
Wayland/X11 guards or Windows backends. None reference a Windows version except
qtbase 0001. They should apply unchanged; `tools/verify-patches.ps1` checks this
against the tarballs pinned in `upstream-versions.json`.

## Not finished upstream

kglobalaccel (not started), Windows-native notification bridge, IME under Plasma
as shell, Breeze panel icons, Explorer-free work-area/z-order validation.

## Environment blockers on this machine

No CraftRoot is installed here, so M2+ (anything needing Qt/KF6/Plasma binaries)
cannot be built or run yet. Windows SDK 10.0.26100.0 and Visual Studio are present,
so code that only needs Win32 (the `src/windows` layer, `src/shellswitch`,
`src/titlebar`) can be built and tested.
