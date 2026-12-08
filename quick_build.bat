@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>&1
cl /nologo /std:c++17 /EHsc /O2 /LD /Isrc/native_d4gse src/native_d4gse/d4gse_native_overlay.cpp /Fesrc/native_d4gse/d4gse_native_overlay.dll /link /DLL /NOIMPLIB /ENTRY:DLLEntryPoint > build.log 2>&1
echo BUILD EXIT CODE: %errorlevel%
exit /b %errorlevel%
