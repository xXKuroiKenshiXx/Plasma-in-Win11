# Windows 11 test matrix

Only results that were run and observed are marked. "builds" is not "works".

Legend: **PASS** run and verified · **FAIL** run and broken · **—** not run.

| Feature | Win10 19041 | Win11 22631 | Win11 26100 | Win11 26200 |
|---|---|---|---|---|
| Build from clean Craft (KF 6.28, Plasma 6.7.4, SDK 26100) | — | — | — | PASS |
| Plasma starts (next to Explorer) | — | — | — | PASS |
| Desktop (folder containment + image wallpaper) | — | — | — | PASS |
| Panel (kickoff, pager, icontasks, systray, clock, show desktop loaded) | — | — | — | PASS (applets loaded, not visually inspected) |
| Win32 app launches with Explorer off (Notepad) | — | — | — | PASS |
| Taskbar lists Win32 windows | — | — | — | PASS (seen by user) |
| Start menu (Kickoff, Windows programs with icons, search) | — | — | — | PASS |
| Tray (Explorer off: Win32 icons as SNI) | — | — | — | PASS (QuickLook, Steam, Drive, Vesktop... registered) |
| DWM thumbnails | — | — | — | — (compiles) |
| Multi-monitor | — | — | — | — (no second monitor) |
| DPI | — | — | — | — |
| IME | — | — | — | — |
| Notifications (tray balloon -> Plasma) | — | — | — | PASS (NotifyIcon balloon became Plasma notification 2) |
| Global shortcuts (Alt+F1 Kickoff, Alt+Space KRunner) | — | — | — | PASS |
| Explorer-free test mode (start / run / stop / Explorer back) | — | — | — | PASS |
| Shell replacement | — | — | — | — |
| Recovery (switch-shell restore/explorer) | — | — | — | PASS (scratch registry key) |
| Version detection (`src/windows`) | — | — | — | PASS |

## 2026-11-27, Windows 11 Enterprise 25H2, build 26200.9974

Session services on the bus: org.kde.plasmashell, org.kde.kded6,
org.kde.ActivityManager, org.kde.StatusNotifierWatcher, org.kde.JobViewServer.
Panel and desktop confirmed through window enumeration (panel 2560x56 at the
bottom edge, desktop 2560x1440) and the plasmashell scripting console:

```
panel bottom: org.kde.plasma.kickoff, org.kde.plasma.pager, org.kde.plasma.icontasks,
  org.kde.plasma.marginsseparator, org.kde.plasma.systemtray,
  org.kde.plasma.digitalclock, org.kde.plasma.showdesktop
desktop org.kde.plasma.folder wallpaper=org.kde.image
```

### Explorer-free run (same day)

`tools\plasma-test-start.cmd /guard 5`: Explorer exited cleanly (no
Winlogon restart), plasmashell + kded6 + kactivitymanagerd ran alone with
panel and desktop windows, Notepad opened with a window, then
`tools\plasma-test-stop.cmd` stopped the session and Explorer came back.
Not checked: whether the Notepad entry appears in the Plasma taskbar
(screenshots mask plasmashell, so this needs a look by a person).
Seen: two dbus-daemon processes during the run - to investigate.

### Themes and resources (2026-11-27)

- Color schemes, icon themes and Plasma styles apply live (verified on the
  bus: ConfigChanged / iconChanged; plasmashell keeps running).
- Store downloads (KNewStuff): color schemes, Plasma themes and global
  themes install, including their dependencies.
- Resource use, idle (software rendering): session ~656 MB, plasmashell
  ~387 MB, ~0.2 s CPU per 10 s. Explorer: ~299 MB. GPU rendering used more
  memory and CPU and hung, so software stays the default.
- Session start to visible panel: ~36 s.

## 2026-11-28, v0.2.0 checks

- Explorer-free test: `trayhost` registered every running app's tray icon and
  a WinForms `NotifyIcon.ShowBalloonTip` became a Plasma notification.
- Work area with Explorer off: `SPI_GETWORKAREA` = 0,0,2560,1384 on a
  2560x1440 screen (panel 56 px reserved).
- Launcher: CLI and control panel follow the Windows UI language (es-ES checked
  through the CLI); KDE apps already use the 198 Spanish catalogs.
- Edit mode software fallback: patch applies; not yet seen on screen.
