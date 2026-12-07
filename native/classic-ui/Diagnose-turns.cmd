@echo off
setlocal
cd /d "%~dp0"
set "RETROCYCLES_TURN_TRACE=1"
echo turn check
echo.
echo use the same profile as your usual launcher.
echo 1. Launch.cmd
echo 2. retrocycles.exe
echo.
choice /c 12 /n /m "choose 1 or 2: "
if errorlevel 2 goto direct
retrocycles.exe --datadir . --userdatadir profile --userconfigdir profile
echo.
echo trace location: profile\var\turn-input.txt (written after a normal exit).
pause
exit /b
:direct
retrocycles.exe --datadir .
echo.
echo trace location: %APPDATA%\Armagetron\var\turn-input.txt (written after a normal exit).
pause
