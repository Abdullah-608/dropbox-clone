#ifndef QUEUE_H
#define QUEUE_H

#include "common.h"

// Generic queue node
typedef struct QueueNode {
    void *data;
    struct QueueNode *next;
} QueueNode;

// Thread-safe queue structure
typedef struct {
    QueueNode *head;
    QueueNode *tail;
    int size;
    int max_size;
    pthread_mutex_t mutex;
    pthread_cond_t cond_not_empty;
    pthread_cond_t cond_not_full;
    bool shutdown;
} Queue;

/**
 * Initialize a thread-safe queue
 * @param max_size Maximum size of queue (0 for unlimited)
 * @return Pointer to initialized queue or NULL on failure
 */
Queue* queue_create(int max_size);

/**
 * Push an item to the queue (blocking if full)
 * @param queue The queue to push to
 * @param data The data to push
 * @return 0 on success, -1 on failure
 */
int queue_push(Queue *queue, void *data);

/**
 * Pop an item from the queue (blocking if empty)
 * @param queue The queue to pop from
 * @return Pointer to data or NULL if queue is shutdown
 */
void* queue_pop(Queue *queue);

/**
 * Get current size of queue
 * @param queue The queue
 * @return Current size
 */
int queue_size(Queue *queue);

/**
 * Signal queue shutdown (wake all waiting threads)
 * @param queue The queue to shutdown
 */
void queue_shutdown(Queue *queue);

/**
 * Destroy queue and free all resources
 * @param queue The queue to destroy
 */
void queue_destroy(Queue *queue);

#endif // QUEUE_H


