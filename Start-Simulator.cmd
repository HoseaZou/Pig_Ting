@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0simulator\build.ps1" -Launch
if errorlevel 1 (
    pause
    exit /b 1
)
