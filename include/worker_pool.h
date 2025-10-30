#ifndef WORKER_POOL_H
#define WORKER_POOL_H

#include "common.h"
#include "queue.h"

// Worker thread pool
typedef struct {
    pthread_t *threads;
    int num_threads;
    Queue *task_queue;
    bool shutdown;
} WorkerPool;

/**
 * Create and initialize worker thread pool
 * @param num_threads Number of worker threads
 * @param task_queue Queue for tasks to process
 * @return Pointer to worker pool or NULL on failure
 */
WorkerPool* worker_pool_create(int num_threads, Queue *task_queue);

/**
 * Start all worker threads
 * @param pool The worker pool
 * @return 0 on success, -1 on failure
 */
int worker_pool_start(WorkerPool *pool);

/**
 * Shutdown worker pool and wait for threads to finish
 * @param pool The worker pool
 */
void worker_pool_shutdown(WorkerPool *pool);

/**
 * Destroy worker pool and free resources
 * @param pool The worker pool
 */
void worker_pool_destroy(WorkerPool *pool);

#endif // WORKER_POOL_H


