# TFTP服务器 - 快速入门指南

## 🚀 5分钟快速开始

### 第一步：编译程序

**方法A：使用编译脚本（最简单）**
```cmd
双击运行 compile.bat
```

**方法B：使用Visual Studio**
1. 打开 Visual Studio
2. 文件 → 新建 → 项目 → Win32项目
3. 添加 tftp_server.c 和 tftp_protocol.h
4. 项目属性 → 链接器 → 输入 → 附加依赖项：`ws2_32.lib shell32.lib`
5. 按 F7 编译，按 F5 运行

**方法C：命令行（需要MinGW）**
```cmd
gcc tftp_server.c -o tftp_server.exe -lws2_32 -lshell32 -mwindows
```

### 第二步：准备测试文件

在程序所在目录创建 `tftp_files` 文件夹：
```cmd
mkdir tftp_files
cd tftp_files
echo Hello TFTP! > test.txt
cd ..
```

### 第三步：启动服务器

1. 双击运行 `tftp_server.exe`
2. 点击 **"启动服务器"** 按钮
3. 看到 "服务器启动成功！" 即可

### 第四步：测试下载

打开命令提示符（cmd），执行：
```cmd
tftp -i 127.0.0.1 GET test.txt downloaded.txt
```

检查是否生成了 `downloaded.txt` 文件。

### 第五步：测试上传

创建一个测试文件：
```cmd
echo Upload Test > upload.txt
tftp -i 127.0.0.1 PUT upload.txt
```

检查 `tftp_files` 目录下是否有 `upload.txt` 文件。

---

## 📋 测试检查清单

- [ ] 编译成功无错误
- [ ] GUI界面正常显示
- [ ] 服务器能成功启动
- [ ] 文件下载功能正常
- [ ] 文件上传功能正常
- [ ] 日志正确记录
- [ ] 吞吐量正常显示
- [ ] 错误处理正常（文件不存在、文件已存在等）
- [ ] 超时重传机制正常
- [ ] 多客户端并发测试通过

---

## 🎯 常用命令速查

### Windows TFTP客户端命令

```cmd
# 下载文件（二进制模式）
tftp -i 127.0.0.1 GET server_file.txt local_file.txt

# 下载文件（文本模式）
tftp 127.0.0.1 GET server_file.txt local_file.txt

# 上传文件（二进制模式）
tftp -i 127.0.0.1 PUT local_file.txt server_file.txt

# 上传文件（文本模式）
tftp 127.0.0.1 PUT local_file.txt server_file.txt

# 连接到其他服务器
tftp -i 192.168.1.100 GET file.txt
```

### 启用Windows TFTP客户端

```cmd
# 以管理员身份运行
dism /online /Enable-Feature /FeatureName:TFTP
```

---

## 🐛 常见问题快速解决

### 问题1：编译时找不到 winsock2.h

**解决**：确保使用的是Windows平台编译器，MinGW需要正确安装。

### 问题2：运行时提示"绑定端口69失败"

**解决**：
1. 以管理员身份运行程序
2. 或修改端口为 6969（大于1024的端口不需要管理员权限）

### 问题3：TFTP客户端提示"无法连接"

**解决**：
1. 检查防火墙设置
2. 确认服务器已启动
3. 尝试使用 127.0.0.1 而不是 localhost

### 问题4：传输速度很慢

**解决**：
1. 检查网络连接
2. 关闭杀毒软件实时保护（测试时）
3. 使用本地回环测试（127.0.0.1）

---

## 💡 快速测试脚本

### 创建测试文件（test_files.bat）

```batch
@echo off
mkdir tftp_files 2>nul
cd tftp_files

echo Creating test files...
echo Hello World! > small.txt
echo This is a medium size file. > medium.txt

REM 创建大文件
for /L %%i in (1,1,100) do (
    echo Line %%i: This is a test line with some data >> large.txt
)

echo Test files created successfully!
cd ..
pause
```

### 批量下载测试（test_download.bat）

```batch
@echo off
echo Testing TFTP Downloads...

tftp -i 127.0.0.1 GET small.txt
if exist small.txt (
    echo [PASS] small.txt downloaded
) else (
    echo [FAIL] small.txt download failed
)

tftp -i 127.0.0.1 GET medium.txt
if exist medium.txt (
    echo [PASS] medium.txt downloaded
) else (
    echo [FAIL] medium.txt download failed
)

tftp -i 127.0.0.1 GET large.txt
if exist large.txt (
    echo [PASS] large.txt downloaded
) else (
    echo [FAIL] large.txt download failed
)

echo.
echo Test completed!
pause
```

### 批量上传测试（test_upload.bat）

```batch
@echo off
echo Testing TFTP Uploads...

echo Test Upload 1 > upload1.txt
tftp -i 127.0.0.1 PUT upload1.txt
echo [DONE] upload1.txt

echo Test Upload 2 > upload2.txt
tftp -i 127.0.0.1 PUT upload2.txt
echo [DONE] upload2.txt

echo Test Upload 3 > upload3.txt
tftp -i 127.0.0.1 PUT upload3.txt
echo [DONE] upload3.txt

echo.
echo Test completed!
pause
```

---

## 📸 界面预览

```
┌──────────────────────────────────────────────────────┐
│  TFTP服务器 - 华中科技大学网络实验                    │
├──────────────────────────────────────────────────────┤
│                                                      │
│  监听端口: [69          ]                            │
│                                                      │
│  工作目录: [.\tftp_files              ] [浏览...]   │
│                                                      │
│  ┌────────────┐ ┌────────────┐ ┌────────────┐      │
│  │ 启动服务器  │ │ 停止服务器  │ │  清空日志   │      │
│  └────────────┘ └────────────┘ └────────────┘      │
│                                                      │
│  服务器状态: [运行中                    ]            │
│                                                      │
│  运行日志:                                           │
│  ┌────────────────────────────────────────────┐    │
│  │ [10:30:00] 服务器启动成功！               │    │
│  │ [10:30:05] 收到下载请求: test.txt        │    │
│  │            客户端=127.0.0.1:49152          │    │
│  │ [10:30:06] 下载成功: test.txt             │    │
│  │            (1024字节, 128.00 KB/s)         │    │
│  │ [10:30:10] 收到上传请求: upload.txt       │    │
│  │ [10:30:11] 上传成功: upload.txt           │    │
│  │            (2048字节, 256.00 KB/s)         │    │
│  └────────────────────────────────────────────┘    │
└──────────────────────────────────────────────────────┘
```

---

## 🎓 实验报告模板

### 一、实验目的
1. 掌握TFTP协议原理
2. 学习Socket编程
3. 理解UDP通信机制
4. 掌握多线程编程

### 二、实验环境
- 操作系统：Windows 10/11
- 开发工具：Visual Studio 2017
- 编程语言：C语言
- 网络协议：UDP/TFTP

### 三、设计思路
1. **协议实现**：严格按照RFC 1350标准
2. **架构设计**：主线程监听 + 工作线程处理
3. **GUI设计**：Windows API原生界面
4. **功能模块**：
   - 请求处理模块
   - 文件传输模块
   - 错误处理模块
   - 日志记录模块

### 四、流程图
（绘制主要流程图）

### 五、核心代码
（展示关键函数实现）

### 六、测试结果
（截图展示各项功能测试）

### 七、总结
（实验收获和改进方向）

---

## 📞 获取帮助

如果遇到问题：
1. 查看详细的 README.md 文档
2. 检查日志文件 `tftp_files\tftp_server.log`
3. 使用 Wireshark 抓包分析网络通信
4. 参考 TFTP RFC 1350 标准文档

---

**祝实验顺利！** 🎉
