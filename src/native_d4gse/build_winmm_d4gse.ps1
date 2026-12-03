$ErrorActionPreference = "Stop"

$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars32.bat"

if (-not (Test-Path $vcvars)) {
    throw "MSVC x86 environment not found at $vcvars"
}

$sourceDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$source = Join-Path $sourceDir "winmm_d4gse.cpp"
$def = Join-Path $sourceDir "winmm_d4gse.def"
$output = Join-Path $sourceDir "winmm.dll"

$cmd = "call `"$vcvars`" && cl.exe /nologo /O2 /EHsc /DWIN32 /LD `"$source`" /link /DEF:`"$def`" /OUT:`"$output`""
cmd.exe /d /c $cmd

if (-not (Test-Path $output)) {
    throw "Failed to build winmm.dll"
}

$signature = Get-AuthenticodeSignature $output -ErrorAction SilentlyContinue
Write-Host "Built native hook: $output"
Write-Host "Size: $((Get-Item $output).Length) bytes"
