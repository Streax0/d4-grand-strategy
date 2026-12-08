@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cl /nologo /std:c++17 /EHsc /O2 /LD /Isrc/native_d4gse /DJSONUTIL_NEURON_DELTAS=1 /DJSONUTIL_SPLIT_OBJECTS=1 src/native_d4gse/d4gse_native_overlay.cpp src/native_d4gse/winmm_d4gse.cpp /Fesrc/native_d4gse/d4gse_native_overlay_new.dll /link /DLL /NOIMPLIB /ENTRY:DLLEntryPoint
if errorlevel 1 (
  echo BUILD FAILED
  exit /b 1
)
echo BUILD SUCCESS
