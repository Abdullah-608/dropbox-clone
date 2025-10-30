#ifndef TASK_H
#define TASK_H

#include "common.h"

// Task structure for worker threads
typedef struct {
    TaskType type;
    char username[MAX_USERNAME];
    char filename[MAX_FILENAME];
    int client_fd;
    size_t file_size;
    void *data;  // Additional data payload
} Task;

/**
 * Create a new task
 * @param type Type of task
 * @param username Username of the client
 * @param filename Filename for the operation
 * @param client_fd Client socket file descriptor
 * @param file_size Size of file (for upload)
 * @return Pointer to new task or NULL on failure
 */
Task* task_create(TaskType type, const char *username, const char *filename, 
                  int client_fd, size_t file_size);

/**
 * Destroy a task and free resources
 * @param task The task to destroy
 */
void task_destroy(Task *task);

/**
 * Convert task type to string
 * @param type The task type
 * @return String representation
 */
const char* task_type_to_string(TaskType type);

#endif // TASK_H


