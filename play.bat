@echo off
rem Double-click to play: starts the debug server, loads the board, opens the game window. "play.bat pc" plays without a board.
cd /d "%~dp0"
set PYTHON=python
set PORT=COM3
set SDK=
if exist paths.txt for /f "usebackq eol=# tokens=1,* delims==" %%a in ("paths.txt") do set "%%a=%%b"
if /i "%1"=="pc" goto pc
if "%SDK%"=="" ( echo Copy paths.example.txt to paths.txt and enter the paths of this computer first. & pause & exit /b 1 )
set "SDK=%SDK:/=\%"
if not exist "%SDK%\bin\xsct.bat" ( echo SDK not found: %SDK%  - check paths.txt & pause & exit /b 1 )
for %%f in (game2_pl.elf monster2.bit) do if not exist "build\%%f" ( echo build\%%f is missing. Build it or get it from a teammate, see README.md & pause & exit /b 1 )
netstat -ano | findstr /c:"127.0.0.1:43121" | findstr LISTENING >nul
if errorlevel 1 (
  start "board debug server - keep open" /min cmd /c "%SDK%\bin\hw_server.bat" -s tcp:127.0.0.1:43121
  ping -n 4 127.0.0.1 >nul
)
set TRY=0
:load
set /a TRY+=1
echo Loading the game onto the board, about 10 seconds ... (try %TRY% of 3)
call "%SDK%\bin\xsct.bat" sw/board/run.tcl build/game2_pl.elf build/monster2.bit start > build\load.txt 2>&1
findstr RUNNING build\load.txt >nul
if not errorlevel 1 goto run
rem after a loose cable the server needs up to half a minute to find the board again
if %TRY% lss 3 ( ping -n 9 127.0.0.1 >nul & goto load )
echo.
echo The board did not start. Check the USB cable and the power switch, then try again.
echo Details are in build\load.txt. To play without a board: play.bat pc
pause
exit /b 1
:run
"%PYTHON%" sw\window\game2.py --port %PORT%
if errorlevel 1 pause
exit /b
:pc
"%PYTHON%" sw\window\game2.py --pc
if errorlevel 1 pause
