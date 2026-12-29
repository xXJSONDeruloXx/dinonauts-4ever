@echo off
setlocal
set "JEEP_MUTE=1"
set "disc=%~dp0DINONAUTS.iso"
if not "%~1"=="" set "disc=%~1"
if not exist "%disc%" (
  echo Drag your DINONAUTS.iso onto Play.cmd or place it next to this file.
  pause
  exit /b 2
)
"%~dp0jeep-native.exe" "%disc%"
if errorlevel 1 (
  pause
  exit /b 1
)
