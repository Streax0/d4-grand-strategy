@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>&1
cl /nologo /std:c++17 /EHsc /O2 /Isrc/native_d4gse tests/test_native_legislation_scenarios.cpp /Fetests/test_native_legislation_scenarios_new.exe
if errorlevel 1 exit /b 1
