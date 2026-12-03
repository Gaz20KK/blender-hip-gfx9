@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup_gfx9.ps1" -Action uninstall
pause
