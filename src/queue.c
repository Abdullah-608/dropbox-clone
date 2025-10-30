#include "../include/queue.h"

Queue* queue_create(int max_size) {
    Queue *queue = (Queue*)malloc(sizeof(Queue));
    if (!queue) {
        LOG_ERROR("Failed to allocate memory for queue");
        return NULL;
    }

    queue->head = NULL;
    queue->tail = NULL;
    queue->size = 0;
    queue->max_size = max_size;
    queue->shutdown = false;

    if (pthread_mutex_init(&queue->mutex, NULL) != 0) {
        LOG_ERROR("Failed to initialize queue mutex");
        free(queue);
        return NULL;
    }

    if (pthread_cond_init(&queue->cond_not_empty, NULL) != 0) {
        LOG_ERROR("Failed to initialize queue condition variable");
        pthread_mutex_destroy(&queue->mutex);
        free(queue);
        return NULL;
    }

    if (pthread_cond_init(&queue->cond_not_full, NULL) != 0) {
        LOG_ERROR("Failed to initialize queue condition variable");
        pthread_cond_destroy(&queue->cond_not_empty);
        pthread_mutex_destroy(&queue->mutex);
        free(queue);
        return NULL;
    }

    LOG_INFO("Queue created with max_size=%d", max_size);
    return queue;
}

int queue_push(Queue *queue, void *data) {
    if (!queue || !data) {
        return -1;
    }

    pthread_mutex_lock(&queue->mutex);

    // Wait while queue is full
    while (queue->max_size > 0 && queue->size >= queue->max_size && !queue->shutdown) {
        pthread_cond_wait(&queue->cond_not_full, &queue->mutex);
    }

    if (queue->shutdown) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    // Create new node
    QueueNode *node = (QueueNode*)malloc(sizeof(QueueNode));
    if (!node) {
        LOG_ERROR("Failed to allocate memory for queue node");
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }

    node->data = data;
    node->next = NULL;

    // Add to queue
    if (queue->tail) {
        queue->tail->next = node;
    } else {
        queue->head = node;
    }
    queue->tail = node;
    queue->size++;

    // Signal waiting threads
    pthread_cond_signal(&queue->cond_not_empty);
    pthread_mutex_unlock(&queue->mutex);

    return 0;
}

void* queue_pop(Queue *queue) {
    if (!queue) {
        return NULL;
    }

    pthread_mutex_lock(&queue->mutex);

    // Wait while queue is empty
    while (queue->size == 0 && !queue->shutdown) {
        pthread_cond_wait(&queue->cond_not_empty, &queue->mutex);
    }

    if (queue->shutdown && queue->size == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return NULL;
    }

    // Remove from queue
    QueueNode *node = queue->head;
    void *data = node->data;
    queue->head = node->next;
    
    if (!queue->head) {
        queue->tail = NULL;
    }
    
    queue->size--;
    free(node);

    // Signal waiting threads
    pthread_cond_signal(&queue->cond_not_full);
    pthread_mutex_unlock(&queue->mutex);

    return data;
}

int queue_size(Queue *queue) {
    if (!queue) {
        return 0;
    }

    pthread_mutex_lock(&queue->mutex);
    int size = queue->size;
    pthread_mutex_unlock(&queue->mutex);

    return size;
}

void queue_shutdown(Queue *queue) {
    if (!queue) {
        return;
    }

    pthread_mutex_lock(&queue->mutex);
    queue->shutdown = true;
    pthread_cond_broadcast(&queue->cond_not_empty);
    pthread_cond_broadcast(&queue->cond_not_full);
    pthread_mutex_unlock(&queue->mutex);

    LOG_INFO("Queue shutdown signaled");
}

void queue_destroy(Queue *queue) {
    if (!queue) {
        return;
    }

    // Free remaining nodes
    QueueNode *current = queue->head;
    while (current) {
        QueueNode *next = current->next;
        free(current);
        current = next;
    }

    pthread_cond_destroy(&queue->cond_not_full);
    pthread_cond_destroy(&queue->cond_not_empty);
    pthread_mutex_destroy(&queue->mutex);
    free(queue);

    LOG_INFO("Queue destroyed");
}


