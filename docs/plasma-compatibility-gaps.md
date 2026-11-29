# Plasma compatibility gaps

What a Linux Plasma 6.7 desktop has that this port does not, grouped by
what it takes to close each gap. State as of 2026-11-27.

## Built, needs validation on screen

| Item | Notes |
|---|---|
| Kickoff search | runners enabled (plasma-workspace 0011): apps, places, locations, recent documents, shell, web shortcuts |
| KRunner window | works: Alt+Space (milou result list) |
| System Settings | systemsettings 6.7.4 + personalization KCMs (0013): wallpaper, colors, icons, Plasma style, global theme, application style. Opens and is used; light/dark palette mix fixed with darkmode=0 |

## Bugs seen

| Item | Notes |
|---|---|
| Some config dialogs keep light areas in dark schemes | e.g. the desktop settings sidebar; needs inspection on screen |
| Edit mode draws the zoomed desktop white | the scaled desktop uses shader effects, which the software renderer cannot run; GPU rendering fixes the effect but hung after ~90 s here (opt in with PLASMA_WINDOWS_GPU_RENDER=1) |

## Missing components that make sense on Windows

| Component | What it gives | Work |
|---|---|---|
| File search index | Kickoff/KRunner finding files by content | Baloo is Linux-only (inotify, xattr). The Windows way is a KRunner plugin over the Windows Search index (`SystemIndex` via OLE DB / `ISearchQueryHelper`). New runner, small |
| Meta key alone for Kickoff | Windows owns the Win key; Alt+F1 works | would need a low-level keyboard hook, deliberately not used |
| Breeze application style | Qt apps look like Plasma | done: breeze 6.7.4 (style + BreezeLight/Dark schemes) |
| Notifications KCM | notification settings page | needs libcanberra for the sound preview, or guard that part |
| Windows notifications bridge | toasts from Windows apps in Plasma | design in CLAUDE.md phase 14 |
| IME candidate window | CJK input under Plasma as shell | CLAUDE.md phase 13 |
| Get New Widgets / themes | KNewStuff downloads from store.kde.org | fixed: knsrcfiles are mirrored so knshandler resolves dependencies (verified with a color scheme) |
| plasma-workspace-wallpapers, more global themes | extra content | data-only packages, easy |
| KDE Connect, Dolphin, Konsole, Kate | apps | Craft has Windows recipes for most of them |

## Deliberately out of scope (Windows owns these)

KWin (DWM is the compositor), SDDM/lock screen, PolicyKit, NetworkManager
(plasma-nm), PulseAudio/PipeWire (plasma-pa), PowerDevil, Bluedevil,
KScreen, user accounts, fonts via fontconfig, cursor themes via Xcursor.
Their settings stay in Windows Settings; Plasma widgets for them would
need Windows backends (e.g. a volume applet over WASAPI) and are future
work.

## Upstream

`ChPu437/plasma-windows` has no commits after this fork's base (7078fc7),
so there is nothing to merge back in.

## Third-party dotfiles (e.g. Celestial Shell)

KDE "dots" usually combine a global theme, Plasma style, Kvantum or
Aurorae themes, icon packs, widgets and KWin scripts/effects. Themes,
icons, color schemes and plain QML widgets can work here; KWin scripts,
KWin effects (blur, rounded corners) and Aurorae decorations need KWin,
which Windows does not have (DWM is the compositor). Kvantum would need
its own Windows build.
