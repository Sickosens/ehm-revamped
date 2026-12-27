@echo off
rem Turns the mod off or on without removing it. It starts files\Installer.ps1, which you can read with Notepad.
rem "Bypass" holds only for this one start; the settings of Windows stay as they are.
if not exist "%~dp0files\Installer.ps1" goto missing
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\Installer.ps1" -Switch
echo.
pause
exit /b
:missing
echo The folder "files" is not beside this file. Close this window, right click on the zip,
echo choose Extract All, then start this file again in the new folder.
echo.
pause
exit /b 1
