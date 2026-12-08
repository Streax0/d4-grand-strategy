@echo off
rem Bramka przed-deployowa D4GSE — 7 kontroli (bug-hunter 2026-12-08).
rem Exit 0 = PASS, 1 = FAIL.
cd /d "%~dp0.."
python tools\predeploy_gate.py %*
