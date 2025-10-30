#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "common.h"
#include "task.h"

/**
 * Parse a command from client and create appropriate task
 * @param command The command string
 * @param username The authenticated username
 * @param client_fd Client socket file descriptor
 * @param task_out Output pointer for created task
 * @return 0 on success, -1 on error
 */
int protocol_parse_command(const char *command, const char *username, 
                           int client_fd, Task **task_out);

/**
 * Send a response to client
 * @param client_fd Client socket file descriptor
 * @param response The response string
 * @return Number of bytes sent, -1 on error
 */
int protocol_send_response(int client_fd, const char *response);

/**
 * Authenticate a user
 * @param username Username to authenticate
 * @param password Password to verify
 * @return true if authentication succeeds, false otherwise
 */
bool protocol_authenticate(const char *username, const char *password);

/**
 * Read a line from socket (until newline)
 * @param fd Socket file descriptor
 * @param buffer Buffer to store the line
 * @param size Size of buffer
 * @return Number of bytes read, -1 on error, 0 on connection closed
 */
int protocol_read_line(int fd, char *buffer, size_t size);

#endif // PROTOCOL_H


