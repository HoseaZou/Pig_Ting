@echo off
setlocal
node "%~dp0customization\generate.mjs"
if errorlevel 1 (
    pause
    exit /b 1
)
node "%~dp0customization\music.mjs"
if errorlevel 1 (
    pause
    exit /b 1
)
echo Custom assets and music generated. Rebuild simulator or Arduino firmware to apply.
pause
