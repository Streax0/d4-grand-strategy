$ErrorActionPreference = "Stop"
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"
if (-not (Test-Path $vcvars)) { throw "MSVC x86 environment not found at $vcvars" }
$sourceDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$source = Join-Path $sourceDir "d4gse_native_overlay.cpp"
$def = Join-Path $sourceDir "d4gse_native_overlay.def"
$output = Join-Path $sourceDir "d4gse_native_overlay.dll"
$cmd = "call `"$vcvars`" && cl.exe /nologo /O2 /EHsc /std:c++17 /utf-8 /DWIN32 /LD `"$source`" /link /DEF:`"$def`" /OUT:`"$output`" opengl32.lib user32.lib gdi32.lib gdiplus.lib"
cmd.exe /d /c $cmd
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $output)) { throw "Native overlay build failed" }
Write-Host "Built x86 native overlay: $output ($((Get-Item $output).Length) bytes)"
