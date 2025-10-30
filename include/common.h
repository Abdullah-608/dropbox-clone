#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <time.h>

// Configuration constants
#define MAX_CLIENTS 100
#define MAX_WORKERS 10
#define MAX_USERNAME 64
#define MAX_PASSWORD 64
#define MAX_FILENAME 256
#define MAX_PATH 512
#define BUFFER_SIZE 4096
#define SERVER_PORT 8888
#define SERVER_DATA_DIR "server_data"
#define USERS_DIR "server_data/users"

// Protocol commands
#define CMD_AUTH "AUTH"
#define CMD_UPLOAD "UPLOAD"
#define CMD_DOWNLOAD "DOWNLOAD"
#define CMD_LIST "LIST"
#define CMD_DELETE "DELETE"
#define CMD_QUIT "QUIT"

// Response codes
#define RESP_OK "OK"
#define RESP_ERROR "ERROR"
#define RESP_AUTH_OK "AUTH_OK"
#define RESP_AUTH_FAIL "AUTH_FAIL"

// Task types
typedef enum {
    TASK_UPLOAD,
    TASK_DOWNLOAD,
    TASK_LIST,
    TASK_DELETE,
    TASK_NONE
} TaskType;

// Logging macros
#define LOG_INFO(fmt, ...) \
    fprintf(stdout, "[INFO] [%s:%d] " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#define LOG_ERROR(fmt, ...) \
    fprintf(stderr, "[ERROR] [%s:%d] " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#define LOG_DEBUG(fmt, ...) \
    fprintf(stdout, "[DEBUG] [%s:%d] " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#endif // COMMON_H


