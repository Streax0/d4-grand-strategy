<#
.SYNOPSIS
    D4GSE Workspace to Democracy 4 User Mods Directory Synchronization Script.
.DESCRIPTION
    Resolves the active Democracy 4 user mod directory (accounting for OneDrive redirection)
    and synchronizes staged mod files from the workspace repository to the target game directory.
#>

[CmdletBinding()]
param(
    [string]$SourcePath = "",
    [string]$TargetModPath = "",
    [string]$BaseGamePath = "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4"
)

$ErrorActionPreference = "Stop"

if (-not $SourcePath) {
    if ($PSScriptRoot) {
        $SourcePath = Split-Path -Parent $PSScriptRoot
    } else {
        $SourcePath = "c:\Users\damia\OneDrive\Pulpit\mod"
    }
}

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host " Democracy 4: Grand Strategy Expansion (D4GSE) Deploy Tool " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

# 1. Resolve Target User Mod Directories
$targetPaths = [System.Collections.Generic.List[string]]::new()
if ($TargetModPath) {
    $targetPaths.Add($TargetModPath)
} else {
    $docs = [Environment]::GetFolderPath([Environment+SpecialFolder]::MyDocuments)
    $candidates = @(
        "C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse",
        (Join-Path $docs "My Games\Democracy4\mods\d4gse"),
        "$env:USERPROFILE\Documents\My Games\Democracy4\mods\d4gse"
    )

    foreach ($cand in $candidates) {
        $parent = Split-Path $cand -Parent
        if ((Test-Path $parent) -or (Test-Path $cand)) {
            if (-not $targetPaths.Contains($cand)) {
                $targetPaths.Add($cand)
            }
        }
    }

    if ($targetPaths.Count -eq 0) {
        $targetPaths.Add("C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse")
    }
}

Write-Host "[INFO] Source Staging : $SourcePath" -ForegroundColor Gray
foreach ($tp in $targetPaths) {
    Write-Host "[INFO] Target Mod Path: $tp" -ForegroundColor Gray
}

# 2. Files and Directories to Sync
$syncItems = @(
    "config.txt",
    "Launch_D4GSE.bat",
    "🏛️ PARLAMENT.bat",
    "Odinstaluj_D4GSE.bat",
    "data\simulation",
    "data\missions",
    "data\svg",
    "data\regimes",
    "data\d4gse",
    "translations"
)

$totalSynced = 0

foreach ($targetDir in $targetPaths) {
    # Ensure target directory exists
    if (-not (Test-Path $targetDir)) {
        Write-Host "[INFO] Creating target directory: $targetDir" -ForegroundColor Yellow
        New-Item -ItemType Directory -Path $targetDir -Force | Out-Null
    }

    # Clean stray batch files in translations/English
    $targetTrans = Join-Path $targetDir "translations\English"
    if (Test-Path $targetTrans) {
        $strayFiles = Get-ChildItem -Path $targetTrans -Filter "*_batch_*.csv" -File
        foreach ($stray in $strayFiles) {
            Write-Host "[CLEAN] Purging stray batch file: $($stray.FullName)" -ForegroundColor Magenta
            Remove-Item -Path $stray.FullName -Force
        }
    }

    $syncedCount = 0
    foreach ($item in $syncItems) {
        $src = Join-Path $SourcePath $item
        $dest = Join-Path $targetDir $item

        if (-not (Test-Path $src)) {
            Write-Warning "[WARN] Source path does not exist: $src"
            continue
        }

        # Purge SVG folder prior to copy to ensure NTFS registers strictly lowercase filenames
        if ($item -eq "data\svg" -and (Test-Path $dest)) {
            Remove-Item -Path "$dest\*.svg" -Force -ErrorAction SilentlyContinue
        }

        if (Test-Path $src -PathType Container) {
            if (-not (Test-Path $dest)) {
                New-Item -ItemType Directory -Path $dest -Force | Out-Null
            }
            $files = Get-ChildItem -Path $src -Recurse -File
            foreach ($f in $files) {
                $relative = $f.FullName.Substring($src.Length).TrimStart('\', '/')
                $destFile = Join-Path $dest $relative
                $destDir = Split-Path $destFile -Parent
                if (-not (Test-Path $destDir)) {
                    New-Item -ItemType Directory -Path $destDir -Force | Out-Null
                }
                Copy-Item -Path $f.FullName -Destination $destFile -Force
                $syncedCount++
            }
        } else {
            $destDir = Split-Path $dest -Parent
            if (-not (Test-Path $destDir)) {
                New-Item -ItemType Directory -Path $destDir -Force | Out-Null
            }
            Copy-Item -Path $src -Destination $dest -Force
            if ($item -eq "config.txt") {
                $configText = Get-Content -LiteralPath $dest -Raw
                $portablePath = $targetDir.Replace('\', '/')
                if ($configText -match '(?im)^\s*path\s*=') {
                    $configText = [regex]::Replace($configText, '(?im)^\s*path\s*=.*$', "path = $portablePath")
                } else {
                    $configText = [regex]::Replace($configText, '(?im)^(\s*\[config\]\s*)$', "`$1`r`npath = $portablePath", 1)
                }
                Set-Content -LiteralPath $dest -Value $configText -Encoding UTF8
            }
            $syncedCount++
        }
    }
    $totalSynced += $syncedCount
    Write-Host "[INFO] Deployed $syncedCount files to $targetDir" -ForegroundColor Green
}

Write-Host "============================================================" -ForegroundColor Green
Write-Host " Synchronization Complete! $totalSynced total files deployed." -ForegroundColor Green
Write-Host "============================================================" -ForegroundColor Green
