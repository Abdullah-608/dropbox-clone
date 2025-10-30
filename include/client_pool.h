#ifndef CLIENT_POOL_H
#define CLIENT_POOL_H

#include "common.h"
#include "queue.h"

// Client connection info
typedef struct {
    int client_fd;
    char username[MAX_USERNAME];
    bool authenticated;
} ClientInfo;

// Client thread pool
typedef struct {
    pthread_t *threads;
    int num_threads;
    Queue *client_queue;
    Queue *task_queue;
    bool shutdown;
} ClientPool;

/**
 * Create and initialize client thread pool
 * @param num_threads Number of client handler threads
 * @param client_queue Queue for incoming client connections
 * @param task_queue Queue for tasks to be processed by workers
 * @return Pointer to client pool or NULL on failure
 */
ClientPool* client_pool_create(int num_threads, Queue *client_queue, Queue *task_queue);

/**
 * Start all client handler threads
 * @param pool The client pool
 * @return 0 on success, -1 on failure
 */
int client_pool_start(ClientPool *pool);

/**
 * Shutdown client pool and wait for threads to finish
 * @param pool The client pool
 */
void client_pool_shutdown(ClientPool *pool);

/**
 * Destroy client pool and free resources
 * @param pool The client pool
 */
void client_pool_destroy(ClientPool *pool);

#endif // CLIENT_POOL_H


