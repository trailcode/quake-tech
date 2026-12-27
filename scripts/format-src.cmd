@echo off
setlocal
REM Usage: scripts\format-src.cmd
REM Delegates to scripts\format_cpp.py — see agents\conventions\cpp-format.md.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0format-src.ps1" %*
exit /b %ERRORLEVEL%
