/*
 * TFTP服务器 - 带GUI界面
 * 实现TFTP协议的完整功能：文件上传、下载、多线程、日志记录
 */

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "tftp_protocol.h"

#pragma comment(lib, "ws2_32.lib")

// GUI控件ID
#define IDC_START_BTN      1001
#define IDC_STOP_BTN       1002
#define IDC_CLEAR_LOG_BTN  1003
#define IDC_LOG_LIST       1004
#define IDC_STATUS_TEXT    1005
#define IDC_PORT_EDIT      1006
#define IDC_FOLDER_BTN     1007
#define IDC_FOLDER_EDIT    1008

// 全局变量
HWND g_hMainWnd = NULL;
HWND g_hLogList = NULL;
HWND g_hStatusText = NULL;
HWND g_hFolderEdit = NULL;
SOCKET g_serverSocket = INVALID_SOCKET;
HANDLE g_hServerThread = NULL;
BOOL g_bServerRunning = FALSE;
char g_szWorkDir[MAX_PATH] = ".\\tftp_files";
FILE* g_logFile = NULL;
CRITICAL_SECTION g_csLog;

// 函数声明
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void CreateGUI(HWND hwnd);
void AddLog(const char* message);
void LogToFile(const char* message);
DWORD WINAPI ServerThread(LPVOID lpParam);
DWORD WINAPI HandleClient(LPVOID lpParam);
void SendError(SOCKET sock, struct sockaddr_in* addr, int error_code, const char* msg);
void HandleRRQ(TFTP_SESSION* session);
void HandleWRQ(TFTP_SESSION* session);
char* GetModeString(TFTP_MODE mode);
void CalculateThroughput(DWORD start_time, DWORD file_size, char* buffer, int buffer_size);

// 主函数
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSEX wc = {0};
    MSG msg;
    
    // 初始化临界区
    InitializeCriticalSection(&g_csLog);
    
    // 注册窗口类
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = 0;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "TFTPServerClass";
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    
    if (!RegisterClassEx(&wc)) {
        MessageBox(NULL, "窗口注册失败！", "错误", MB_ICONERROR);
        return 0;
    }
    
    // 创建主窗口
    g_hMainWnd = CreateWindowEx(
        WS_EX_CLIENTEDGE,
        "TFTPServerClass",
        "TFTP服务器 - 华中科技大学网络实验",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        NULL, NULL, hInstance, NULL
    );
    
    if (g_hMainWnd == NULL) {
        MessageBox(NULL, "窗口创建失败！", "错误", MB_ICONERROR);
        return 0;
    }
    
    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);
    
    // 消息循环
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    DeleteCriticalSection(&g_csLog);
    return msg.wParam;
}

// 窗口过程
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:
            CreateGUI(hwnd);
            break;
            
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_START_BTN: {
                    if (!g_bServerRunning) {
                        // 创建工作目录
                        GetWindowText(g_hFolderEdit, g_szWorkDir, MAX_PATH);
                        CreateDirectory(g_szWorkDir, NULL);
                        
                        // 启动服务器
                        g_hServerThread = CreateThread(NULL, 0, ServerThread, NULL, 0, NULL);
                        if (g_hServerThread) {
                            EnableWindow(GetDlgItem(hwnd, IDC_START_BTN), FALSE);
                            EnableWindow(GetDlgItem(hwnd, IDC_STOP_BTN), TRUE);
                            AddLog("服务器启动成功！等待客户端连接...");
                        } else {
                            AddLog("服务器启动失败！");
                        }
                    }
                    break;
                }
                
                case IDC_STOP_BTN: {
                    if (g_bServerRunning) {
                        g_bServerRunning = FALSE;
                        if (g_serverSocket != INVALID_SOCKET) {
                            closesocket(g_serverSocket);
                            g_serverSocket = INVALID_SOCKET;
                        }
                        WaitForSingleObject(g_hServerThread, 2000);
                        CloseHandle(g_hServerThread);
                        g_hServerThread = NULL;
                        
                        EnableWindow(GetDlgItem(hwnd, IDC_START_BTN), TRUE);
                        EnableWindow(GetDlgItem(hwnd, IDC_STOP_BTN), FALSE);
                        AddLog("服务器已停止");
                    }
                    break;
                }
                
                case IDC_CLEAR_LOG_BTN:
                    SendMessage(g_hLogList, LB_RESETCONTENT, 0, 0);
                    break;
                    
                case IDC_FOLDER_BTN: {
                    char szPath[MAX_PATH];
                    BROWSEINFO bi = {0};
                    bi.hwndOwner = hwnd;
                    bi.lpszTitle = "选择TFTP工作目录";
                    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
                    
                    LPITEMIDLIST pidl = SHBrowseForFolder(&bi);
                    if (pidl) {
                        SHGetPathFromIDList(pidl, szPath);
                        SetWindowText(g_hFolderEdit, szPath);
                        CoTaskMemFree(pidl);
                    }
                    break;
                }
            }
            break;
            
        case WM_DESTROY:
            if (g_bServerRunning) {
                g_bServerRunning = FALSE;
                if (g_serverSocket != INVALID_SOCKET) {
                    closesocket(g_serverSocket);
                }
            }
            if (g_logFile) {
                fclose(g_logFile);
            }
            WSACleanup();
            PostQuitMessage(0);
            break;
            
        default:
            return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// 创建GUI界面
void CreateGUI(HWND hwnd) {
    // 端口标签和编辑框
    CreateWindow("STATIC", "监听端口:", WS_VISIBLE | WS_CHILD,
        10, 15, 80, 20, hwnd, NULL, NULL, NULL);
    HWND hPortEdit = CreateWindow("EDIT", "69", 
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_NUMBER,
        100, 10, 80, 25, hwnd, (HMENU)IDC_PORT_EDIT, NULL, NULL);
    
    // 工作目录
    CreateWindow("STATIC", "工作目录:", WS_VISIBLE | WS_CHILD,
        10, 45, 80, 20, hwnd, NULL, NULL, NULL);
    g_hFolderEdit = CreateWindow("EDIT", ".\\tftp_files",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        100, 40, 400, 25, hwnd, (HMENU)IDC_FOLDER_EDIT, NULL, NULL);
    CreateWindow("BUTTON", "浏览...",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        510, 40, 80, 25, hwnd, (HMENU)IDC_FOLDER_BTN, NULL, NULL);
    
    // 控制按钮
    CreateWindow("BUTTON", "启动服务器",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        10, 80, 120, 35, hwnd, (HMENU)IDC_START_BTN, NULL, NULL);
    HWND hStopBtn = CreateWindow("BUTTON", "停止服务器",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        140, 80, 120, 35, hwnd, (HMENU)IDC_STOP_BTN, NULL, NULL);
    EnableWindow(hStopBtn, FALSE);
    
    CreateWindow("BUTTON", "清空日志",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        270, 80, 120, 35, hwnd, (HMENU)IDC_CLEAR_LOG_BTN, NULL, NULL);
    
    // 状态文本
    CreateWindow("STATIC", "服务器状态:", WS_VISIBLE | WS_CHILD,
        10, 125, 100, 20, hwnd, NULL, NULL, NULL);
    g_hStatusText = CreateWindow("STATIC", "未启动",
        WS_VISIBLE | WS_CHILD | SS_SUNKEN,
        120, 125, 200, 20, hwnd, (HMENU)IDC_STATUS_TEXT, NULL, NULL);
    
    // 日志列表框
    CreateWindow("STATIC", "运行日志:", WS_VISIBLE | WS_CHILD,
        10, 155, 100, 20, hwnd, NULL, NULL, NULL);
    g_hLogList = CreateWindow("LISTBOX", NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT,
        10, 180, 760, 360, hwnd, (HMENU)IDC_LOG_LIST, NULL, NULL);
    
    // 设置字体
    HFONT hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Microsoft YaHei");
    SendMessage(hPortEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(g_hFolderEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(g_hLogList, WM_SETFONT, (WPARAM)hFont, TRUE);
}

// 添加日志
void AddLog(const char* message) {
    EnterCriticalSection(&g_csLog);
    
    // 添加时间戳
    char timestamp[64];
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    sprintf(timestamp, "[%02d:%02d:%02d] ", t->tm_hour, t->tm_min, t->tm_sec);
    
    char fullMsg[1024];
    sprintf(fullMsg, "%s%s", timestamp, message);
    
    // 添加到列表框
    int index = SendMessage(g_hLogList, LB_ADDSTRING, 0, (LPARAM)fullMsg);
    SendMessage(g_hLogList, LB_SETTOPINDEX, index, 0);
    
    // 记录到文件
    LogToFile(fullMsg);
    
    LeaveCriticalSection(&g_csLog);
}

// 记录到文件
void LogToFile(const char* message) {
    if (!g_logFile) {
        char logPath[MAX_PATH];
        sprintf(logPath, "%s\\tftp_server.log", g_szWorkDir);
        g_logFile = fopen(logPath, "a");
    }
    
    if (g_logFile) {
        fprintf(g_logFile, "%s\n", message);
        fflush(g_logFile);
    }
}

// 服务器线程
DWORD WINAPI ServerThread(LPVOID lpParam) {
    WSADATA wsaData;
    struct sockaddr_in serverAddr;
    char buffer[TFTP_PACKET_SIZE];
    
    // 初始化Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        AddLog("Winsock初始化失败！");
        return 1;
    }
    
    // 创建UDP套接字
    g_serverSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_serverSocket == INVALID_SOCKET) {
        AddLog("套接字创建失败！");
        WSACleanup();
        return 1;
    }
    
    // 绑定到端口69
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(TFTP_SERVER_PORT);
    
    if (bind(g_serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        char msg[256];
        sprintf(msg, "绑定端口%d失败！错误码: %d", TFTP_SERVER_PORT, WSAGetLastError());
        AddLog(msg);
        closesocket(g_serverSocket);
        WSACleanup();
        return 1;
    }
    
    SetWindowText(g_hStatusText, "运行中");
    g_bServerRunning = TRUE;
    
    char logMsg[256];
    sprintf(logMsg, "TFTP服务器在端口 %d 上监听", TFTP_SERVER_PORT);
    AddLog(logMsg);
    
    // 主循环 - 接收请求
    while (g_bServerRunning) {
        struct sockaddr_in clientAddr;
        int clientAddrLen = sizeof(clientAddr);
        
        // 设置超时
        fd_set readfds;
        struct timeval tv;
        FD_ZERO(&readfds);
        FD_SET(g_serverSocket, &readfds);
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        
        int ret = select(0, &readfds, NULL, NULL, &tv);
        if (ret == SOCKET_ERROR || ret == 0) {
            continue;
        }
        
        memset(buffer, 0, sizeof(buffer));
        int recvLen = recvfrom(g_serverSocket, buffer, sizeof(buffer), 0,
                               (struct sockaddr*)&clientAddr, &clientAddrLen);
        
        if (recvLen == SOCKET_ERROR) {
            continue;
        }
        
        // 解析操作码
        unsigned short opcode = ntohs(*(unsigned short*)buffer);
        
        if (opcode == TFTP_OPCODE_RRQ || opcode == TFTP_OPCODE_WRQ) {
            // 创建新会话
            TFTP_SESSION* session = (TFTP_SESSION*)malloc(sizeof(TFTP_SESSION));
            memset(session, 0, sizeof(TFTP_SESSION));
            
            // 创建新的套接字用于此会话
            session->client_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (session->client_sock == INVALID_SOCKET) {
                free(session);
                continue;
            }
            
            // 绑定到任意端口（作为TID）
            struct sockaddr_in localAddr;
            localAddr.sin_family = AF_INET;
            localAddr.sin_addr.s_addr = INADDR_ANY;
            localAddr.sin_port = 0;  // 自动分配端口
            bind(session->client_sock, (struct sockaddr*)&localAddr, sizeof(localAddr));
            
            // 保存客户端信息
            memcpy(&session->client_addr, &clientAddr, sizeof(clientAddr));
            session->tid = ntohs(clientAddr.sin_port);
            session->is_read = (opcode == TFTP_OPCODE_RRQ) ? 1 : 0;
            session->active = 1;
            
            // 解析文件名和模式
            char* ptr = buffer + 2;
            strcpy(session->filename, ptr);
            ptr += strlen(ptr) + 1;
            
            if (_stricmp(ptr, "netascii") == 0) {
                session->mode = MODE_NETASCII;
            } else {
                session->mode = MODE_OCTET;
            }
            
            // 记录日志
            sprintf(logMsg, "收到%s请求: 文件=%s, 模式=%s, 客户端=%s:%d",
                    opcode == TFTP_OPCODE_RRQ ? "下载" : "上传",
                    session->filename, ptr,
                    inet_ntoa(clientAddr.sin_addr), ntohs(clientAddr.sin_port));
            AddLog(logMsg);
            
            // 创建线程处理会话
            session->thread_handle = CreateThread(NULL, 0, HandleClient, session, 0, NULL);
            if (session->thread_handle == NULL) {
                closesocket(session->client_sock);
                free(session);
                AddLog("创建处理线程失败！");
            }
        }
    }
    
    SetWindowText(g_hStatusText, "已停止");
    closesocket(g_serverSocket);
    g_serverSocket = INVALID_SOCKET;
    WSACleanup();
    
    return 0;
}

// 处理客户端请求的线程
DWORD WINAPI HandleClient(LPVOID lpParam) {
    TFTP_SESSION* session = (TFTP_SESSION*)lpParam;
    
    if (session->is_read) {
        HandleRRQ(session);
    } else {
        HandleWRQ(session);
    }
    
    closesocket(session->client_sock);
    if (session->thread_handle) {
        CloseHandle(session->thread_handle);
    }
    free(session);
    
    return 0;
}

// 处理读请求（下载）
void HandleRRQ(TFTP_SESSION* session) {
    char filepath[MAX_PATH];
    sprintf(filepath, "%s\\%s", g_szWorkDir, session->filename);
    
    FILE* file = fopen(filepath, session->mode == MODE_OCTET ? "rb" : "r");
    if (!file) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_FILE_NOT_FOUND, "File not found");
        
        char logMsg[512];
        sprintf(logMsg, "下载失败: 文件不存在 - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
    // 获取文件大小
    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    DWORD startTime = GetTickCount();
    unsigned short blockNum = 1;
    TFTP_DATA_PACKET dataPacket;
    char logMsg[512];
    int totalSent = 0;
    int retries = 0;
    
    while (1) {
        // 读取数据块
        memset(&dataPacket, 0, sizeof(dataPacket));
        dataPacket.opcode = htons(TFTP_OPCODE_DATA);
        dataPacket.block_num = htons(blockNum);
        
        int bytesRead = fread(dataPacket.data, 1, TFTP_DATA_SIZE, file);
        int packetSize = 4 + bytesRead;
        
        // 发送数据包
        if (sendto(session->client_sock, (char*)&dataPacket, packetSize, 0,
                   (struct sockaddr*)&session->client_addr,
                   sizeof(session->client_addr)) == SOCKET_ERROR) {
            sprintf(logMsg, "发送数据块 #%d 失败", blockNum);
            AddLog(logMsg);
            break;
        }
        
        totalSent += bytesRead;
        
        // 等待ACK
        TFTP_ACK_PACKET ackPacket;
        struct sockaddr_in fromAddr;
        int fromLen = sizeof(fromAddr);
        
        // 设置超时
        DWORD timeout = TFTP_TIMEOUT;
        setsockopt(session->client_sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));
        
        int recvLen = recvfrom(session->client_sock, (char*)&ackPacket,
                               sizeof(ackPacket), 0,
                               (struct sockaddr*)&fromAddr, &fromLen);
        
        if (recvLen == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAETIMEDOUT) {
                retries++;
                sprintf(logMsg, "等待ACK超时，重传数据块 #%d (第%d次)", blockNum, retries);
                AddLog(logMsg);
                
                if (retries >= 5) {
                    AddLog("重传次数过多，传输终止");
                    break;
                }
                
                // 重新定位文件指针
                fseek(file, (blockNum - 1) * TFTP_DATA_SIZE, SEEK_SET);
                continue;
            }
            break;
        }
        
        // 验证ACK
        if (ntohs(ackPacket.opcode) == TFTP_OPCODE_ACK &&
            ntohs(ackPacket.block_num) == blockNum) {
            retries = 0;
            
            // 如果是最后一个包，退出
            if (bytesRead < TFTP_DATA_SIZE) {
                // 计算吞吐量
                char throughputStr[128];
                CalculateThroughput(startTime, fileSize, throughputStr, sizeof(throughputStr));
                
                sprintf(logMsg, "下载成功: %s (大小:%ld字节, %s)",
                        session->filename, fileSize, throughputStr);
                AddLog(logMsg);
                break;
            }
            
            blockNum++;
        }
    }
    
    fclose(file);
}

// 处理写请求（上传）
void HandleWRQ(TFTP_SESSION* session) {
    char filepath[MAX_PATH];
    sprintf(filepath, "%s\\%s", g_szWorkDir, session->filename);
    
    // 检查文件是否已存在
    struct stat st;
    if (stat(filepath, &st) == 0) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_FILE_EXISTS, "File already exists");
        
        char logMsg[512];
        sprintf(logMsg, "上传失败: 文件已存在 - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
    FILE* file = fopen(filepath, session->mode == MODE_OCTET ? "wb" : "w");
    if (!file) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_ACCESS_VIOLATION, "Cannot create file");
        
        char logMsg[512];
        sprintf(logMsg, "上传失败: 无法创建文件 - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
    DWORD startTime = GetTickCount();
    unsigned short expectedBlock = 1;
    TFTP_ACK_PACKET ackPacket;
    char logMsg[512];
    int totalReceived = 0;
    int retries = 0;
    
    // 发送初始ACK（block 0）
    ackPacket.opcode = htons(TFTP_OPCODE_ACK);
    ackPacket.block_num = htons(0);
    sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
           (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
    
    while (1) {
        // 接收数据包
        TFTP_DATA_PACKET dataPacket;
        struct sockaddr_in fromAddr;
        int fromLen = sizeof(fromAddr);
        
        // 设置超时
        DWORD timeout = TFTP_TIMEOUT;
        setsockopt(session->client_sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));
        
        int recvLen = recvfrom(session->client_sock, (char*)&dataPacket,
                               sizeof(dataPacket), 0,
                               (struct sockaddr*)&fromAddr, &fromLen);
        
        if (recvLen == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAETIMEDOUT) {
                retries++;
                sprintf(logMsg, "等待数据超时 (第%d次)", retries);
                AddLog(logMsg);
                
                if (retries >= 5) {
                    AddLog("超时次数过多，传输终止");
                    break;
                }
                
                // 重发ACK
                sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                       (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
                continue;
            }
            break;
        }
        
        // 验证数据包
        unsigned short opcode = ntohs(dataPacket.opcode);
        unsigned short blockNum = ntohs(dataPacket.block_num);
        
        if (opcode != TFTP_OPCODE_DATA) {
            continue;
        }
        
        if (blockNum == expectedBlock) {
            // 写入数据
            int dataLen = recvLen - 4;
            fwrite(dataPacket.data, 1, dataLen, file);
            totalReceived += dataLen;
            
            // 发送ACK
            ackPacket.opcode = htons(TFTP_OPCODE_ACK);
            ackPacket.block_num = htons(blockNum);
            sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                   (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
            
            retries = 0;
            
            // 如果是最后一个包
            if (dataLen < TFTP_DATA_SIZE) {
                // 计算吞吐量
                char throughputStr[128];
                CalculateThroughput(startTime, totalReceived, throughputStr, sizeof(throughputStr));
                
                sprintf(logMsg, "上传成功: %s (大小:%d字节, %s)",
                        session->filename, totalReceived, throughputStr);
                AddLog(logMsg);
                break;
            }
            
            expectedBlock++;
        } else if (blockNum == expectedBlock - 1) {
            // 重复的包，重发ACK
            sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                   (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
        }
    }
    
    fclose(file);
}

// 发送错误包
void SendError(SOCKET sock, struct sockaddr_in* addr, int error_code, const char* msg) {
    TFTP_ERROR_PACKET errorPacket;
    errorPacket.opcode = htons(TFTP_OPCODE_ERROR);
    errorPacket.error_code = htons(error_code);
    strcpy(errorPacket.error_msg, msg);
    
    int packetSize = 4 + strlen(msg) + 1;
    sendto(sock, (char*)&errorPacket, packetSize, 0,
           (struct sockaddr*)addr, sizeof(*addr));
}

// 计算吞吐量
void CalculateThroughput(DWORD start_time, DWORD file_size, char* buffer, int buffer_size) {
    DWORD elapsed = GetTickCount() - start_time;
    if (elapsed == 0) elapsed = 1;
    
    double seconds = elapsed / 1000.0;
    double throughput = file_size / seconds;
    
    if (throughput > 1024 * 1024) {
        sprintf(buffer, "吞吐量: %.2f MB/s, 用时: %.2f秒",
                throughput / (1024 * 1024), seconds);
    } else if (throughput > 1024) {
        sprintf(buffer, "吞吐量: %.2f KB/s, 用时: %.2f秒",
                throughput / 1024, seconds);
    } else {
        sprintf(buffer, "吞吐量: %.2f B/s, 用时: %.2f秒",
                throughput, seconds);
    }
}

// 获取模式字符串
char* GetModeString(TFTP_MODE mode) {
    return (mode == MODE_NETASCII) ? "netascii" : "octet";
}
