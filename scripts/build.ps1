# build.ps1 - compile every Plasma for Windows component into build\bin.
#
#   powershell -File scripts\build.ps1 -CraftRoot <CraftRoot>
#
#   plasma-windows.exe       engine: sign-in shell entry, recovery, folder verb,
#                            command line (Win32 only, static runtime)
#   plasma-windows-app.exe   the Qt Quick app: intro, installer, control panel
#   trayhost.exe             Windows tray icons and balloons for Plasma
#   pw-taskswitcher.exe      Plasma-style Alt+Tab
#   setup-stub.exe           self-extracting stub of PlasmaForWindows.exe
#
# trayhost and pw-taskswitcher are also copied into <CraftRoot>\bin, the
# runtime the package is made from. Needs Visual Studio 2022 (C++ workload)
# and a Craft root with Qt 6, KDE Frameworks and Plasma (see docs).

param(
    [string]$CraftRoot = $(if ($env:CRAFT_ROOT) { $env:CRAFT_ROOT } else { throw "pass -CraftRoot or set CRAFT_ROOT" })
)

$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
$src = Join-Path $repo "src"
$out = Join-Path $repo "build\bin"
$obj = Join-Path $repo "build\obj"
$craft = (Resolve-Path $CraftRoot).Path

# ---- MSVC environment (vcvars64 of the newest Visual Studio) ------------------------
function Import-Msvc {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }
    $vcvars = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $vcvars) { throw "MSVC not found: install Visual Studio Build Tools with the C++ workload" }
    cmd /c "`"$($vcvars.FullName)`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($Matches[1])" $Matches[2] }
    }
}

function Invoke-Tool([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$(Split-Path $exe -Leaf) failed ($LASTEXITCODE)" }
}

# A running exe cannot be overwritten but can be renamed out of the way.
function Clear-Target([string]$path) {
    $old = "$path.old"
    Remove-Item $old -Force -ErrorAction SilentlyContinue
    if (Test-Path $path) { Move-Item $path $old -Force -ErrorAction SilentlyContinue }
}

function Get-QtFlags([string[]]$modules) {
    $inc = @("-I$craft\include", "-I$craft\mkspecs\win32-msvc") + ($modules | ForEach-Object { "-I$craft\include\Qt$_" })
    $defs = @("-DUNICODE", "-D_UNICODE", "-DNOMINMAX", "-DQT_NO_DEBUG") + ($modules | ForEach-Object { "-DQT_$($_.ToUpper())_LIB" })
    $libs = $modules | ForEach-Object { "Qt6$_.lib" }
    return @{ Inc = $inc; Defs = $defs; Libs = $libs }
}

Import-Msvc
New-Item -ItemType Directory -Force $out, $obj | Out-Null
$common = @("/nologo", "/utf-8", "/std:c++17", "/permissive-", "/Zc:__cplusplus", "/EHsc", "/O2")
$winLibs = @("user32.lib", "gdi32.lib", "shell32.lib", "ole32.lib", "advapi32.lib")

# ---- engine ------------------------------------------------------------------------------
Write-Host "== engine"
$o = Join-Path $obj "engine"; New-Item -ItemType Directory -Force $o | Out-Null
Invoke-Tool rc.exe @("/nologo", "/fo", "$o\engine.res", "$src\engine\engine.rc")
Clear-Target "$out\plasma-windows.exe"
Invoke-Tool cl.exe ($common + @("/W4", "/MT", "/DUNICODE", "/D_UNICODE") + (Get-ChildItem "$src\engine\*.cpp").FullName +
    @("$src\windows\WindowsVersion.cpp", "$o\engine.res", "/Fo$o/", "/Fe$out\plasma-windows.exe", "/link", "/SUBSYSTEM:WINDOWS") +
    $winLibs + @("comctl32.lib", "ws2_32.lib", "winhttp.lib", "bcrypt.lib", "comdlg32.lib"))

# ---- Qt app ---------------------------------------------------------------------------------
Write-Host "== app"
$o = Join-Path $obj "app"; New-Item -ItemType Directory -Force $o | Out-Null
$qt = Get-QtFlags @("Core", "Gui", "Qml", "Quick")
Invoke-Tool "$craft\bin\moc.exe" ($qt.Inc + @("$src\app\controller.h", "-o", "$o\moc_controller.cpp"))
Invoke-Tool "$craft\bin\rcc.exe" @("--name", "app", "$src\app\app.qrc", "-o", "$o\qrc_app.cpp")
$engineSources = (Get-ChildItem "$src\engine\*.cpp" | Where-Object Name -ne "main.cpp").FullName
Clear-Target "$out\plasma-windows-app.exe"
Invoke-Tool cl.exe ($common + @("/MD") + $qt.Defs + $qt.Inc + @("$src\app\main.cpp", "$src\app\controller.cpp", "$o\moc_controller.cpp", "$o\qrc_app.cpp") +
    $engineSources + @("$src\windows\WindowsVersion.cpp", "/Fo$o/", "/Fe$out\plasma-windows-app.exe", "/link", "/SUBSYSTEM:WINDOWS", "/LIBPATH:$craft\lib") +
    $qt.Libs + @("Qt6EntryPoint.lib") + $winLibs + @("comctl32.lib", "ws2_32.lib", "winhttp.lib", "bcrypt.lib", "comdlg32.lib", "dwmapi.lib", "winmm.lib"))

# ---- tray host -------------------------------------------------------------------------------
Write-Host "== trayhost"
$o = Join-Path $obj "trayhost"; New-Item -ItemType Directory -Force $o | Out-Null
$qt = Get-QtFlags @("Core", "DBus", "Gui")
foreach ($h in "windowstrayhost", "snibridge", "hangwatch", "mprisbridge") {
    Invoke-Tool "$craft\bin\moc.exe" ($qt.Inc + @("$src\trayhost\$h.h", "-o", "$o\moc_$h.cpp"))
}
Clear-Target "$out\trayhost.exe"
Invoke-Tool cl.exe ($common + @("/MD", "-I$src\trayhost") + $qt.Defs + $qt.Inc + (Get-ChildItem "$src\trayhost\*.cpp").FullName +
    @("$o\moc_windowstrayhost.cpp", "$o\moc_snibridge.cpp", "$o\moc_hangwatch.cpp", "$o\moc_mprisbridge.cpp", "/Fo$o/", "/Fe$out\trayhost.exe", "/link", "/SUBSYSTEM:WINDOWS", "/ENTRY:mainCRTStartup", "/LIBPATH:$craft\lib") +
    $qt.Libs + $winLibs + @("dwmapi.lib", "msimg32.lib", "windowsapp.lib"))

# ---- Alt+Tab switcher --------------------------------------------------------------------------
Write-Host "== taskswitcher"
$o = Join-Path $obj "taskswitcher"; New-Item -ItemType Directory -Force $o | Out-Null
$qt = Get-QtFlags @("Core", "Gui", "Qml", "Quick")
Invoke-Tool "$craft\bin\moc.exe" ($qt.Inc + @("$src\taskswitcher\switcher.h", "-o", "$o\moc_switcher.cpp"))
Invoke-Tool "$craft\bin\rcc.exe" @("--name", "switcher", "$src\taskswitcher\switcher.qrc", "-o", "$o\qrc_switcher.cpp")
Clear-Target "$out\pw-taskswitcher.exe"
Invoke-Tool cl.exe ($common + @("/MD", "-I$src\taskswitcher") + $qt.Defs + $qt.Inc + @("$src\taskswitcher\main.cpp", "$src\taskswitcher\switcher.cpp", "$o\moc_switcher.cpp", "$o\qrc_switcher.cpp") +
    @("/Fo$o/", "/Fe$out\pw-taskswitcher.exe", "/link", "/SUBSYSTEM:WINDOWS", "/ENTRY:mainCRTStartup", "/LIBPATH:$craft\lib") + $qt.Libs + @("user32.lib", "dwmapi.lib", "advapi32.lib"))

# ---- Windows backends of Linux-only QML modules (src\qml-compat) -----------------------------
# org.kde.plasmawindows.native: WLAN, radios, Bluetooth, Core Audio, brightness, power.
# The stand-in modules (org.kde.bluezqt, org.kde.plasma.networkmanagement, ...) are QML on top.
Write-Host "== qml-compat"
$o = Join-Path $obj "native"; New-Item -ItemType Directory -Force $o | Out-Null
$qt = Get-QtFlags @("Core", "Gui", "Qml")
$nat = "$src\qml-compat\native"
foreach ($h in "backend", "listmodel", "objects", "sensors") {
    Invoke-Tool "$craft\bin\moc.exe" ($qt.Inc + @("$nat\$h.h", "-o", "$o\moc_$h.cpp"))
}
Invoke-Tool "$craft\bin\moc.exe" ($qt.Inc + @("$nat\plugin.cpp", "-o", "$o\plugin.moc"))
$plasmaVersion = (Get-Content (Join-Path $repo "upstream-versions.json") -Raw | ConvertFrom-Json).components.'plasma-desktop'.version
if (-not $plasmaVersion) { $plasmaVersion = "6" }
$qmlOut = Join-Path $repo "build\qml"
$natOut = Join-Path $qmlOut "org\kde\plasmawindows\native"
New-Item -ItemType Directory -Force $natOut | Out-Null
Clear-Target "$natOut\pwnative.dll"
Invoke-Tool cl.exe ($common + @("/MD", "/DQT_PLUGIN", "/DPW_PLASMA_VERSION=$plasmaVersion", "-I$nat", "-I$o") + $qt.Defs + $qt.Inc +
    (Get-ChildItem "$nat\*.cpp").FullName + @("$o\moc_backend.cpp", "$o\moc_listmodel.cpp", "$o\moc_objects.cpp", "$o\moc_sensors.cpp", "/Fo$o/", "/LD", "/Fe$natOut\pwnative.dll",
    "/link", "/LIBPATH:$craft\lib") + $qt.Libs + $winLibs + @("wlanapi.lib", "iphlpapi.lib", "windowsapp.lib", "dxva2.lib", "wbemuuid.lib", "oleaut32.lib", "powrprof.lib", "propsys.lib", "ntdll.lib"))
Remove-Item "$natOut\pwnative.lib", "$natOut\pwnative.exp" -ErrorAction SilentlyContinue
Set-Content "$natOut\qmldir" "module org.kde.plasmawindows.native`nplugin pwnative`n" -Encoding ascii
# the stand-ins next to it, and both into the dev runtime
& robocopy "$src\qml-compat" $qmlOut /E /XD native /XF README.md /R:0 /W:0 /NFL /NDL /NJH /NJS /NP | Out-Null
& robocopy $qmlOut "$craft\qml" /E /R:0 /W:0 /NFL /NDL /NJH /NJS /NP /XF *.old | Out-Null
if ($LASTEXITCODE -ge 8) { throw "copying qml-compat failed ($LASTEXITCODE)" }
$global:LASTEXITCODE = 0

# the session starts these from the runtime's bin
foreach ($exe in "trayhost.exe", "pw-taskswitcher.exe") {
    $dst = Join-Path $craft "bin\$exe"
    Clear-Target $dst
    Copy-Item "$out\$exe" $dst -Force
}

# ---- setup stub -------------------------------------------------------------------------------
Write-Host "== setup stub"
$o = Join-Path $obj "setup"; New-Item -ItemType Directory -Force $o | Out-Null
Invoke-Tool rc.exe @("/nologo", "/fo", "$o\stub.res", "$src\engine\engine.rc")
Invoke-Tool cl.exe ($common + @("/W4", "/MT", "/DUNICODE", "/D_UNICODE", "$src\setup\stub.cpp", "$o\stub.res", "/Fo$o/", "/Fe$out\setup-stub.exe", "/link", "/SUBSYSTEM:WINDOWS") + $winLibs)

Get-ChildItem "$out\*.old" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
Write-Host "built into $out"
