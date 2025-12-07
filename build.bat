@echo off
echo Compiling TFTP Server...
cl tftp_server_simple.c /utf-8 /Fe:tftp_server.exe ws2_32.lib /link /SUBSYSTEM:WINDOWS
if %ERRORLEVEL% EQU 0 (
    echo.
    echo Compilation successful!
    echo Running tftp_server.exe...
    echo.
    start tftp_server.exe
) else (
    echo.
    echo Compilation failed!
    pause
)
