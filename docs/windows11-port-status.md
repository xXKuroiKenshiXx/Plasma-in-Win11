# Windows 11 port status

Status of the plan's phases and milestones (2026-11-27). "Done" means it
was run and checked; "built" means it compiles but was not validated.

## Milestones

| | Milestone | State |
|---|---|---|
| M1 | Windows version/build detection | done: `src/windows/WindowsVersion`, test passes on 26200 |
| M2 | Clean build against SDK 26100 | done: whole stack builds from a clean Craft with the repo overlay |
| M3 | Session bootstrap without hardcoded paths | done: `plasma-windows.exe` and `plasma-common.cmd` resolve the root; runtime is relocatable (`bin\qt.conf`) |
| M4 | KWindowSystem / window management on 11 | partly: task manager lists Win32 windows; no systematic check of UWP, modal, fullscreen, multi-monitor, DPI |
| M5 | Explorer-free test mode | done: start/stop with recovery and guard timer |
| M6 | Taskbar / work area / z-order | done for one monitor: with Explorer off the work area is 2560x1384 (the 56 px panel is reserved); multi-monitor not testable here |
| M7 | Icon loading | done: Breeze on disk, KDE platform theme applies icon themes, Windows programs get real icons (302/302) |
| M8 | DWM thumbnails | built (header fix 0007), not checked on screen |
| M9 | IME | not started |
| M10 | Notifications bridge | done: `trayhost` (Explorer off) turns tray icons into StatusNotifierItems and balloons (NIF_INFO) into Plasma notifications; click/dismiss go back as NIN_BALLOONUSERCLICK/NIN_BALLOONTIMEOUT. WinRT toast notifications stay with Windows |
| M11 | Global shortcuts (kglobalacceld) | done: Windows backend (RegisterHotKey); Alt+F1 Kickoff and Alt+Space KRunner verified; Win+key combos stay Windows' |
| M12 | Safe shell switching | done: HKCU only, backup, confirmation, `--session` falls back to Explorer |
| M13 | Full Windows 11 shell test (sign-in as shell) | not run |
| M14 | Polish and documentation | in progress: README, logo, build guide, gaps, test matrix |

## Phases (CLAUDE.md)

| Phase | State |
|---|---|
| 1-2 Audit, Windows 10 dependencies | done: docs/windows11-port-audit.md |
| 3 Compatibility layer | started: version detection; DWM/shell/taskbar wrappers not written |
| 4 SDK 26100 | done |
| 5 DWM and window management audit | partly (see M4) |
| 6 Explorer OFF test mode | done |
| 7 Safe shell switching | done |
| 8 Recovery without snapshots | done: `--session` watchdog, guard timer, Ctrl+Shift+Esc path; not exercised at a real sign-in |
| 9 Plasma session bootstrap | done |
| 10 Windows 11 shell integration (power menu, lock, UAC, Settings, Search) | partly: shut down, restart, sign out, sleep and lock map to Win32 (libkworkspace patch); not exercised at a real sign-in |
| 11 Icons | done |
| 12 Taskbar thumbnails | built |
| 13 IME | not started |
| 14 Notifications | done (balloon bridge, see M10) |
| 15 Global shortcuts | done (policy: Windows-reserved keys are never taken) |
| 16 Windows 11 specifics | partly (dark mode palette, SDK, version detection) |
| 17 Application compatibility matrix | not run |
| 18 Keep the original project buildable | kept: original patches and scripts remain; Windows 10 not re-tested |
| 19 Reproducible build | done: docs/build-windows11.md |
| 20 Test matrix | started: docs/windows11-test-matrix.md |

## Added beyond the plan

KDE platform theme ported to Windows (color schemes, icon themes, fonts
and menus for Qt apps), Breeze style and color schemes, theme downloads
including global-theme dependencies, Windows programs with icons in
Kickoff/KRunner.


Guided installer and control panel (`plasma-windows.exe`), relocatable
release zip, search runners and KRunner, System Settings with
personalization modules, KNewStuff downloads (themes, icons, colors).
