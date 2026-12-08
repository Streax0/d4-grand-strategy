@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cl /std:c++17 /EHsc /O2 /LD /Isrc/native_d4gse src/native_d4gse/d4gse_native_overlay.cpp /Fesrc/native_d4gse/d4gse_native_overlay_new.dll /link /DLL /NOIMPLIB
if errorlevel 1 (
  echo BUILD FAILED
  exit /b 1
)
echo BUILD SUCCESS
