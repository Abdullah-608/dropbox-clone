#include "../include/worker_pool.h"
#include "../include/task.h"
#include "../include/storage.h"
#include "../include/protocol.h"

#ifdef _WIN32
#include <winsock2.h>
#define read(fd, buf, len) recv(fd, buf, len, 0)
#define write(fd, buf, len) send(fd, buf, len, 0)
#else
#include <sys/socket.h>
#endif

// Thread argument structure
typedef struct {
    WorkerPool *pool;
} WorkerThreadArg;

/**
 * Process UPLOAD task
 */
static int process_upload(Task *task) {
    printf("[UPLOAD] User: %-15s | File: %-30s | Size: %zu bytes\n", 
           task->username, task->filename, task->file_size);

    // Data should already be in task->data (read by client handler)
    if (!task->data) {
        printf("[ERROR] No data in upload task\n");
        protocol_send_response(task->client_fd, RESP_ERROR);
        return -1;
    }

    // Save file to storage
    if (storage_save_file(task->username, task->filename, task->data, task->file_size) != 0) {
        printf("[ERROR] Failed to save file to storage\n");
        protocol_send_response(task->client_fd, RESP_ERROR);
        return -1;
    }

    protocol_send_response(task->client_fd, RESP_OK);
    printf("[SUCCESS] Upload completed: %s/%s\n", task->username, task->filename);
    return 0;
}

/**
 * Process DOWNLOAD task
 */
static int process_download(Task *task) {
    printf("[DOWNLOAD] User: %-15s | File: %-30s\n", 
           task->username, task->filename);

    void *data = NULL;
    size_t size = 0;

    // Load file from storage
    if (storage_load_file(task->username, task->filename, &data, &size) != 0) {
        printf("[ERROR] File not found: %s/%s\n", task->username, task->filename);
        protocol_send_response(task->client_fd, RESP_ERROR);
        return -1;
    }

    // Send response with file size
    char response[BUFFER_SIZE];
    snprintf(response, sizeof(response), "%s %zu", RESP_OK, size);
    protocol_send_response(task->client_fd, response);

    // Send file data
    size_t total_sent = 0;
    while (total_sent < size) {
        int n = write(task->client_fd, (char*)data + total_sent, size - total_sent);
        if (n <= 0) {
            printf("[ERROR] Failed to send file data to client\n");
            free(data);
            return -1;
        }
        total_sent += n;
    }

    free(data);
    printf("[SUCCESS] Download completed: %s/%s (%zu bytes)\n", 
           task->username, task->filename, size);
    return 0;
}

/**
 * Process LIST task
 */
static int process_list(Task *task) {
    printf("[LIST] User: %-15s\n", task->username);

    char **files = NULL;
    int count = 0;

    if (storage_list_files(task->username, &files, &count) != 0) {
        printf("[ERROR] Failed to list files for user %s\n", task->username);
        protocol_send_response(task->client_fd, RESP_ERROR);
        return -1;
    }

    // Send response with file count
    char response[BUFFER_SIZE];
    snprintf(response, sizeof(response), "%s %d", RESP_OK, count);
    protocol_send_response(task->client_fd, response);

    // Send each filename
    for (int i = 0; i < count; i++) {
        protocol_send_response(task->client_fd, files[i]);
        free(files[i]);
    }

    if (files) {
        free(files);
    }

    printf("[SUCCESS] Listed %d file(s) for user %s\n", count, task->username);
    return 0;
}

/**
 * Process DELETE task
 */
static int process_delete(Task *task) {
    printf("[DELETE] User: %-15s | File: %-30s\n", 
           task->username, task->filename);

    if (storage_delete_file(task->username, task->filename) != 0) {
        printf("[ERROR] Failed to delete file: %s/%s\n", task->username, task->filename);
        protocol_send_response(task->client_fd, RESP_ERROR);
        return -1;
    }

    protocol_send_response(task->client_fd, RESP_OK);
    printf("[SUCCESS] Deleted: %s/%s\n", task->username, task->filename);
    return 0;
}

/**
 * Worker thread function
 * Processes tasks from the task queue
 */
static void* worker_thread(void *arg) {
    WorkerThreadArg *thread_arg = (WorkerThreadArg*)arg;
    WorkerPool *pool = thread_arg->pool;

    LOG_INFO("Worker thread started");

    while (!pool->shutdown) {
        // Pop task from queue
        Task *task = (Task*)queue_pop(pool->task_queue);
        
        if (!task) {
            // Queue shutdown
            break;
        }

        // Process task based on type
        switch (task->type) {
            case TASK_UPLOAD:
                process_upload(task);
                break;
            case TASK_DOWNLOAD:
                process_download(task);
                break;
            case TASK_LIST:
                process_list(task);
                break;
            case TASK_DELETE:
                process_delete(task);
                break;
            default:
                LOG_ERROR("Unknown task type: %d", task->type);
                protocol_send_response(task->client_fd, RESP_ERROR);
                break;
        }

        // Cleanup task
        task_destroy(task);
    }

    LOG_INFO("Worker thread exiting");
    free(thread_arg);
    return NULL;
}

WorkerPool* worker_pool_create(int num_threads, Queue *task_queue) {
    if (num_threads <= 0 || !task_queue) {
        LOG_ERROR("Invalid parameters for worker pool creation");
        return NULL;
    }

    WorkerPool *pool = (WorkerPool*)malloc(sizeof(WorkerPool));
    if (!pool) {
        LOG_ERROR("Failed to allocate memory for worker pool");
        return NULL;
    }

    pool->threads = (pthread_t*)malloc(sizeof(pthread_t) * num_threads);
    if (!pool->threads) {
        LOG_ERROR("Failed to allocate memory for worker threads");
        free(pool);
        return NULL;
    }

    pool->num_threads = num_threads;
    pool->task_queue = task_queue;
    pool->shutdown = false;

    LOG_INFO("Worker pool created with %d threads", num_threads);
    return pool;
}

int worker_pool_start(WorkerPool *pool) {
    if (!pool) {
        return -1;
    }

    for (int i = 0; i < pool->num_threads; i++) {
        WorkerThreadArg *arg = (WorkerThreadArg*)malloc(sizeof(WorkerThreadArg));
        if (!arg) {
            LOG_ERROR("Failed to allocate thread argument");
            return -1;
        }
        
        arg->pool = pool;

        if (pthread_create(&pool->threads[i], NULL, worker_thread, arg) != 0) {
            LOG_ERROR("Failed to create worker thread %d", i);
            free(arg);
            return -1;
        }
    }

    LOG_INFO("Worker pool started with %d threads", pool->num_threads);
    return 0;
}

void worker_pool_shutdown(WorkerPool *pool) {
    if (!pool) {
        return;
    }

    LOG_INFO("Shutting down worker pool...");
    pool->shutdown = true;
    queue_shutdown(pool->task_queue);

    // Wait for all threads to finish
    for (int i = 0; i < pool->num_threads; i++) {
        pthread_join(pool->threads[i], NULL);
    }

    LOG_INFO("Worker pool shutdown complete");
}

void worker_pool_destroy(WorkerPool *pool) {
    if (!pool) {
        return;
    }

    free(pool->threads);
    free(pool);

    LOG_INFO("Worker pool destroyed");
}

