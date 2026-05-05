@echo off
REM Build and Flash script for Heltec TTNMapper
REM Configure COM_PORT and BAUD_RATE as needed

setlocal enabledelayedexpansion

set COM_PORT=COM3
set BAUD_RATE=921600
set IDF_PATH_SET=0

REM Check if IDF_PATH is set
if defined IDF_PATH (
    echo IDF_PATH is set: %IDF_PATH%
    set IDF_PATH_SET=1
) else (
    echo Error: IDF_PATH not set. Please source ESP-IDF export.bat first.
    echo.
    echo Try: C:\path\to\esp-idf\export.bat
    pause
    exit /b 1
)

echo.
echo ===== Heltec TTNMapper Build and Flash =====
echo COM Port: %COM_PORT%
echo Baud Rate: %BAUD_RATE%
echo.

REM Full clean and build
echo [1/4] Cleaning...
call idf.py fullclean
if errorlevel 1 (
    echo Error during clean
    pause
    exit /b 1
)

echo [2/4] Building...
call idf.py build
if errorlevel 1 (
    echo Error during build
    pause
    exit /b 1
)

echo [3/4] Flashing...
call idf.py -p %COM_PORT% -b %BAUD_RATE% flash
if errorlevel 1 (
    echo Error during flash
    echo.
    echo Troubleshooting:
    echo - Verify USB cable is connected
    echo - Check COM port in Device Manager
    echo - Try pressing BOOT button on device during flash
    echo - If using USB hub, try connecting directly to computer
    pause
    exit /b 1
)

echo [4/4] Starting monitor (Ctrl+] to exit)...
call idf.py -p %COM_PORT% monitor

:end
pause
