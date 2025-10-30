#include "../include/protocol.h"
#include "../include/utils.h"

#ifdef _WIN32
#include <winsock2.h>
#define read(fd, buf, len) recv(fd, buf, len, 0)
#define write(fd, buf, len) send(fd, buf, len, 0)
#else
#include <sys/socket.h>
#endif

int protocol_read_line(int fd, char *buffer, size_t size) {
    if (!buffer || size == 0) {
        return -1;
    }

    size_t pos = 0;
    while (pos < size - 1) {
        char c;
        int n = read(fd, &c, 1);
        
        if (n < 0) {
            return -1;  // Error
        } else if (n == 0) {
            break;  // Connection closed
        }

        if (c == '\n') {
            break;
        }

        if (c != '\r') {  // Skip carriage return
            buffer[pos++] = c;
        }
    }

    buffer[pos] = '\0';
    return pos;
}

int protocol_send_response(int client_fd, const char *response) {
    if (!response) {
        return -1;
    }

    char buffer[BUFFER_SIZE];
    
    snprintf(buffer, sizeof(buffer), "%s\n", response);
    
    int sent = write(client_fd, buffer, strlen(buffer));
    if (sent < 0) {
        LOG_ERROR("Failed to send response to client");
        return -1;
    }

    return sent;
}

bool protocol_authenticate(const char *username, const char *password) {
    // Simple authentication with password file
    if (!username || !password) {
        return false;
    }

    // Check for empty username/password
    if (strlen(username) == 0 || strlen(password) == 0) {
        return false;
    }

    // Create password file path
    char password_file[MAX_PATH];
    snprintf(password_file, sizeof(password_file), "%s/passwords.txt", SERVER_DATA_DIR);

    FILE *fp = fopen(password_file, "a+");
    if (!fp) {
        // If we can't open password file, create it
        fp = fopen(password_file, "w+");
        if (!fp) {
            LOG_ERROR("Cannot create password file");
            return false;
        }
    }

    // Search for existing user
    char line[256];
    bool user_found = false;
    bool authenticated = false;

    rewind(fp);
    while (fgets(line, sizeof(line), fp)) {
        char stored_user[MAX_USERNAME];
        char stored_pass[MAX_PASSWORD];
        
        // Parse line: "username:password"
        if (sscanf(line, "%63[^:]:%63s", stored_user, stored_pass) == 2) {
            if (strcmp(stored_user, username) == 0) {
                user_found = true;
                // Verify password
                if (strcmp(stored_pass, password) == 0) {
                    authenticated = true;
                    printf("[AUTH] User '%s' logged in (existing user)\n", username);
                } else {
                    printf("[AUTH] User '%s' failed - incorrect password\n", username);
                }
                break;
            }
        }
    }

    // If user not found, register them (first-time login)
    if (!user_found) {
        fprintf(fp, "%s:%s\n", username, password);
        fflush(fp);
        authenticated = true;
        printf("[AUTH] User '%s' registered (first-time login)\n", username);
    }

    fclose(fp);
    return authenticated;
}

int protocol_parse_command(const char *command, const char *username,
                           int client_fd, Task **task_out) {
    if (!command || !username || !task_out) {
        return -1;
    }

    char cmd_copy[BUFFER_SIZE];
    utils_safe_strcpy(cmd_copy, command, sizeof(cmd_copy));
    
    // Parse command
    char *cmd = strtok(cmd_copy, " ");
    if (!cmd) {
        return -1;
    }

    Task *task = NULL;

    if (strcmp(cmd, CMD_UPLOAD) == 0) {
        char *filename = strtok(NULL, " ");
        char *size_str = strtok(NULL, " ");
        
        if (!filename || !size_str) {
            LOG_ERROR("Invalid UPLOAD command format");
            return -1;
        }

        size_t file_size = atoi(size_str);
        task = task_create(TASK_UPLOAD, username, filename, client_fd, file_size);
        
    } else if (strcmp(cmd, CMD_DOWNLOAD) == 0) {
        char *filename = strtok(NULL, " ");
        
        if (!filename) {
            LOG_ERROR("Invalid DOWNLOAD command format");
            return -1;
        }

        task = task_create(TASK_DOWNLOAD, username, filename, client_fd, 0);
        
    } else if (strcmp(cmd, CMD_LIST) == 0) {
        task = task_create(TASK_LIST, username, NULL, client_fd, 0);
        
    } else if (strcmp(cmd, CMD_DELETE) == 0) {
        char *filename = strtok(NULL, " ");
        
        if (!filename) {
            LOG_ERROR("Invalid DELETE command format");
            return -1;
        }

        task = task_create(TASK_DELETE, username, filename, client_fd, 0);
        
    } else {
        LOG_ERROR("Unknown command: %s", cmd);
        return -1;
    }

    if (!task) {
        return -1;
    }

    *task_out = task;
    return 0;
}

