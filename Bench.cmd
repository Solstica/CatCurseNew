@echo off
cd /d "%~dp0"
start "" /wait "%~dp0CatCursor.exe" --bench 10
if errorlevel 1 (echo Benchmark failed & pause & exit /b 1)
type bench.log
pause
