# Building on Windows 11

Clean-machine instructions for the pinned stack (Qt from the Craft cache,
KF 6.28.0, Plasma 6.7.4). Tested on Windows 11 25H2 (build 26200) x64.

## 1. Toolchain

| Tool | Version | Notes |
|---|---|---|
| Visual Studio 2022 Build Tools | MSVC v143 | workload "Desktop development with C++" |
| Windows SDK | 10.0.26100 | installed with the workload; 19041 is no longer required |
| Git for Windows | any recent | |
| Python | 3.9+ | used by Craft and the repo tools |

CMake, Ninja and patch are provided by Craft (`dev-utils`).

## 2. Install KDE Craft

Run from **PowerShell**, not Git Bash: Craft locates `patch.exe` next to the
`git.exe` it finds on PATH, and Git Bash puts `mingw64\bin\git.exe` first,
where no `patch.exe` exists.

```powershell
mkdir D:\Projects
curl.exe -LO https://raw.githubusercontent.com/KDE/craft/master/setup/CraftBootstrap.py
python CraftBootstrap.py --prefix D:\Projects\CraftRoot --use-defaults
```

Any prefix works; set `CRAFT_ROOT` to it for the repo scripts.
`D:\Projects\CraftRoot` matches the original project's layout.

## 3. Point Craft at this repo

```powershell
powershell -File scripts\craft-setup.ps1 -CraftRoot $env:CRAFT_ROOT
```

* Generates `craft/blueprints/` (`craft/gen-overlay.py`): an overlay of stock
  recipes, pinned to the versions in `upstream-versions.json` with every
  patch in `patches/<component>/` (`pathOverride` + `forceOverride` replace
  the stock recipe without editing it). Hand-written recipes cover what
  Craft never shipped (`plasma-desktop`, `kdeplasma-addons`, `plasma-sdk`,
  Kvantum, ...).
* Merges `craft/BlueprintSettings.ini` into the Craft root: frameworks
  pinned to 6.28.0, Wayland/X11/KWin ignored, boost built as C++17.

## 4. Build

```powershell
. $env:CRAFT_ROOT\craft\craftenv.ps1
craft kde/plasma/plasma-desktop kde/plasma/systemsettings
powershell -File scriptsuild.ps1 -CraftRoot $env:CRAFT_ROOT
```

`craft` builds Qt's KDE stack, Plasma, Dolphin, the extra widgets, plasma-sdk
and Kvantum (several hours the first time). `build.ps1` compiles this
project's own programs into `buildin`: the engine, the Qt app, the tray
host, the Alt+Tab switcher and the setup stub.

## 5. Package

```powershell
powershell -File scripts\package.ps1 -CraftRoot $env:CRAFT_ROOT
```

Writes `dist\plasma-windows-runtime-x64.zip` (+ `.sha256`), which fails if
the engine's runtime check finds a missing DLL or a build path, and
`dist\PlasmaForWindows.exe`, the file users download.

## 6. Run from the build

`buildin\plasma-windows-app.exe` opens the control panel (start Plasma,
test without Explorer, sign-in shell). With `CRAFT_ROOT` set it uses that
Craft root as the Plasma install. `buildin\plasma-windows.exe --help`
lists the command line (`--start`, `--test`, `--shell`, `--check-system`, ...).

## Maintaining patches

`craft/regen-patches.sh` rebuilds every patch against the pinned tarballs and
checks that GNU patch (what Craft runs) applies them in order:

```powershell
$env:PATCH_BIN = "$env:CRAFT_ROOT\dev-utilsin\patch.exe"
bash craft/regen-patches.sh            # rewrite
bash craft/regen-patches.sh --check    # verify only
```
