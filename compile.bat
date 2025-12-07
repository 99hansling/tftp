@echo off
echo ========================================
echo TFTP服务器编译脚本
echo ========================================
echo.

REM 检查GCC编译器
where gcc >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    echo [OK] 检测到 GCC 编译器
    echo [*] 开始编译...
    gcc tftp_server.c -o tftp_server.exe -lws2_32 -lshell32 -mwindows
    if %ERRORLEVEL% EQU 0 (
        echo [OK] 编译成功！
        echo [OK] 可执行文件: tftp_server.exe
        echo.
        echo 按任意键运行程序...
        pause >nul
        start tftp_server.exe
    ) else (
        echo [ERROR] 编译失败！
        pause
    )
    goto end
)

REM 检查MSVC编译器
where cl >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    echo [OK] 检测到 MSVC 编译器
    echo [*] 开始编译...
    cl tftp_server.c /link ws2_32.lib shell32.lib user32.lib gdi32.lib /SUBSYSTEM:WINDOWS /OUT:tftp_server.exe
    if %ERRORLEVEL% EQU 0 (
        echo [OK] 编译成功！
        echo [OK] 可执行文件: tftp_server.exe
        del *.obj >nul 2>nul
        echo.
        echo 按任意键运行程序...
        pause >nul
        start tftp_server.exe
    ) else (
        echo [ERROR] 编译失败！
        pause
    )
    goto end
)

echo [ERROR] 未检测到编译器！
echo.
echo 请选择以下方式之一：
echo 1. 安装 MinGW
echo 2. 使用 Visual Studio 开发人员命令提示符
echo 3. 直接在 Visual Studio 中打开项目编译
echo.
pause

:end
