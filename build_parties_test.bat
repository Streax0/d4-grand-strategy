@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cl /nologo /std:c++17 /EHsc /O2 /Isrc\native_d4gse tests\test_parties_multi.cpp /Fe:tests\test_parties_multi.exe
if errorlevel 1 exit /b 1
cd /d %~dp0
tests\test_parties_multi.exe
