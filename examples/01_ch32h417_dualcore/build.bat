@echo off
setlocal
echo =======================================================
echo Building CH32H417 Dual-Core Demo (V5F 400MHz + V3F 150MHz)
echo =======================================================

:: Set toolchain environment
set "TOOLCHAIN=D:\code\netlink\tool\MounRiverStudio\MounRiver_Studio2\resources\app\resources\win32\components\WCH\Toolchain\RISC-V Embedded GCC12\bin"
set "PATH=%TOOLCHAIN%;%PATH%"
set "PYTHON=C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe"

make all
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed with error code %ERRORLEVEL%
    exit /b %ERRORLEVEL%
)

echo [SUCCESS] Dual-Core Firmware Built Successfully!
endlocal
