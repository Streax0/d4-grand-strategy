$ErrorActionPreference = "Stop"
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"
$sourceDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$source = Join-Path $sourceDir "launch_with_overlay.cpp"
$output = Join-Path $sourceDir "Launch_D4GSE_Native.exe"
$cmd = "call `"$vcvars`" && cl.exe /nologo /O2 /EHsc /DWIN32 `"$source`" /link /SUBSYSTEM:WINDOWS /OUT:`"$output`" user32.lib"
cmd.exe /d /c $cmd
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $output)) { throw "Native launcher build failed with exit code $LASTEXITCODE" }
Write-Host "Built x86 launcher: $output"
