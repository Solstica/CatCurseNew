@echo off
setlocal
pushd "%~dp0"
start "" /wait "%CD%\CatCursor.exe" --v8-test
set "rc=%errorlevel%"
if "%rc%"=="0" (type v8-test.log) else (echo Test failed - exit code %rc%. See v8-test.log if written.)
popd
pause
exit /b %rc%
