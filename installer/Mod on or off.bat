@echo off
rem Turns the mod off or on without removing it. It starts files\Installer.ps1, which you can read with Notepad.
rem "Bypass" holds only for this one start; the settings of Windows stay as they are.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\Installer.ps1" -Switch
echo.
pause
