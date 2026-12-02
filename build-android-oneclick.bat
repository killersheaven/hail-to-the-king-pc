@echo off
rem Builds the self-building Android app (no disc needed; it reads your disc on the device).
rem See README-android in games\hail-to-the-king\dist.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Android -SelfBuilding %*
echo.
pause
