@echo off
rem ===========================================================================
rem  build.bat - one-click build for the C++ Linear Algebra Game (v1.7)
rem ---------------------------------------------------------------------------
rem  Usage (run from this folder):
rem      build.bat            build the release GUI executable
rem      build.bat test       build and run all automated tests
rem      build.bat capture    build the UI screenshot tool
rem      build.bat clean      remove build artifacts
rem
rem  No third-party libraries are required: a C++17 capable MinGW-w64 g++ is
rem  enough.  If g++ is not on PATH, edit MINGW_BIN below or set the same
rem  environment variable before calling this script.
rem
rem  NOTE: this file is intentionally ASCII-only.  cmd.exe decodes .bat files
rem  with the OEM code page, so UTF-8 Chinese text inside a batch file can
rem  corrupt the script itself.  Chinese documentation lives in ..\文档\ .
rem ===========================================================================
setlocal enabledelayedexpansion

rem Run from the folder that contains this script, no matter where it is called.
cd /d "%~dp0"

rem ---- MinGW bin directory (edit if needed) --------------------------------
if "%MINGW_BIN%"=="" set "MINGW_BIN=C:\Program Files\CodeBlocks\MinGW\bin"
set "PATH=%MINGW_BIN%;%PATH%"

set "CXX=g++"
set "CXXFLAGS=-std=c++17 -Wall -Wextra -O2 -D_WIN32_WINNT=0x0601 -Iinclude"
set "LDFLAGS=-static -lgdi32 -luser32"
set "OUTDIR=build"

if /i "%~1"=="clean" goto :clean

rem ---- locate the compiler -------------------------------------------------
where %CXX% >nul 2>nul
if errorlevel 1 (
    echo [ERROR] g++ not found. Install MinGW-w64 and point MINGW_BIN to its bin folder.
    echo         current MINGW_BIN = %MINGW_BIN%
    exit /b 1
)

if not exist "%OUTDIR%" mkdir "%OUTDIR%"

rem ---- sources shared by the app and the tests ------------------------------
set "CORE=src\expr.cpp src\fraction.cpp src\matrix.cpp src\textutil.cpp src\json.cpp src\help_texts.cpp src\win32ui.cpp src\matrixgrid.cpp src\progress.cpp src\gamebase.cpp src\game_mode1.cpp src\game_mode2.cpp src\game_mode3.cpp src\game_mode4.cpp"

if /i "%~1"=="test" goto :test
if /i "%~1"=="capture" goto :capture

rem ---- release build: GUI subsystem, entry point wWinMain -------------------
echo [1/1] building release executable ...
%CXX% %CXXFLAGS% -municode -mwindows -o "%OUTDIR%\LinearAlgebraGame.exe" src\main.cpp src\launcher.cpp %CORE% %LDFLAGS%
if errorlevel 1 (
    echo [ERROR] build failed.
    exit /b 1
)
echo.
echo Build OK: %CD%\%OUTDIR%\LinearAlgebraGame.exe
echo Double-click it to play. game_progress.json is created next to the exe.
goto :eof

rem ---- tests ---------------------------------------------------------------
:test
echo [1/4] symbolic-expression parity test (against real sympy) ...
%CXX% %CXXFLAGS% -o "%OUTDIR%\test_expr.exe" tests\test_expr.cpp src\expr.cpp src\fraction.cpp src\matrix.cpp %LDFLAGS%
if errorlevel 1 exit /b 1
"%OUTDIR%\test_expr.exe" "tests\expr_vectors.txt"
if errorlevel 1 exit /b 1

echo.
echo [2/4] numeric-kernel parity test ...
%CXX% %CXXFLAGS% -o "%OUTDIR%\test_math.exe" tests\test_math.cpp src\expr.cpp src\fraction.cpp src\matrix.cpp %LDFLAGS%
if errorlevel 1 exit /b 1
"%OUTDIR%\test_math.exe" "tests\math_vectors.txt"
if errorlevel 1 exit /b 1

echo.
echo [3/4] game logic test ...
rem  test_game also links src\launcher.cpp: the settings-dialog regression
rem  test goes through the real launcher path (gear button -> openSettings).
%CXX% %CXXFLAGS% -o "%OUTDIR%\test_game.exe" tests\test_game.cpp src\launcher.cpp %CORE% %LDFLAGS%
if errorlevel 1 exit /b 1
"%OUTDIR%\test_game.exe"
if errorlevel 1 exit /b 1

echo.
echo [4/4] demo-mode test ...
%CXX% %CXXFLAGS% -o "%OUTDIR%\test_demo.exe" tests\test_demo.cpp %CORE% %LDFLAGS%
if errorlevel 1 exit /b 1
"%OUTDIR%\test_demo.exe"
if errorlevel 1 exit /b 1

echo.
echo All tests passed.
goto :eof

rem ---- UI capture tool -----------------------------------------------------
:capture
echo building the UI capture tool ...
%CXX% %CXXFLAGS% -municode -o "%OUTDIR%\capture_ui.exe" tests\capture_ui.cpp src\launcher.cpp %CORE% %LDFLAGS%
if errorlevel 1 exit /b 1
echo Build OK: %OUTDIR%\capture_ui.exe
goto :eof

rem ---- clean ---------------------------------------------------------------
:clean
if exist "%OUTDIR%" (
    rmdir /s /q "%OUTDIR%"
    echo Removed %OUTDIR%
) else (
    echo Nothing to clean.
)
goto :eof
