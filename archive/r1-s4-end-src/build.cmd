@echo off
rem Winter Postcards 2 build. Usage: build.cmd [Release^|Debug]
setlocal
set "CFG=%~1"
if "%CFG%"=="" set "CFG=Release"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build.ps1" -Config %CFG%
exit /b %ERRORLEVEL%
