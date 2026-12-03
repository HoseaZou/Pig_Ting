@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0simulator\build.ps1" -Demo
if errorlevel 1 pause
