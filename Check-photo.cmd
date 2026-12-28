@echo off
cd /d "%~dp0"
if "%~1"=="" (
  echo Drag one .cattex file onto this script, or pass its path as an argument.
  pause
  exit /b 2
)
start "" /wait CatCursor.exe --render-photo "%~f1" "%~dp0photo-check"
set rc=%errorlevel%
if "%rc%"=="0" (
  echo Created photo-check PNG samples.
) else (
  echo Failed, exit code %rc%. Check the .cattex format and directory permissions.
)
pause
exit /b %rc%
