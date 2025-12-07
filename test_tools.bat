@echo off
chcp 65001 >nul
REM ====================================
REM TFTP服务器测试工具集
REM ====================================

:menu
cls
echo ╔════════════════════════════════════════╗
echo ║     TFTP 服务器测试工具集              ║
echo ╚════════════════════════════════════════╝
echo.
echo  [1] 创建测试文件
echo  [2] 测试文件下载
echo  [3] 测试文件上传
echo  [4] 批量下载测试
echo  [5] 批量上传测试
echo  [6] 性能测试（大文件）
echo  [7] 错误处理测试
echo  [8] 并发测试
echo  [9] 清理测试文件
echo  [0] 退出
echo.
set /p choice=请选择 (0-9): 

if "%choice%"=="1" goto create_files
if "%choice%"=="2" goto test_download
if "%choice%"=="3" goto test_upload
if "%choice%"=="4" goto batch_download
if "%choice%"=="5" goto batch_upload
if "%choice%"=="6" goto performance_test
if "%choice%"=="7" goto error_test
if "%choice%"=="8" goto concurrent_test
if "%choice%"=="9" goto cleanup
if "%choice%"=="0" exit
goto menu

:create_files
echo.
echo [*] 创建测试文件...
mkdir tftp_files 2>nul

REM 小文件
echo Hello TFTP Server! > tftp_files\small.txt
echo This is a small test file. >> tftp_files\small.txt

REM 中等文件
echo Medium size test file > tftp_files\medium.txt
for /L %%i in (1,1,50) do (
    echo Line %%i: Testing TFTP protocol implementation... >> tftp_files\medium.txt
)

REM 大文件
echo Large size test file > tftp_files\large.txt
for /L %%i in (1,1,200) do (
    echo Line %%i: This is a large test file for performance testing. The TFTP protocol is working well! >> tftp_files\large.txt
)

REM 二进制测试文件
echo Binary test data > tftp_files\binary.dat

echo [√] 测试文件创建完成！
echo     - small.txt (小文件)
echo     - medium.txt (中等文件)
echo     - large.txt (大文件)
echo     - binary.dat (二进制文件)
pause
goto menu

:test_download
echo.
echo [*] 测试单个文件下载...
echo 下载 small.txt...
tftp -i 127.0.0.1 GET small.txt downloaded_small.txt
if exist downloaded_small.txt (
    echo [√] 下载成功！
    type downloaded_small.txt
    echo.
) else (
    echo [×] 下载失败！
)
pause
goto menu

:test_upload
echo.
echo [*] 测试单个文件上传...
echo 准备上传文件...
echo This is an upload test! > upload_test.txt
echo Upload test data line 2 >> upload_test.txt

echo 上传 upload_test.txt...
tftp -i 127.0.0.1 PUT upload_test.txt

echo 检查上传结果...
if exist tftp_files\upload_test.txt (
    echo [√] 上传成功！
) else (
    echo [×] 上传失败！
)
pause
goto menu

:batch_download
echo.
echo [*] 批量下载测试...
set /a success=0
set /a failed=0

for %%f in (small.txt medium.txt large.txt binary.dat) do (
    echo 下载: %%f
    tftp -i 127.0.0.1 GET %%f dl_%%f
    if exist dl_%%f (
        set /a success+=1
        echo [√] %%f 下载成功
    ) else (
        set /a failed+=1
        echo [×] %%f 下载失败
    )
)

echo.
echo ================================
echo 测试结果: 成功 %success% 个, 失败 %failed% 个
echo ================================
pause
goto menu

:batch_upload
echo.
echo [*] 批量上传测试...

REM 创建多个测试文件
for /L %%i in (1,1,5) do (
    echo Upload test file %%i > upload_%%i.txt
    echo Testing batch upload... >> upload_%%i.txt
)

echo 开始上传...
set /a count=0
for /L %%i in (1,1,5) do (
    tftp -i 127.0.0.1 PUT upload_%%i.txt
    set /a count+=1
    echo [%%i/5] upload_%%i.txt 上传完成
)

echo.
echo [√] 批量上传完成！共上传 %count% 个文件
pause
goto menu

:performance_test
echo.
echo [*] 性能测试（大文件传输）...
echo 创建测试文件（约1MB）...

REM 创建大文件
echo Performance test file > perf_test.dat
for /L %%i in (1,1,1000) do (
    echo %%i: This is a performance test line with some random data for testing TFTP throughput... >> perf_test.dat
)

echo 测试上传速度...
echo 开始时间: %time%
tftp -i 127.0.0.1 PUT perf_test.dat
echo 结束时间: %time%

echo.
echo 测试下载速度...
echo 开始时间: %time%
tftp -i 127.0.0.1 GET perf_test.dat downloaded_perf_test.dat
echo 结束时间: %time%

echo.
echo [√] 性能测试完成！查看服务器日志了解详细吞吐量
pause
goto menu

:error_test
echo.
echo [*] 错误处理测试...

echo.
echo [测试1] 下载不存在的文件...
tftp -i 127.0.0.1 GET nonexistent_file.txt
echo 预期: 文件不存在错误

echo.
echo [测试2] 上传已存在的文件...
echo Test > existing_file.txt
tftp -i 127.0.0.1 PUT existing_file.txt
echo 第一次上传（应成功）
timeout /t 2 >nul
tftp -i 127.0.0.1 PUT existing_file.txt
echo 第二次上传（应失败 - 文件已存在）

echo.
echo [√] 错误处理测试完成！查看服务器日志了解详情
pause
goto menu

:concurrent_test
echo.
echo [*] 并发测试...
echo 启动3个并发下载...

start /B tftp -i 127.0.0.1 GET small.txt concurrent1.txt
start /B tftp -i 127.0.0.1 GET medium.txt concurrent2.txt
start /B tftp -i 127.0.0.1 GET large.txt concurrent3.txt

echo 等待所有任务完成...
timeout /t 5 >nul

set /a success=0
if exist concurrent1.txt set /a success+=1
if exist concurrent2.txt set /a success+=1
if exist concurrent3.txt set /a success+=1

echo.
echo [√] 并发测试完成！成功: %success%/3
echo 查看服务器日志了解并发处理情况
pause
goto menu

:cleanup
echo.
echo [*] 清理测试文件...
del /Q upload_*.txt 2>nul
del /Q dl_*.txt 2>nul
del /Q downloaded_*.txt 2>nul
del /Q concurrent*.txt 2>nul
del /Q perf_test.dat 2>nul
del /Q existing_file.txt 2>nul

echo [√] 清理完成！
pause
goto menu
