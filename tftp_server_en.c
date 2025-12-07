/*
 * TFTP Server with GUI Interface
 * Implementation of TFTP Protocol (RFC 1350)
 */

#define _WIN32_WINNT 0x0500
#define _WIN32_IE 0x0500

#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "tftp_protocol.h"

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

/* GUI Control IDs */
#define IDC_START_BTN      1001
#define IDC_STOP_BTN       1002
#define IDC_CLEAR_LOG_BTN  1003
#define IDC_LOG_LIST       1004
#define IDC_STATUS_TEXT    1005
#define IDC_PORT_EDIT      1006
#define IDC_FOLDER_BTN     1007
#define IDC_FOLDER_EDIT    1008

/* Global Variables */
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

/* Function Declarations */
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

/* Main Entry Point */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSEX wc = {0};
    MSG msg;
    
    InitializeCriticalSection(&g_csLog);
    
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
        MessageBox(NULL, "Window Registration Failed!", "Error", MB_ICONERROR);
        return 0;
    }
    
    g_hMainWnd = CreateWindowEx(
        WS_EX_CLIENTEDGE,
        "TFTPServerClass",
        "TFTP Server - HUST Network Lab",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        NULL, NULL, hInstance, NULL
    );
    
    if (g_hMainWnd == NULL) {
        MessageBox(NULL, "Window Creation Failed!", "Error", MB_ICONERROR);
        return 0;
    }
    
    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);
    
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    DeleteCriticalSection(&g_csLog);
    return msg.wParam;
}

/* Window Procedure */
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:
            CreateGUI(hwnd);
            break;
            
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_START_BTN: {
                    if (!g_bServerRunning) {
                        GetWindowText(g_hFolderEdit, g_szWorkDir, MAX_PATH);
                        CreateDirectory(g_szWorkDir, NULL);
                        
                        g_hServerThread = CreateThread(NULL, 0, ServerThread, NULL, 0, NULL);
                        if (g_hServerThread) {
                            EnableWindow(GetDlgItem(hwnd, IDC_START_BTN), FALSE);
                            EnableWindow(GetDlgItem(hwnd, IDC_STOP_BTN), TRUE);
                            AddLog("Server started successfully!");
                        } else {
                            AddLog("Failed to start server!");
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
                        AddLog("Server stopped");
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
                    bi.lpszTitle = "Select TFTP Working Directory";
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

/* Create GUI Interface */
void CreateGUI(HWND hwnd) {
    CreateWindow("STATIC", "Listen Port:", WS_VISIBLE | WS_CHILD,
        10, 15, 80, 20, hwnd, NULL, NULL, NULL);
    HWND hPortEdit = CreateWindow("EDIT", "69", 
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_NUMBER,
        100, 10, 80, 25, hwnd, (HMENU)IDC_PORT_EDIT, NULL, NULL);
    
    CreateWindow("STATIC", "Work Directory:", WS_VISIBLE | WS_CHILD,
        10, 45, 80, 20, hwnd, NULL, NULL, NULL);
    g_hFolderEdit = CreateWindow("EDIT", ".\\tftp_files",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        100, 40, 400, 25, hwnd, (HMENU)IDC_FOLDER_EDIT, NULL, NULL);
    CreateWindow("BUTTON", "Browse...",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        510, 40, 80, 25, hwnd, (HMENU)IDC_FOLDER_BTN, NULL, NULL);
    
    CreateWindow("BUTTON", "Start Server",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        10, 80, 120, 35, hwnd, (HMENU)IDC_START_BTN, NULL, NULL);
    HWND hStopBtn = CreateWindow("BUTTON", "Stop Server",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        140, 80, 120, 35, hwnd, (HMENU)IDC_STOP_BTN, NULL, NULL);
    EnableWindow(hStopBtn, FALSE);
    
    CreateWindow("BUTTON", "Clear Log",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        270, 80, 120, 35, hwnd, (HMENU)IDC_CLEAR_LOG_BTN, NULL, NULL);
    
    CreateWindow("STATIC", "Server Status:", WS_VISIBLE | WS_CHILD,
        10, 125, 100, 20, hwnd, NULL, NULL, NULL);
    g_hStatusText = CreateWindow("STATIC", "Stopped",
        WS_VISIBLE | WS_CHILD | SS_SUNKEN,
        120, 125, 200, 20, hwnd, (HMENU)IDC_STATUS_TEXT, NULL, NULL);
    
    CreateWindow("STATIC", "Server Log:", WS_VISIBLE | WS_CHILD,
        10, 155, 100, 20, hwnd, NULL, NULL, NULL);
    g_hLogList = CreateWindow("LISTBOX", NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT,
        10, 180, 760, 360, hwnd, (HMENU)IDC_LOG_LIST, NULL, NULL);
    
    HFONT hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Consolas");
    SendMessage(hPortEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(g_hFolderEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(g_hLogList, WM_SETFONT, (WPARAM)hFont, TRUE);
}

/* Add Log Entry */
void AddLog(const char* message) {
    EnterCriticalSection(&g_csLog);
    
    char timestamp[64];
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    sprintf(timestamp, "[%02d:%02d:%02d] ", t->tm_hour, t->tm_min, t->tm_sec);
    
    char fullMsg[1024];
    sprintf(fullMsg, "%s%s", timestamp, message);
    
    int index = SendMessage(g_hLogList, LB_ADDSTRING, 0, (LPARAM)fullMsg);
    SendMessage(g_hLogList, LB_SETTOPINDEX, index, 0);
    
    LogToFile(fullMsg);
    
    LeaveCriticalSection(&g_csLog);
}

/* Log to File */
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

/* Server Thread */
DWORD WINAPI ServerThread(LPVOID lpParam) {
    WSADATA wsaData;
    struct sockaddr_in serverAddr;
    char buffer[TFTP_PACKET_SIZE];
    
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        AddLog("Winsock initialization failed!");
        return 1;
    }
    
    g_serverSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_serverSocket == INVALID_SOCKET) {
        AddLog("Socket creation failed!");
        WSACleanup();
        return 1;
    }
    
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(TFTP_SERVER_PORT);
    
    if (bind(g_serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        char msg[256];
        sprintf(msg, "Bind port %d failed! Error: %d", TFTP_SERVER_PORT, WSAGetLastError());
        AddLog(msg);
        closesocket(g_serverSocket);
        WSACleanup();
        return 1;
    }
    
    SetWindowText(g_hStatusText, "Running");
    g_bServerRunning = TRUE;
    
    char logMsg[256];
    sprintf(logMsg, "TFTP Server listening on port %d", TFTP_SERVER_PORT);
    AddLog(logMsg);
    
    while (g_bServerRunning) {
        struct sockaddr_in clientAddr;
        int clientAddrLen = sizeof(clientAddr);
        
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
        
        unsigned short opcode = ntohs(*(unsigned short*)buffer);
        
        if (opcode == TFTP_OPCODE_RRQ || opcode == TFTP_OPCODE_WRQ) {
            TFTP_SESSION* session = (TFTP_SESSION*)malloc(sizeof(TFTP_SESSION));
            memset(session, 0, sizeof(TFTP_SESSION));
            
            session->client_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (session->client_sock == INVALID_SOCKET) {
                free(session);
                continue;
            }
            
            struct sockaddr_in localAddr;
            localAddr.sin_family = AF_INET;
            localAddr.sin_addr.s_addr = INADDR_ANY;
            localAddr.sin_port = 0;
            bind(session->client_sock, (struct sockaddr*)&localAddr, sizeof(localAddr));
            
            memcpy(&session->client_addr, &clientAddr, sizeof(clientAddr));
            session->tid = ntohs(clientAddr.sin_port);
            session->is_read = (opcode == TFTP_OPCODE_RRQ) ? 1 : 0;
            session->active = 1;
            
            char* ptr = buffer + 2;
            strcpy(session->filename, ptr);
            ptr += strlen(ptr) + 1;
            
            if (_stricmp(ptr, "netascii") == 0) {
                session->mode = MODE_NETASCII;
            } else {
                session->mode = MODE_OCTET;
            }
            
            sprintf(logMsg, "Received %s request: file=%s, mode=%s, client=%s:%d",
                    opcode == TFTP_OPCODE_RRQ ? "READ" : "WRITE",
                    session->filename, ptr,
                    inet_ntoa(clientAddr.sin_addr), ntohs(clientAddr.sin_port));
            AddLog(logMsg);
            
            session->thread_handle = CreateThread(NULL, 0, HandleClient, session, 0, NULL);
            if (session->thread_handle == NULL) {
                closesocket(session->client_sock);
                free(session);
                AddLog("Failed to create handler thread!");
            }
        }
    }
    
    SetWindowText(g_hStatusText, "Stopped");
    closesocket(g_serverSocket);
    g_serverSocket = INVALID_SOCKET;
    WSACleanup();
    
    return 0;
}

/* Handle Client Thread */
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

/* Handle Read Request (Download) */
void HandleRRQ(TFTP_SESSION* session) {
    char filepath[MAX_PATH];
    sprintf(filepath, "%s\\%s", g_szWorkDir, session->filename);
    
    FILE* file = fopen(filepath, session->mode == MODE_OCTET ? "rb" : "r");
    if (!file) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_FILE_NOT_FOUND, "File not found");
        
        char logMsg[512];
        sprintf(logMsg, "Download failed: File not found - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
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
        memset(&dataPacket, 0, sizeof(dataPacket));
        dataPacket.opcode = htons(TFTP_OPCODE_DATA);
        dataPacket.block_num = htons(blockNum);
        
        int bytesRead = fread(dataPacket.data, 1, TFTP_DATA_SIZE, file);
        int packetSize = 4 + bytesRead;
        
        if (sendto(session->client_sock, (char*)&dataPacket, packetSize, 0,
                   (struct sockaddr*)&session->client_addr,
                   sizeof(session->client_addr)) == SOCKET_ERROR) {
            sprintf(logMsg, "Failed to send data block #%d", blockNum);
            AddLog(logMsg);
            break;
        }
        
        totalSent += bytesRead;
        
        TFTP_ACK_PACKET ackPacket;
        struct sockaddr_in fromAddr;
        int fromLen = sizeof(fromAddr);
        
        DWORD timeout = TFTP_TIMEOUT;
        setsockopt(session->client_sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));
        
        int recvLen = recvfrom(session->client_sock, (char*)&ackPacket,
                               sizeof(ackPacket), 0,
                               (struct sockaddr*)&fromAddr, &fromLen);
        
        if (recvLen == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAETIMEDOUT) {
                retries++;
                sprintf(logMsg, "ACK timeout, retransmitting block #%d (attempt %d)", blockNum, retries);
                AddLog(logMsg);
                
                if (retries >= 5) {
                    AddLog("Too many retries, transfer aborted");
                    break;
                }
                
                fseek(file, (blockNum - 1) * TFTP_DATA_SIZE, SEEK_SET);
                continue;
            }
            break;
        }
        
        if (ntohs(ackPacket.opcode) == TFTP_OPCODE_ACK &&
            ntohs(ackPacket.block_num) == blockNum) {
            retries = 0;
            
            if (bytesRead < TFTP_DATA_SIZE) {
                char throughputStr[128];
                CalculateThroughput(startTime, fileSize, throughputStr, sizeof(throughputStr));
                
                sprintf(logMsg, "Download success: %s (size:%ld bytes, %s)",
                        session->filename, fileSize, throughputStr);
                AddLog(logMsg);
                break;
            }
            
            blockNum++;
        }
    }
    
    fclose(file);
}

/* Handle Write Request (Upload) */
void HandleWRQ(TFTP_SESSION* session) {
    char filepath[MAX_PATH];
    sprintf(filepath, "%s\\%s", g_szWorkDir, session->filename);
    
    struct stat st;
    if (stat(filepath, &st) == 0) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_FILE_EXISTS, "File already exists");
        
        char logMsg[512];
        sprintf(logMsg, "Upload failed: File already exists - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
    FILE* file = fopen(filepath, session->mode == MODE_OCTET ? "wb" : "w");
    if (!file) {
        SendError(session->client_sock, &session->client_addr,
                  TFTP_ERROR_ACCESS_VIOLATION, "Cannot create file");
        
        char logMsg[512];
        sprintf(logMsg, "Upload failed: Cannot create file - %s", session->filename);
        AddLog(logMsg);
        return;
    }
    
    DWORD startTime = GetTickCount();
    unsigned short expectedBlock = 1;
    TFTP_ACK_PACKET ackPacket;
    char logMsg[512];
    int totalReceived = 0;
    int retries = 0;
    
    ackPacket.opcode = htons(TFTP_OPCODE_ACK);
    ackPacket.block_num = htons(0);
    sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
           (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
    
    while (1) {
        TFTP_DATA_PACKET dataPacket;
        struct sockaddr_in fromAddr;
        int fromLen = sizeof(fromAddr);
        
        DWORD timeout = TFTP_TIMEOUT;
        setsockopt(session->client_sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));
        
        int recvLen = recvfrom(session->client_sock, (char*)&dataPacket,
                               sizeof(dataPacket), 0,
                               (struct sockaddr*)&fromAddr, &fromLen);
        
        if (recvLen == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAETIMEDOUT) {
                retries++;
                sprintf(logMsg, "Data timeout (attempt %d)", retries);
                AddLog(logMsg);
                
                if (retries >= 5) {
                    AddLog("Too many timeouts, transfer aborted");
                    break;
                }
                
                sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                       (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
                continue;
            }
            break;
        }
        
        unsigned short opcode = ntohs(dataPacket.opcode);
        unsigned short blockNum = ntohs(dataPacket.block_num);
        
        if (opcode != TFTP_OPCODE_DATA) {
            continue;
        }
        
        if (blockNum == expectedBlock) {
            int dataLen = recvLen - 4;
            fwrite(dataPacket.data, 1, dataLen, file);
            totalReceived += dataLen;
            
            ackPacket.opcode = htons(TFTP_OPCODE_ACK);
            ackPacket.block_num = htons(blockNum);
            sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                   (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
            
            retries = 0;
            
            if (dataLen < TFTP_DATA_SIZE) {
                char throughputStr[128];
                CalculateThroughput(startTime, totalReceived, throughputStr, sizeof(throughputStr));
                
                sprintf(logMsg, "Upload success: %s (size:%d bytes, %s)",
                        session->filename, totalReceived, throughputStr);
                AddLog(logMsg);
                break;
            }
            
            expectedBlock++;
        } else if (blockNum == expectedBlock - 1) {
            sendto(session->client_sock, (char*)&ackPacket, sizeof(ackPacket), 0,
                   (struct sockaddr*)&session->client_addr, sizeof(session->client_addr));
        }
    }
    
    fclose(file);
}

/* Send Error Packet */
void SendError(SOCKET sock, struct sockaddr_in* addr, int error_code, const char* msg) {
    TFTP_ERROR_PACKET errorPacket;
    errorPacket.opcode = htons(TFTP_OPCODE_ERROR);
    errorPacket.error_code = htons(error_code);
    strcpy(errorPacket.error_msg, msg);
    
    int packetSize = 4 + strlen(msg) + 1;
    sendto(sock, (char*)&errorPacket, packetSize, 0,
           (struct sockaddr*)addr, sizeof(*addr));
}

/* Calculate Throughput */
void CalculateThroughput(DWORD start_time, DWORD file_size, char* buffer, int buffer_size) {
    DWORD elapsed = GetTickCount() - start_time;
    if (elapsed == 0) elapsed = 1;
    
    double seconds = elapsed / 1000.0;
    double throughput = file_size / seconds;
    
    if (throughput > 1024 * 1024) {
        sprintf(buffer, "throughput: %.2f MB/s, time: %.2f sec",
                throughput / (1024 * 1024), seconds);
    } else if (throughput > 1024) {
        sprintf(buffer, "throughput: %.2f KB/s, time: %.2f sec",
                throughput / 1024, seconds);
    } else {
        sprintf(buffer, "throughput: %.2f B/s, time: %.2f sec",
                throughput, seconds);
    }
}

/* Get Mode String */
char* GetModeString(TFTP_MODE mode) {
    return (mode == MODE_NETASCII) ? "netascii" : "octet";
}
