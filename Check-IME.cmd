@echo off
setlocal
cd /d "%~dp0"
echo Microsoft IME local geometry diagnostic v3 (no input content).
echo Exit CatCursor first. Open the same failing app with a blank input area.
echo After the next key, switch to that app and type harmless Pinyin. Notepad is a useful comparison.
echo Select a candidate, then type again; keep the candidate visible briefly.
echo This test runs 20 seconds, logs no input text, and changes no settings.
pause
start "" /wait "%~dp0CatCursor.exe" --ime-diagnostic
set "rc=%errorlevel%"
echo Exit code: %rc%
echo Result: ime-diagnostic.log in this folder.
echo The file stays local. Review it before sharing.
pause
exit /b %rc%
