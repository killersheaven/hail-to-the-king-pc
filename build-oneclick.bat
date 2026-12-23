@echo off
rem Builds the one-click Windows program: no disc needed here and no game code inside;
rem it prepares the game from the player's own disc each time it starts. See README.md.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -OneClick %*
echo.
pause
