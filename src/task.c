#include "../include/task.h"

Task* task_create(TaskType type, const char *username, const char *filename,
                  int client_fd, size_t file_size) {
    Task *task = (Task*)malloc(sizeof(Task));
    if (!task) {
        LOG_ERROR("Failed to allocate memory for task");
        return NULL;
    }

    task->type = type;
    task->client_fd = client_fd;
    task->file_size = file_size;
    task->data = NULL;

    if (username) {
        strncpy(task->username, username, MAX_USERNAME - 1);
        task->username[MAX_USERNAME - 1] = '\0';
    } else {
        task->username[0] = '\0';
    }

    if (filename) {
        strncpy(task->filename, filename, MAX_FILENAME - 1);
        task->filename[MAX_FILENAME - 1] = '\0';
    } else {
        task->filename[0] = '\0';
    }

    LOG_DEBUG("Task created: type=%s, user=%s, file=%s", 
              task_type_to_string(type), username ? username : "N/A", 
              filename ? filename : "N/A");

    return task;
}

void task_destroy(Task *task) {
    if (!task) {
        return;
    }

    if (task->data) {
        free(task->data);
    }

    free(task);
}

const char* task_type_to_string(TaskType type) {
    switch (type) {
        case TASK_UPLOAD:   return "UPLOAD";
        case TASK_DOWNLOAD: return "DOWNLOAD";
        case TASK_LIST:     return "LIST";
        case TASK_DELETE:   return "DELETE";
        case TASK_NONE:     return "NONE";
        default:            return "UNKNOWN";
    }
}


