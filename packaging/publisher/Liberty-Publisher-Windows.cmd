@echo off
setlocal
if "%~1"=="" (
  echo Deposez le dossier signe de la librairie sur ce fichier CMD.
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0tools\packaging\library-windows.ps1" -Pack "%~f1" -OutputDir "%~dp1Installateurs"
set "result=%ERRORLEVEL%"
if not "%result%"=="0" pause
exit /b %result%
