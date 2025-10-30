#include "../include/client_pool.h"
#include "../include/protocol.h"
#include "../include/storage.h"
#include "../include/utils.h"

#ifdef _WIN32
#include <winsock2.h>
#define close closesocket
#define read(fd, buf, len) recv(fd, buf, len, 0)
#else
#include <sys/socket.h>
#endif

// Thread argument structure
typedef struct {
    ClientPool *pool;
} ClientThreadArg;

/**
 * Client handler thread function
 * Processes client connections, authenticates, and dispatches tasks
 */
static void* client_handler_thread(void *arg) {
    ClientThreadArg *thread_arg = (ClientThreadArg*)arg;
    ClientPool *pool = thread_arg->pool;
    
    LOG_INFO("Client handler thread started");

    while (!pool->shutdown) {
        // Pop client from queue
        ClientInfo *client = (ClientInfo*)queue_pop(pool->client_queue);
        
        if (!client) {
            // Queue shutdown
            break;
        }

        // Authentication phase
        char buffer[BUFFER_SIZE];
        int n = protocol_read_line(client->client_fd, buffer, sizeof(buffer));
        
        if (n <= 0) {
            close(client->client_fd);
            free(client);
            continue;
        }

        // Parse AUTH command: "AUTH username password"
        char *cmd = strtok(buffer, " ");
        char *username = strtok(NULL, " ");
        char *password = strtok(NULL, " ");

        if (!cmd || strcmp(cmd, CMD_AUTH) != 0 || !username || !password) {
            printf("[AUTH FAILED] Invalid authentication from socket fd=%d\n", client->client_fd);
            protocol_send_response(client->client_fd, RESP_AUTH_FAIL);
            close(client->client_fd);
            free(client);
            continue;
        }

        if (!protocol_authenticate(username, password)) {
            printf("[AUTH FAILED] User: %s (socket fd=%d)\n", username, client->client_fd);
            protocol_send_response(client->client_fd, RESP_AUTH_FAIL);
            close(client->client_fd);
            free(client);
            continue;
        }

        // Authentication successful
        utils_safe_strcpy(client->username, username, MAX_USERNAME);
        client->authenticated = true;
        protocol_send_response(client->client_fd, RESP_AUTH_OK);
        
        printf("[AUTH SUCCESS] User: %-15s | Socket: fd=%d\n", username, client->client_fd);

        // Create user directory if it doesn't exist
        storage_create_user_dir(username);

        // Command processing loop
        while (!pool->shutdown) {
            n = protocol_read_line(client->client_fd, buffer, sizeof(buffer));
            
            if (n <= 0) {
                printf("[DISCONNECT] User: %-15s | Socket: fd=%d\n", 
                       client->username, client->client_fd);
                break;
            }

            // Trim and check for quit
            char *trimmed = utils_trim(buffer);
            if (strcmp(trimmed, CMD_QUIT) == 0) {
                protocol_send_response(client->client_fd, RESP_OK);
                printf("[DISCONNECT] User: %-15s | Socket: fd=%d (client requested)\n", 
                       client->username, client->client_fd);
                break;
            }

            // Parse command and create task
            Task *task = NULL;
            if (protocol_parse_command(trimmed, client->username, 
                                     client->client_fd, &task) == 0) {
                
                // Special handling for UPLOAD: read file data here to avoid race condition
                if (task->type == TASK_UPLOAD) {
                    // Read file data from socket
                    void *data = malloc(task->file_size);
                    if (data) {
                        size_t total_read = 0;
                        while (total_read < task->file_size) {
                            int chunk = read(client->client_fd, (char*)data + total_read, 
                                           task->file_size - total_read);
                            if (chunk <= 0) {
                                LOG_ERROR("Failed to read file data from client");
                                free(data);
                                protocol_send_response(client->client_fd, RESP_ERROR);
                                task_destroy(task);
                                task = NULL;
                                break;
                            }
                            total_read += chunk;
                        }
                        
                        if (task) {
                            task->data = data;  // Attach data to task
                        }
                    } else {
                        LOG_ERROR("Failed to allocate memory for upload");
                        protocol_send_response(client->client_fd, RESP_ERROR);
                        task_destroy(task);
                        task = NULL;
                    }
                }
                
                // Push task to worker queue
                if (task) {
                    if (queue_push(pool->task_queue, task) == 0) {
                        LOG_INFO("Task queued: %s for user %s", 
                                 task_type_to_string(task->type), client->username);
                    } else {
                        LOG_ERROR("Failed to queue task");
                        protocol_send_response(client->client_fd, RESP_ERROR);
                        task_destroy(task);
                    }
                }
            } else {
                LOG_ERROR("Failed to parse command: %s", trimmed);
                protocol_send_response(client->client_fd, RESP_ERROR);
            }
        }

        // Cleanup
        close(client->client_fd);
        free(client);
    }

    LOG_INFO("Client handler thread exiting");
    free(thread_arg);
    return NULL;
}

ClientPool* client_pool_create(int num_threads, Queue *client_queue, Queue *task_queue) {
    if (num_threads <= 0 || !client_queue || !task_queue) {
        LOG_ERROR("Invalid parameters for client pool creation");
        return NULL;
    }

    ClientPool *pool = (ClientPool*)malloc(sizeof(ClientPool));
    if (!pool) {
        LOG_ERROR("Failed to allocate memory for client pool");
        return NULL;
    }

    pool->threads = (pthread_t*)malloc(sizeof(pthread_t) * num_threads);
    if (!pool->threads) {
        LOG_ERROR("Failed to allocate memory for client threads");
        free(pool);
        return NULL;
    }

    pool->num_threads = num_threads;
    pool->client_queue = client_queue;
    pool->task_queue = task_queue;
    pool->shutdown = false;

    LOG_INFO("Client pool created with %d threads", num_threads);
    return pool;
}

int client_pool_start(ClientPool *pool) {
    if (!pool) {
        return -1;
    }

    for (int i = 0; i < pool->num_threads; i++) {
        ClientThreadArg *arg = (ClientThreadArg*)malloc(sizeof(ClientThreadArg));
        if (!arg) {
            LOG_ERROR("Failed to allocate thread argument");
            return -1;
        }
        
        arg->pool = pool;

        if (pthread_create(&pool->threads[i], NULL, client_handler_thread, arg) != 0) {
            LOG_ERROR("Failed to create client thread %d", i);
            free(arg);
            return -1;
        }
    }

    LOG_INFO("Client pool started with %d threads", pool->num_threads);
    return 0;
}

void client_pool_shutdown(ClientPool *pool) {
    if (!pool) {
        return;
    }

    LOG_INFO("Shutting down client pool...");
    pool->shutdown = true;
    queue_shutdown(pool->client_queue);

    // Wait for all threads to finish
    for (int i = 0; i < pool->num_threads; i++) {
        pthread_join(pool->threads[i], NULL);
    }

    LOG_INFO("Client pool shutdown complete");
}

void client_pool_destroy(ClientPool *pool) {
    if (!pool) {
        return;
    }

    free(pool->threads);
    free(pool);

    LOG_INFO("Client pool destroyed");
}

