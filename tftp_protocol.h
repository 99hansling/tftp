#ifndef TFTP_PROTOCOL_H
#define TFTP_PROTOCOL_H

#include <winsock2.h>
#include <windows.h>

/* TFTP Protocol Definitions */
#define TFTP_SERVER_PORT 69
#define TFTP_DATA_SIZE 512
#define TFTP_PACKET_SIZE 516
#define TFTP_TIMEOUT 5000

/* TFTP Opcodes */
#define TFTP_OPCODE_RRQ   1
#define TFTP_OPCODE_WRQ   2
#define TFTP_OPCODE_DATA  3
#define TFTP_OPCODE_ACK   4
#define TFTP_OPCODE_ERROR 5

/* TFTP Error Codes */
#define TFTP_ERROR_NOT_DEFINED    0
#define TFTP_ERROR_FILE_NOT_FOUND 1
#define TFTP_ERROR_ACCESS_VIOLATION 2
#define TFTP_ERROR_DISK_FULL      3
#define TFTP_ERROR_ILLEGAL_OPERATION 4
#define TFTP_ERROR_UNKNOWN_TID    5
#define TFTP_ERROR_FILE_EXISTS    6
#define TFTP_ERROR_NO_SUCH_USER   7

/* TFTP Packet Structures */
#pragma pack(push, 1)

typedef struct {
    unsigned short opcode;
    char filename_and_mode[514];
} TFTP_RQ_PACKET;

typedef struct {
    unsigned short opcode;
    unsigned short block_num;
    char data[TFTP_DATA_SIZE];
} TFTP_DATA_PACKET;

typedef struct {
    unsigned short opcode;
    unsigned short block_num;
} TFTP_ACK_PACKET;

typedef struct {
    unsigned short opcode;
    unsigned short error_code;
    char error_msg[512];
} TFTP_ERROR_PACKET;

#pragma pack(pop)

/* Transfer Modes */
typedef enum {
    MODE_NETASCII,
    MODE_OCTET
} TFTP_MODE;

/* Session Structure */
typedef struct {
    SOCKET client_sock;
    struct sockaddr_in client_addr;
    char filename[256];
    TFTP_MODE mode;
    int is_read;
    unsigned short tid;
    HANDLE thread_handle;
    int active;
} TFTP_SESSION;

/* Error Messages */
static const char* tftp_error_messages[] = {
    "Not defined",
    "File not found",
    "Access violation",
    "Disk full or allocation exceeded",
    "Illegal TFTP operation",
    "Unknown transfer ID",
    "File already exists",
    "No such user"
};

#endif
