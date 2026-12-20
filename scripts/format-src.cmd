@echo off
setlocal
REM Usage: scripts\format-src.cmd
REM See format-src.ps1 header: discouraged for multi-person or mature projects.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0format-src.ps1" %*
exit /b %ERRORLEVEL%
