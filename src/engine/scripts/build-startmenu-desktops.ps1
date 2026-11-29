# Build .desktop bridge files for the Windows Start Menu so KDE's
# launcher (kickoff) lists native Windows applications and UWP (Store)
# applications.
#
# Sources:
#   - .lnk shortcuts under the per-user and per-machine Start Menu
#     "Programs" folders (resolved with WScript.Shell)
#   - UWP apps enumerated with Get-StartApps (AppUserModelIDs)
#
# Custom categories: %LOCALAPPDATA%\plasma\startmenu-categories.json
# overrides the built-in folder->category mapping, e.g.
#   {
#     "folders": { "Games": "Game", "\u6e38\u620f": "Game" },
#     "apps":    { "Visual Studio 2022": "Development" }
#   }
# Matching order: exact app name -> parent folder name -> built-in map
# -> "Utility".
#
# Afterwards ksycoca must be rebuilt (kbuildsycoca6) for KService to see
# them - this script does that too when -RebuildSycoca is given.

param(
    [switch]$RebuildSycoca,
    [switch]$Quiet
)

$ErrorActionPreference = "Stop"

$outDir = Join-Path $env:LOCALAPPDATA "applications"
New-Item -ItemType Directory -Path $outDir -Force | Out-Null

# ---------------------------------------------------------------------------
# custom category overrides
# ---------------------------------------------------------------------------
$customFolders = @{}
$customApps = @{}
$catFile = Join-Path $env:LOCALAPPDATA "plasma\startmenu-categories.json"
if (Test-Path $catFile) {
    try {
        $cat = Get-Content $catFile -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($cat.folders) {
            $cat.folders.PSObject.Properties | ForEach-Object { $customFolders[$_.Name] = $_.Value }
        }
        if ($cat.apps) {
            $cat.apps.PSObject.Properties | ForEach-Object { $customApps[$_.Name] = $_.Value }
        }
        if (-not $Quiet) {
            Write-Host "custom categories: $($customFolders.Count) folders, $($customApps.Count) apps"
        }
    } catch {
        Write-Warning "ignoring invalid $catFile : $($_.Exception.Message)"
    }
}

$builtinMap = @{
    "game"        = "Game"
    "games"       = "Game"
    "\u5de5\u5177"        = "Utility"
    "\u9644\u4ef6"        = "Utility"
    "accessories" = "Utility"
    "utilities"   = "Utility"
    "utility"     = "Utility"
    "office"      = "Office"
    "\u529e\u516c"        = "Office"
    "\u6548\u7387"        = "Office"
    "development" = "Development"
    "developer"   = "Development"
    "\u5f00\u53d1"        = "Development"
    "internet"    = "Network"
    "network"     = "Network"
    "\u6d4f\u89c8\u5668"      = "Network"
    "browser"     = "Network"
    "media"       = "AudioVideo"
    "audio"       = "AudioVideo"
    "video"       = "AudioVideo"
    "music"       = "AudioVideo"
    "\u64ad\u653e"        = "AudioVideo"
    "\u7cfb\u7edf"        = "System"
    "system"      = "System"
    "\u7ba1\u7406"        = "System"
    "administrative" = "System"
    "graphics"    = "Graphics"
    "image"       = "Graphics"
    "photo"       = "Graphics"
    "\u7ed8\u56fe"        = "Graphics"
    "education"   = "Education"
}

function Get-Category([string]$appName, [string]$parentDir) {
    if ($customApps.ContainsKey($appName)) {
        return $customApps[$appName]
    }
    if ($customFolders.ContainsKey($parentDir)) {
        return $customFolders[$parentDir]
    }
    foreach ($key in $builtinMap.Keys) {
        if ($parentDir -match $key -or $appName -match $key) {
            return $builtinMap[$key]
        }
    }
    return "Utility"
}

function Write-DesktopFile([string]$name, [string]$exec, [string]$path, [string]$icon, [string]$category, [string]$stamp) {
    $safeName = ($name -replace '[^\w\-\. ]', "_").Trim()
    $hash = [System.BitConverter]::ToString([System.Security.Cryptography.MD5]::Create().ComputeHash(
        [System.Text.Encoding]::UTF8.GetBytes($stamp))).Replace("-", "").Substring(0, 8).ToLower()
    $desktopFile = Join-Path $outDir ("windows-startmenu-{0}-{1}.desktop" -f $safeName, $hash)
    $content = @"
[Desktop Entry]
Type=Application
Name=$name
Name[$([System.Globalization.CultureInfo]::CurrentCulture.Name)]=$name
Comment=Windows application
Exec=$exec
Path=$path
Icon=$icon
Terminal=false
StartupNotify=false
Categories=$category;
"@
    [System.IO.File]::WriteAllText($desktopFile, $content, [System.Text.UTF8Encoding]::new($false))
    if (-not $Quiet) {
        Write-Host "desktop: $name [$category]"
    }
}

# ---------------------------------------------------------------------------
# Icons: KDE cannot read icons embedded in .exe files and UWP apps have no
# executable, so export the exe icon as PNG (cached per app) and point UWP
# entries at the logo PNG inside their package.
# ---------------------------------------------------------------------------
$iconDir = Join-Path $env:LOCALAPPDATA "plasma-windows\app-icons"
New-Item -ItemType Directory -Path $iconDir -Force | Out-Null
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class PwShellIcon {
    [ComImport, Guid("bcc18b79-ba16-442f-80c4-8a59c30c463b"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    public interface IShellItemImageFactory { [PreserveSig] int GetImage(SIZE size, int flags, out IntPtr phbm); }
    [StructLayout(LayoutKind.Sequential)] public struct SIZE { public int cx, cy; }
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    public static extern int SHCreateItemFromParsingName(string path, IntPtr pbc, ref Guid riid, out IntPtr ppv);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr h);
    [StructLayout(LayoutKind.Sequential)] struct BITMAP { public int bmType, bmWidth, bmHeight, bmWidthBytes; public short bmPlanes, bmBitsPixel; public IntPtr bmBits; }
    [DllImport("gdi32.dll")] static extern int GetObject(IntPtr h, int size, ref BITMAP bm);
    [DllImport("gdi32.dll")] static extern int GetBitmapBits(IntPtr h, int cb, byte[] bits);
    public static string Save(string p, string png, int size) {
        Guid g = typeof(IShellItemImageFactory).GUID;
        IntPtr unk;
        int hr = SHCreateItemFromParsingName(p, IntPtr.Zero, ref g, out unk);
        if (hr != 0) return "create " + hr.ToString("X");
        var f = (IShellItemImageFactory)Marshal.GetObjectForIUnknown(unk);
        IntPtr hbm;
        hr = f.GetImage(new SIZE { cx = size, cy = size }, 0x5, out hbm);
        if (hr != 0) return "image " + hr.ToString("X");
        try {
            BITMAP bm = new BITMAP();
            GetObject(hbm, Marshal.SizeOf(typeof(BITMAP)), ref bm);
            int bytes = bm.bmWidthBytes * bm.bmHeight;
            byte[] buf = new byte[bytes];
            GetBitmapBits(hbm, bytes, buf);
            using (var dst = new Bitmap(bm.bmWidth, bm.bmHeight, PixelFormat.Format32bppArgb)) {
                var d = dst.LockBits(new Rectangle(0, 0, bm.bmWidth, bm.bmHeight), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
                Marshal.Copy(buf, 0, d.Scan0, Math.Min(bytes, Math.Abs(d.Stride) * bm.bmHeight));
                dst.UnlockBits(d);
                dst.Save(png, ImageFormat.Png);
            }
            return "ok " + bm.bmWidth + "x" + bm.bmHeight + " bpp=" + bm.bmBitsPixel;
        } finally { DeleteObject(hbm); }
    }
}
"@

# Primary source: the Windows shell image for any app (exe, UWP, Steam
# game, Office...), 128 px with alpha - what Explorer's Start menu shows.
function Get-AppIcon([string]$parsingName, [string]$key) {
    $png = Join-Path $iconDir ((Get-IconId $key) + ".png")
    if (Test-Path $png) { return $png }
    try {
        if ([PwShellIcon]::Save($parsingName, $png, 128).StartsWith("ok")) { return $png }
    } catch {}
    return $null
}

function Get-IconId([string]$key) {
    $md5 = [System.Security.Cryptography.MD5]::Create()
    return [System.BitConverter]::ToString($md5.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($key))).Replace("-", "").ToLower()
}

# Classic programs: the icon embedded in the executable.
function Get-ExeIcon([string]$exe, [string]$key) {
    $png = Join-Path $iconDir ((Get-IconId $key) + ".png")
    if (Test-Path $png) { return $png }
    try {
        $ico = [System.Drawing.Icon]::ExtractAssociatedIcon($exe)
        $bmp = $ico.ToBitmap()
        $bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose(); $ico.Dispose()
        return $png
    } catch {
        return "application-x-executable"
    }
}

# UWP apps: the PNG logo declared in the package manifest (largest variant).
$packages = @{}
try { Get-AppxPackage -ErrorAction Stop | ForEach-Object { $packages[$_.PackageFamilyName] = $_ } } catch {}
$knownFolders = @{
    "{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}" = [Environment]::GetFolderPath("System")
    "{D65231B0-B2F1-4857-A4CE-A8E7C6EA7D27}" = [Environment]::GetFolderPath("SystemX86")
    "{F38BF404-1D43-42F2-9305-67DE0B28FC23}" = [Environment]::GetFolderPath("Windows")
    "{6D809377-6AF0-444B-8957-A3773F02200E}" = $env:ProgramW6432
    "{905E63B6-C1BF-494E-B29C-65B732D3D21A}" = $env:ProgramW6432
    "{7C5A40EF-A0FB-4BFC-874A-C0F2E0B9FA8E}" = ${env:ProgramFiles(x86)}
    "{6365D5A7-0F0D-45E5-87F6-0DA56B6A4F7D}" = [Environment]::GetFolderPath("CommonProgramFiles")
}

function Get-UwpIcon([string]$aumid) {
    # Start-app IDs of the form {KnownFolderGUID}\relative\file (MMC consoles,
    # documentation links): use the file's associated icon
    if ($aumid -match '^(\{[0-9A-Fa-f-]+\})\\(.+)$' -and $knownFolders[$Matches[1].ToUpper()]) {
        $file = Join-Path $knownFolders[$Matches[1].ToUpper()] $Matches[2]
        if (Test-Path $file) { return Get-ExeIcon $file $aumid }
    }
    $family, $appId = $aumid.Split("!", 2)
    $pkg = $packages[$family]
    if (-not $pkg -or -not $pkg.InstallLocation) { return "application-x-executable" }
    try {
        [xml]$manifest = Get-Content (Join-Path $pkg.InstallLocation "AppxManifest.xml") -Raw
        $app = @($manifest.Package.Applications.Application | Where-Object { $_.Id -eq $appId })[0]
        if (-not $app) { $app = @($manifest.Package.Applications.Application)[0] }
        $ve = $app.VisualElements
        $logo = $ve.Square44x44Logo
        if (-not $logo) { $logo = $ve.Square150x150Logo }
        if (-not $logo) { return "application-x-executable" }
        $base = Join-Path $pkg.InstallLocation $logo
        $dir = Split-Path $base -Parent
        $stem = [System.IO.Path]::GetFileNameWithoutExtension($base)
        # assets ship as name.scale-200.png / name.targetsize-256.png variants
        $best = Get-ChildItem $dir -Filter "$stem*.png" -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -notmatch "contrast|_light|_dark" } |
            Sort-Object Length -Descending | Select-Object -First 1
        if ($best) { return $best.FullName }
        if (Test-Path $base) { return $base }
    } catch {}
    return "application-x-executable"
}

$count = 0

# ---------------------------------------------------------------------------
# 1. classic .lnk shortcuts
# ---------------------------------------------------------------------------
$startMenuDirs = @(
    (Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs"),
    (Join-Path $env:ProgramData "Microsoft\Windows\Start Menu\Programs")
)

$shell = New-Object -ComObject WScript.Shell

foreach ($dir in $startMenuDirs) {
    if (-not (Test-Path $dir)) {
        continue
    }
    Get-ChildItem -Path $dir -Filter "*.lnk" -Recurse -ErrorAction SilentlyContinue | ForEach-Object {
        $link = $_
        try {
            $shortcut = $shell.CreateShortcut($link.FullName)
            $target = $shortcut.TargetPath
            $args = $shortcut.Arguments
        } catch {
            return
        }
        if (-not $target -or -not (Test-Path $target)) {
            return  # dangling or system shortcut
        }
        $baseName = [System.IO.Path]::GetFileNameWithoutExtension($link.Name)
        # Skip obvious maintenance entries (unicode escapes avoid script
        # encoding issues under Windows PowerShell 5.1)
        if ($baseName -match "Uninstall|Readme|README|Help|Update|\u5378\u8f7d") {
            return
        }
        $ext = [System.IO.Path]::GetExtension($target).ToLower()
        if ($ext -notin @(".exe", ".bat", ".cmd", ".com")) {
            return
        }
        $parentDir = Split-Path (Split-Path $link.FullName -Parent) -Leaf
        $category = Get-Category $baseName $parentDir

        # Escape the Exec line: quote paths containing spaces
        $execTarget = if ($target -match " ") { '"' + $target + '"' } else { $target }
        $execArgs = if ($args) { " " + $args } else { "" }

        $icon = Get-AppIcon $target $link.FullName
        if (-not $icon) { $icon = Get-ExeIcon $target $link.FullName }
        Write-DesktopFile $baseName ($execTarget + $execArgs) (Split-Path $target -Parent) $icon $category $link.FullName
        $count++
    }
}

# ---------------------------------------------------------------------------
# 2. UWP (Store) applications
# ---------------------------------------------------------------------------
# Get-StartApps returns Name/AppID (AppUserModelID). UWP apps have no
# exe; launch via explorer's shell:AppsFolder with the AUMID.
$uwp = @()
try {
    $uwp = Get-StartApps -ErrorAction Stop
} catch {
    Write-Warning "Get-StartApps unavailable: $($_.Exception.Message)"
}
foreach ($app in $uwp) {
    $name = [string]$app.Name
    if (-not $name) { continue }
    if ($name -match "Uninstall|Readme|Help|\u5378\u8f7d") { continue }
    $aumid = [string]$app.AppID
    if (-not $aumid) { continue }
    # Get-StartApps also lists classic exe entries (AppID = exe path);
    # those already come from the .lnk pass - keep real UWP AUMIDs only
    # (PackageFamily!AppId or "Microsoft.*" forms).
    if ($aumid -match '\.exe$' -or $aumid -match '^[A-Za-z]:') { continue }
    $parentDir = "Apps"
    $category = Get-Category $name $parentDir
    $exec = "explorer.exe `"shell:AppsFolder\$aumid`""
    $icon = Get-AppIcon "shell:AppsFolder\$aumid" ("uwp:" + $aumid)
    if (-not $icon) { $icon = Get-UwpIcon $aumid }
    Write-DesktopFile $name $exec "" $icon $category ("uwp:" + $aumid)
    $count++
}

Write-Host "Generated $count .desktop bridge files in $outDir"

if ($RebuildSycoca) {
    # The Plasma session puts its bin\ first on PATH (works for installs from
    # the release zip); CRAFT_ROOT is the fallback for a manual run.
    $kbuildsycoca = (Get-Command kbuildsycoca6.exe -ErrorAction SilentlyContinue).Source
    if (-not $kbuildsycoca -and $env:CRAFT_ROOT) {
        $kbuildsycoca = Join-Path $env:CRAFT_ROOT "bin\kbuildsycoca6.exe"
    }
    if ($kbuildsycoca -and (Test-Path $kbuildsycoca)) {
        & $kbuildsycoca 2>&1 | Out-Null
        Write-Host "ksycoca rebuilt"
    } else {
        Write-Warning "kbuildsycoca6 not found - run it manually after this script"
    }
}
