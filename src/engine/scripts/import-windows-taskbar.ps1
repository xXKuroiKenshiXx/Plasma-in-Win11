# import-windows-taskbar.ps1 - copy the apps pinned to the Windows taskbar
# into the Plasma task manager, once, on request (control panel button or
# "plasma-windows.exe --import-taskbar"). Nothing is kept in sync: later
# changes to either taskbar stay independent.
#
# Pinned apps are the .lnk files in
#   %APPDATA%\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar
# Each is matched to the .desktop file the Start menu bridge
# (build-startmenu-desktops.ps1) generated for the same program; a pinned
# File Explorer becomes Dolphin. Needs a running Plasma session.

param([switch]$Quiet)

$ErrorActionPreference = "Stop"

$pinnedDir = Join-Path $env:APPDATA "Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar"
$appsDir = Join-Path $env:LOCALAPPDATA "applications"

if (-not (Test-Path $pinnedDir)) {
    Write-Host "No apps are pinned to the Windows taskbar."
    exit 0
}

# Exec line -> desktop file name, from the bridge output
$byTarget = @{}
Get-ChildItem $appsDir -Filter "windows-startmenu-*.desktop" -ErrorAction SilentlyContinue | ForEach-Object {
    $exec = (Select-String -Path $_.FullName -Pattern '^Exec=(.*)$' | Select-Object -First 1).Matches.Groups[1].Value
    if ($exec) {
        $exe = if ($exec.StartsWith('"')) { $exec.Substring(1, $exec.IndexOf('"', 1) - 1) } else { ($exec -split ' ')[0] }
        $key = $exe.ToLowerInvariant()
        if (-not $byTarget.ContainsKey($key)) { $byTarget[$key] = $_.Name }
    }
}

$shell = New-Object -ComObject WScript.Shell
$launchers = New-Object System.Collections.Generic.List[string]
foreach ($lnk in Get-ChildItem $pinnedDir -Filter "*.lnk") {
    $target = $shell.CreateShortcut($lnk.FullName).TargetPath
    if (-not $target) { continue }
    $leaf = Split-Path $target -Leaf
    if ($leaf -ieq "explorer.exe") {
        $launchers.Add("applications:org.kde.dolphin.desktop")
        continue
    }
    $desktop = $byTarget[$target.ToLowerInvariant()]
    if ($desktop) {
        $launchers.Add("applications:$desktop")
    } elseif (-not $Quiet) {
        Write-Host "skipped (not in the launcher): $($lnk.BaseName)"
    }
}

if ($launchers.Count -eq 0) {
    Write-Host "No pinned app could be matched."
    exit 0
}

$list = ($launchers | Select-Object -Unique | ForEach-Object { "'" + ($_ -replace "'", "\'") + "'" }) -join ","
$js = "panels().forEach(function(p){p.widgets('org.kde.plasma.icontasks').concat(p.widgets('org.kde.plasma.taskmanager')).forEach(function(w){w.currentConfigGroup=['General'];w.writeConfig('launchers',[$list]);w.reloadConfig();});});"

$dbusSend = (Get-Command dbus-send.exe -ErrorAction SilentlyContinue).Source
if (-not $dbusSend -and $env:CRAFT_ROOT) { $dbusSend = Join-Path $env:CRAFT_ROOT "bin\dbus-send.exe" }
if (-not $dbusSend) { throw "dbus-send.exe not found (run from the Plasma session environment)" }
if (-not $env:DBUS_SESSION_BUS_ADDRESS) { $env:DBUS_SESSION_BUS_ADDRESS = "tcp:host=127.0.0.1,port=12443" }

& $dbusSend --session --print-reply --dest=org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript "string:$js" 2>$null | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Plasma is not running" }
Write-Host ("Imported {0} pinned apps into the Plasma taskbar" -f $launchers.Count)
