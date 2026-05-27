@echo off
REM ─────────────────────────────────────────────────────────────────────────
REM build.bat — Windows Build Script
REM
REM Requirements: MinGW-w64 (g++) OR Visual Studio (cl.exe) must be installed
REM
REM Download MinGW: https://www.mingw-w64.org/
REM After install, add MinGW's bin folder to your PATH
REM
REM Run this file: double-click it, or run in cmd: build.bat
REM ─────────────────────────────────────────────────────────────────────────

echo Building HTTP Client for Windows...

REM Compile both .cpp files and link against ws2_32 (WinSock library)
REM   -std=c++17  = C++17 standard
REM   -Wall       = all warnings
REM   -o          = output file name
REM   -lws2_32    = link WinSock 2 library (required for socket functions on Windows)

g++ -std=c++17 -Wall src/main.cpp src/http_client.cpp -o http_client.exe -lws2_32

REM Check if compilation succeeded
IF %ERRORLEVEL% EQU 0 (
    echo.
    echo Build successful!
    echo.
    echo Run with:
    echo   http_client.exe example.com
    echo   http_client.exe neverssl.com /
    echo   http_client.exe httpbin.org /get
) ELSE (
    echo.
    echo Build FAILED!
    echo Make sure g++ is installed and in your PATH.
    echo Download MinGW-w64 from: https://www.mingw-w64.org/
)

pause
