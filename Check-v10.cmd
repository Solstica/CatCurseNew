@echo off
setlocal
pushd "%~dp0"
start "" /wait "%CD%\CatCursor.exe" --v8-test
set "rc8=%errorlevel%"
if exist v8-test.log type v8-test.log
start "" /wait "%CD%\CatCursor.exe" --v9-test
set "rc9=%errorlevel%"
if exist v9-test.log type v9-test.log
echo.
echo Synthetic IME/perch/scene test exit: %rc8%
echo Window reaction test exit: %rc9%
echo Native Microsoft Pinyin and browser providers require manual testing.
popd
pause
if not "%rc8%"=="0" exit /b %rc8%
exit /b %rc9%
