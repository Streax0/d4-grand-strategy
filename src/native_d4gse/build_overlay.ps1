$ErrorActionPreference = "Stop"
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"
$sourceDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$source = Join-Path $sourceDir "d4gse_overlay.cpp"
$def = Join-Path $sourceDir "d4gse_overlay.def"
$output = Join-Path $sourceDir "d4gse_overlay.dll"
$cmd = "call `"$vcvars`" && cl.exe /nologo /O2 /EHsc /DWIN32 /LD `"$source`" /link /DEF:`"$def`" /OUT:`"$output`" user32.lib gdi32.lib shell32.lib"
cmd.exe /d /c $cmd
if (-not (Test-Path $output)) { throw "Overlay build failed" }
Write-Host "Built x86 overlay: $output"
