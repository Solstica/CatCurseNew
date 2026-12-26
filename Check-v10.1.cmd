@echo off
setlocal
pushd "%~dp0"
start "" /wait "%CD%\CatCursor.exe" --v8-test
set "rc8=%errorlevel%"
if exist v8-test.log type v8-test.log
start "" /wait "%CD%\CatCursor.exe" --v9-test
set "rc9=%errorlevel%"
if exist v9-test.log type v9-test.log
start "" /wait "%CD%\CatCursor.exe" --v101-test
set "rc101=%errorlevel%"
if exist v101-test.log type v101-test.log
echo.
echo Synthetic edge/IME/scene test exit: %rc8%
echo Window event and reaction test exit: %rc9%
echo Live-pointer return test exit: %rc101%
echo Native Windows IME and browser providers still require manual tests.
popd
pause
if not "%rc8%"=="0" exit /b %rc8%
if not "%rc9%"=="0" exit /b %rc9%
exit /b %rc101%
