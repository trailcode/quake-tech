@echo off
setlocal
REM Usage: scripts\check-nonascii-src.cmd
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0check-nonascii-src.ps1" %*
exit /b %ERRORLEVEL%
