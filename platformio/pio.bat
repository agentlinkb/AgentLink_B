@echo off
setlocal
set "PYTHONIOENCODING=utf-8"
set "PLATFORMIO_CORE_DIR=%~dp0.platformio"

:: Ensure GCC can locate tools, standard headers, and libraries when accessed over UNC paths
set "TOOLCHAIN_DIR=%~dp0.platformio\packages\toolchain-gccarmnoneeabi"
if exist "%TOOLCHAIN_DIR%\" (
    set "GCC_EXEC_PREFIX=%TOOLCHAIN_DIR%\lib\gcc\"
    set "C_INCLUDE_PATH=%TOOLCHAIN_DIR%\arm-none-eabi\include"
    set "CPLUS_INCLUDE_PATH=%TOOLCHAIN_DIR%\arm-none-eabi\include;%TOOLCHAIN_DIR%\arm-none-eabi\include\c++\9.3.1;%TOOLCHAIN_DIR%\arm-none-eabi\include\c++\9.3.1\arm-none-eabi"
    set "LIBRARY_PATH=%TOOLCHAIN_DIR%\arm-none-eabi\lib;%TOOLCHAIN_DIR%\lib\gcc\arm-none-eabi\9.3.1"
)

:: Clean stale locks if any
if exist "%PLATFORMIO_CORE_DIR%\platforms.lock" del /f /q "%PLATFORMIO_CORE_DIR%\platforms.lock" >nul 2>&1
if exist "%PLATFORMIO_CORE_DIR%\packages.lock" del /f /q "%PLATFORMIO_CORE_DIR%\packages.lock" >nul 2>&1

if exist "%~dp0penv_win\Scripts\python.exe" (
    "%~dp0penv_win\Scripts\python.exe" -m platformio %*
) else if exist "%~dp0penv\Scripts\python.exe" (
    "%~dp0penv\Scripts\python.exe" -m platformio %*
) else if exist "%~dp0penv_win\Scripts\pio.exe" (
    "%~dp0penv_win\Scripts\pio.exe" %*
) else (
    pio %*
)
endlocal
