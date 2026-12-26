@echo off
setlocal
pushd "%~dp0"
start "" /wait "%CD%\CatCursor.exe" --v9-test
set "rc=%errorlevel%"
if "%rc%"=="0" (type v9-test.log) else (echo Test failed - exit code %rc%. See v9-test.log if written.)
popd
pause
exit /b %rc%
