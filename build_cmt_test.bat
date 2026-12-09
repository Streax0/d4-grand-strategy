@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cd /d %~dp0
cl /nologo /std:c++17 /EHsc /O2 /utf-8 /Isrc\native_d4gse tests\test_committee_stage.cpp /Fe:tests\test_committee_stage.exe
if errorlevel 1 exit /b 1
tests\test_committee_stage.exe
