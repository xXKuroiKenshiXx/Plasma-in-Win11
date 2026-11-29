# package.ps1 - make the two release assets from a built tree.
#
#   powershell -File scripts\package.ps1 -CraftRoot <CraftRoot>
#
#   dist\plasma-windows-runtime-x64.zip (+ .sha256)
#       KDE Plasma, the engine and the app; the installer downloads it.
#       Only runtime files (no symbols, toolchains or build-machine
#       settings) and it must pass the engine's --check-runtime.
#   dist\PlasmaForWindows.exe
#       the single file users download: setup stub + the Qt app with the Qt
#       it needs, unpacked to %LOCALAPPDATA% on first start.
#
# Run scripts\build.ps1 first.

param(
    [string]$CraftRoot = $(if ($env:CRAFT_ROOT) { $env:CRAFT_ROOT } else { throw "pass -CraftRoot or set CRAFT_ROOT" }),
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
if (-not $OutDir) { $OutDir = Join-Path $repo "dist" }
$CraftRoot = (Resolve-Path $CraftRoot).Path

# ============================== runtime zip ==============================
$name = "plasma-windows-runtime-x64"
$exe = Join-Path $repo "build\bin\plasma-windows.exe"
if (-not (Test-Path "$CraftRoot\bin\plasmashell.exe")) { throw "no plasmashell.exe under $CraftRoot\bin" }
if (-not (Test-Path $exe)) { throw "build first: scripts\build.ps1" }

New-Item -ItemType Directory -Force $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path
# a fresh folder per run: an old one may still be locked by the indexer
$stageRoot = Join-Path $OutDir ("stage-" + (Get-Date -Format "yyyyMMddHHmmss"))
$stage = Join-Path $stageRoot "PlasmaWindows"
New-Item -ItemType Directory -Force $stage | Out-Null

# debug/link artefacts and build-only tools
$excludeFiles = @("*.old", "*.pdb", "*.lib", "*.ilk", "*.exp", "*.a",
    # Cyrus SASL user-database tools (not used by Plasma; saslSASLDB needs LMDB)
    "sasldblistusers2.exe", "saslpasswd2.exe", "saslSASLDB.dll",
    # boost.python needs a Python runtime the package does not ship
    "boost_python*.dll",
    # D-Bus session configs with build paths: the launcher writes its own
    "session.conf",
    "clang*", "llvm*", "lld*", "lli*", "libclang*", "LTO.dll", "LLVM-C.dll", "Remarks.dll",
    "bugpoint.exe", "opt.exe", "llc.exe", "wasm-ld.exe", "ld.lld.exe", "ld64.lld.exe", "dsymutil.exe",
    "sancov.exe", "diagtool.exe", "c-index-test.exe", "obj2yaml.exe", "yaml2obj.exe",
    "python*.exe", "python*.dll", "qdoc.exe", "xgettext.exe", "msgmerge.exe")
# sddm: Linux login screen themes, unused on Windows
$excludeDirs = @("Lib", "DLLs", "Scripts", "include", "__pycache__", "sddm")

# etc: only the runtime configuration. The rest of a CraftRoot's etc
# (CraftSettings.ini, BlueprintSettings.ini, blueprints\, caches) is build
# machine state with local paths and must never ship.
foreach ($dir in "bin", "plugins", "qml", "etc\dbus-1", "etc\xdg", "etc\ssl") {
    if (-not (Test-Path "$CraftRoot\$dir")) { continue }
    $args = @("$CraftRoot\$dir", "$stage\$dir", "/E", "/NFL", "/NDL", "/NJH", "/NJS", "/NP", "/XF") + $excludeFiles + @("/XD") + $excludeDirs
    & robocopy @args | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed for $dir ($LASTEXITCODE)" }
}
Copy-Item $exe $stage
# Linux-only QML modules third-party widgets import (NetworkManager, BlueZ,
# PulseAudio, PowerDevil...) implemented on Windows APIs: src\qml-compat,
# built by scripts\build.ps1 into build\qml
$compat = Join-Path $repo "build\qml\org\kde\plasmawindows\native\pwnative.dll"
if (-not (Test-Path $compat)) { throw "build first: scripts\build.ps1 (qml-compat)" }
& robocopy (Join-Path $repo "build\qml") "$stage\qml" /E /XF *.old /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy failed for qml-compat ($LASTEXITCODE)" }
# the Qt control panel runs on the runtime's own Qt (bin\qt.conf)
$appExe = Join-Path $repo "build\bin\plasma-windows-app.exe"
if (-not (Test-Path $appExe)) { throw "build first: scripts\build.ps1" }
Copy-Item $appExe "$stage\bin"
# Qt is relocatable but takes the exe folder (bin) as prefix; without this
# it looks for bin\qml and bin\plugins, and plasmashell crashes once the
# original CraftRoot is gone.
Set-Content -Path "$stage\bin\qt.conf" -Value "[Paths]`r`nPrefix=.." -Encoding ascii
# Craft writes absolute paths of the build root into some .knsrc install
# commands (icons.knsrc: D:/Projects/CraftRoot/bin/plasma-changeicons); the
# session puts bin\ on PATH, so the bare program name works anywhere.
# The same holds for Exec= lines in .desktop and D-Bus .service files.
$binPrefixes = @((($CraftRoot -replace '\\', '/') + '/bin/'), ($CraftRoot + '\bin\'))
Get-ChildItem $stage -Recurse -File -Include *.knsrc, *.desktop, *.service | ForEach-Object {
    $t = [IO.File]::ReadAllText($_.FullName)
    $fixed = $t
    foreach ($p in $binPrefixes) { $fixed = $fixed.Replace($p, '') }
    if ($fixed -ne $t) { [IO.File]::WriteAllText($_.FullName, $fixed) }
}

# Fail before zipping if the package would not work from another folder
& $exe --check-runtime $stage $CraftRoot | Out-Host
if ($LASTEXITCODE -ne 0) { throw "runtime check failed - see the list above" }

$size = (Get-ChildItem $stage -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ("staged {0:N0} MB" -f ($size / 1MB))

$zip = Join-Path $OutDir "$name.zip"
if (Test-Path $zip) { Remove-Item $zip }
$sevenZip = "$CraftRoot\dev-utils\bin\7za.exe"
if (Test-Path $sevenZip) {
    & $sevenZip a -tzip -mx=5 $zip $stage | Out-Null
} else {
    Push-Location $stageRoot
    & tar.exe -a -cf $zip PlasmaWindows
    Pop-Location
}
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $zip)) { throw "zip failed" }

$zipSize = (Get-Item $zip).Length
if ($zipSize -ge 2GB) { throw ("zip is {0:N0} MB - above GitHub's 2 GB asset limit" -f ($zipSize / 1MB)) }
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
Set-Content -Path "$zip.sha256" -Value "$hash  $name.zip" -Encoding ascii -NoNewline
Write-Host ("wrote {0} ({1:N0} MB)" -f $zip, ($zipSize / 1MB))
Write-Host "sha256 $hash"
# Cleanup last and non-fatal: a file held open by the indexer or a previewer
# must not leave the zip with a stale checksum.
try { Remove-Item -Recurse -Force $stageRoot -ErrorAction Stop }
catch { Write-Warning "could not remove the staging folder: $($_.Exception.Message)" }

# ============================== PlasmaForWindows.exe ==============================
$app = Join-Path $repo "build\bin\plasma-windows-app.exe"
if (-not (Test-Path $app)) { throw "build first: scripts\build.ps1" }
$bundle = Join-Path $repo "build\bundle"
$craftBin = Join-Path $CraftRoot "bin"

# ---- 1. the app and its Qt ------------------------------------------------------------
if (Test-Path $bundle) { Remove-Item $bundle -Recurse -Force -ErrorAction SilentlyContinue }
if (Test-Path $bundle) {
    # a running test copy of the app keeps its DLLs locked: use a fresh folder
    $bundle = Join-Path ([IO.Path]::GetTempPath()) ("pw-bundle-" + [guid]::NewGuid().ToString("N"))
}
New-Item -ItemType Directory $bundle | Out-Null
Copy-Item $app $bundle
$env:PATH = "$craftBin;$env:PATH"
& (Join-Path $craftBin "windeployqt.exe") --qmldir (Join-Path $repo "src\app\qml") --no-translations --no-system-d3d-compiler `
    --no-opengl-sw --no-compiler-runtime --release (Join-Path $bundle "plasma-windows-app.exe") | Out-Null
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

# Qt Quick Controls styles, debugging and plugins the app does not use
foreach ($style in "FluentWinUI3", "Imagine", "Material", "Universal", "Fusion", "Windows") {
    Get-ChildItem $bundle -Filter "Qt6QuickControls2$style*.dll" | Remove-Item -Force
    Remove-Item (Join-Path $bundle "qml\QtQuick\Controls\$style") -Recurse -Force -ErrorAction SilentlyContinue
}
foreach ($dir in "qmltooling", "imageformats", "styles", "platformthemes", "tls", "networkinformation", "iconengines", "generic") {
    Remove-Item (Join-Path $bundle $dir) -Recurse -Force -ErrorAction SilentlyContinue
}

# ---- 2. third-party DLLs and the C++ runtime (windeployqt copies only Qt) -------------
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
public static class PeImports {
    public static List<string> Read(string path) {
        var r = new List<string>();
        byte[] b = File.ReadAllBytes(path);
        if (b.Length < 0x40 || b[0] != 'M' || b[1] != 'Z') return r;
        int pe = BitConverter.ToInt32(b, 0x3C);
        if (BitConverter.ToUInt32(b, pe) != 0x4550) return r;
        int sections = BitConverter.ToUInt16(b, pe + 6), optSize = BitConverter.ToUInt16(b, pe + 20), opt = pe + 24;
        bool plus = BitConverter.ToUInt16(b, opt) == 0x20B;
        uint rva = BitConverter.ToUInt32(b, opt + (plus ? 112 : 96) + 8);
        if (rva == 0) return r;
        int sec = opt + optSize;
        Func<uint, int> off = v => {
            for (int i = 0; i < sections; i++) {
                int s = sec + i * 40;
                uint va = BitConverter.ToUInt32(b, s + 12), size = Math.Max(BitConverter.ToUInt32(b, s + 8), BitConverter.ToUInt32(b, s + 16)), raw = BitConverter.ToUInt32(b, s + 20);
                if (v >= va && v < va + size) return (int)(v - va + raw);
            }
            return -1;
        };
        for (int d = off(rva); d > 0 && d + 20 <= b.Length; d += 20) {
            uint name = BitConverter.ToUInt32(b, d + 12);
            if (name == 0) break;
            int n = off(name), e = n;
            while (e < b.Length && b[e] != 0) e++;
            r.Add(Encoding.ASCII.GetString(b, n, e - n));
        }
        return r;
    }
}
'@
$system = Join-Path $env:WINDIR "System32"
for ($round = 0; $round -lt 8; $round++) {
    $added = 0
    foreach ($file in Get-ChildItem $bundle -Recurse -File -Include *.exe, *.dll) {
        foreach ($dll in [PeImports]::Read($file.FullName)) {
            if ($dll -like "api-ms-win-*" -or $dll -like "ext-ms-*") { continue }
            if ((Test-Path (Join-Path $bundle $dll)) -or (Test-Path (Join-Path $file.DirectoryName $dll)) -or (Test-Path (Join-Path $system $dll))) { continue }
            $src = Join-Path $craftBin $dll
            if (-not (Test-Path $src)) { throw "$($file.Name) needs $dll, which is not in $craftBin" }
            Copy-Item $src $bundle
            $added++
        }
    }
    if (-not $added) { break }
}
# the C++ runtime is not guaranteed on a clean Windows
foreach ($crt in "vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "concrt140.dll") {
    if (Test-Path (Join-Path $craftBin $crt)) { Copy-Item (Join-Path $craftBin $crt) $bundle -Force }
}

# ---- 3. zip, stub, trailer ---------------------------------------------------------------
$zip = Join-Path $repo "build\bundle.zip"
if (Test-Path $zip) { Remove-Item $zip }
& (Join-Path $CraftRoot "dev-utils\bin\7za.exe") a -tzip -mx=9 $zip "$bundle\*" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "7za failed" }

$stub = Join-Path $repo "build\bin\setup-stub.exe"
if (-not (Test-Path $stub)) { throw "build first: scripts\build.ps1" }

New-Item -ItemType Directory -Force $OutDir | Out-Null
$out = Join-Path $OutDir "PlasmaForWindows.exe"
$zipBytes = [IO.File]::ReadAllBytes($zip)
$id = (Get-Date -Format "yyyyMMddHHmmss") + "-" + (Get-FileHash $zip -Algorithm SHA256).Hash.Substring(0, 12).ToLower()
$idBytes = New-Object byte[] 32
[Text.Encoding]::ASCII.GetBytes($id).CopyTo($idBytes, 0)
$fs = [IO.File]::Create($out)
try {
    $stubBytes = [IO.File]::ReadAllBytes($stub)
    $fs.Write($stubBytes, 0, $stubBytes.Length)
    $fs.Write($zipBytes, 0, $zipBytes.Length)
    $fs.Write($idBytes, 0, 32)
    $fs.Write([BitConverter]::GetBytes([UInt64]$zipBytes.Length), 0, 8)
    $fs.Write([Text.Encoding]::ASCII.GetBytes("PWAPPZIP"), 0, 8)
} finally { $fs.Close() }
Write-Host ("wrote {0} ({1:N0} MB, id {2})" -f $out, ((Get-Item $out).Length / 1MB), $id)
