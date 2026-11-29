# ============================================================================
# craft-setup.ps1 - prepare a CraftRoot for this repo: generate the overlay
# recipes (craft\gen-overlay.py) and point Craft at them
#
# Replaces the hand edits the original project kept only in its CraftRoot:
#   * [Blueprints] Locations -> <repo>\craft\blueprints (pinned recipes)
#   * EnableDailyUpdates = False (keeps the stock blueprints stable)
#   * etc\BlueprintSettings.ini section managed between markers
#
# Idempotent. Usage:
#   powershell -File scripts\craft-setup.ps1 -CraftRoot <path>
# CraftRoot: -CraftRoot or $env:CRAFT_ROOT.
# ============================================================================
param(
    [string]$CraftRoot = $(if ($env:CRAFT_ROOT) { $env:CRAFT_ROOT } else { throw "pass -CraftRoot or set CRAFT_ROOT" })
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..").Path
$overlay = Join-Path $repo "craft\blueprints"
& python (Join-Path $repo "craft\gen-overlay.py") --craft-root $CraftRoot
if ($LASTEXITCODE -ne 0) { throw "gen-overlay.py failed" }
$settings = Join-Path $CraftRoot "etc\CraftSettings.ini"
if (-not (Test-Path $settings)) { throw "CraftSettings.ini not found under $CraftRoot" }

function Set-IniValue([string[]]$lines, [string]$section, [string]$key, [string]$value) {
    $out = New-Object System.Collections.Generic.List[string]
    $inSection = $false; $done = $false
    foreach ($l in $lines) {
        if ($l -match '^\s*\[(.+)\]\s*$') {
            if ($inSection -and -not $done) { $out.Add("$key = $value"); $done = $true }
            $inSection = ($Matches[1] -eq $section)
        } elseif ($inSection -and $l -match "^\s*#?\s*$([regex]::Escape($key))\s*=") {
            if (-not $done) { $out.Add("$key = $value"); $done = $true }
            continue
        }
        $out.Add($l)
    }
    if (-not $done) {
        if (-not $inSection) { $out.Add("[$section]") }
        $out.Add("$key = $value")
    }
    return ,$out.ToArray()
}

$lines = Get-Content $settings
$lines = Set-IniValue $lines "Blueprints" "Locations" $overlay
$lines = Set-IniValue $lines "Blueprints" "EnableDailyUpdates" "False"
Set-Content -Path $settings -Value $lines -Encoding ascii
Write-Host "CraftSettings.ini: Locations=$overlay, EnableDailyUpdates=False"

# --- BlueprintSettings.ini: merge key by key --------------------------------
# Craft rewrites this file itself (it drops comments and re-serializes the
# sections), and its parser rejects duplicate sections, so values are merged
# into existing sections instead of appended as a block.
$bpFile = Join-Path $CraftRoot "etc\BlueprintSettings.ini"
$bp = if (Test-Path $bpFile) { @(Get-Content $bpFile) } else { @() }
# drop the block written by earlier versions of this script
$filtered = New-Object System.Collections.Generic.List[string]
$skip = $false
foreach ($l in $bp) {
    if ($l -like '# >>> plasma-windows*') { $skip = $true; continue }
    if ($l -like '# <<< plasma-windows*') { $skip = $false; continue }
    if (-not $skip) { $filtered.Add($l) }
}
$bp = $filtered.ToArray()
$section = $null
foreach ($l in Get-Content (Join-Path $repo "craft\BlueprintSettings.ini")) {
    if ($l -match '^\s*[;#]' -or $l.Trim() -eq '') { continue }
    if ($l -match '^\s*\[(.+)\]\s*$') { $section = $Matches[1]; continue }
    if ($section -and $l -match '^\s*([^=]+?)\s*=\s*(.*)$') {
        $bp = Set-IniValue $bp $section $Matches[1] $Matches[2]
    }
}
# packages whose sources live in this repo (path depends on the checkout)
$bp = Set-IniValue $bp "kde/plasma/pw-dbus-interfaces" "srcDir" (Join-Path $repo "craft\sources\pw-dbus-interfaces")
Set-Content -Path $bpFile -Value $bp -Encoding ascii
Write-Host "BlueprintSettings.ini: plasma-windows settings merged"
