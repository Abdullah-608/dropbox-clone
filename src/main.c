#include "../include/common.h"
#include "../include/client_pool.h"
#include "../include/worker_pool.h"
#include "../include/queue.h"
#include "../include/storage.h"
#include <signal.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define close closesocket
typedef int socklen_t;
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

// Global variables for cleanup on signal
static Queue *g_client_queue = NULL;
static Queue *g_task_queue = NULL;
static ClientPool *g_client_pool = NULL;
static WorkerPool *g_worker_pool = NULL;
static int g_server_socket = -1;
static volatile bool g_running = true;

/**
 * Signal handler for graceful shutdown
 */
void signal_handler(int signum) {
    LOG_INFO("Received signal %d, shutting down...", signum);
    g_running = false;
    
    if (g_server_socket >= 0) {
        close(g_server_socket);
    }
}

/**
 * Initialize Winsock on Windows
 */
int init_networking(void) {
#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        LOG_ERROR("WSAStartup failed");
        return -1;
    }
    LOG_INFO("Winsock initialized");
#endif
    return 0;
}

/**
 * Cleanup Winsock on Windows
 */
void cleanup_networking(void) {
#ifdef _WIN32
    WSACleanup();
    LOG_INFO("Winsock cleaned up");
#endif
}

/**
 * Create and bind server socket
 */
int create_server_socket(int port) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        LOG_ERROR("Failed to create socket");
        return -1;
    }

    // Set socket options
    int opt = 1;
#ifdef _WIN32
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, 
                   (char*)&opt, sizeof(opt)) < 0) {
#else
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, 
                   &opt, sizeof(opt)) < 0) {
#endif
        LOG_ERROR("Failed to set socket options");
        close(server_fd);
        return -1;
    }

    // Bind socket
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        LOG_ERROR("Failed to bind socket to port %d", port);
        close(server_fd);
        return -1;
    }

    // Listen
    if (listen(server_fd, MAX_CLIENTS) < 0) {
        LOG_ERROR("Failed to listen on socket");
        close(server_fd);
        return -1;
    }

    LOG_INFO("Server listening on port %d", port);
    return server_fd;
}

void print_server_banner(int port, int client_threads, int worker_threads) {
    printf("\n");
    printf("===============================================================\n");
    printf("           DROPBOX CLONE - MULTI-THREADED SERVER\n");
    printf("===============================================================\n");
    printf("\n");
    printf("  Server Configuration:\n");
    printf("  ---------------------\n");
    printf("  Port:            %d\n", port);
    printf("  Client Threads:  %d\n", client_threads);
    printf("  Worker Threads:  %d\n", worker_threads);
    printf("  Storage Path:    %s\n", SERVER_DATA_DIR);
    printf("\n");
    printf("===============================================================\n");
    printf("\n");
}

int main(int argc, char *argv[]) {
    int port = SERVER_PORT;
    int num_client_threads = 5;
    int num_worker_threads = 10;

    // Parse command line arguments
    if (argc > 1) {
        port = atoi(argv[1]);
    }
    if (argc > 2) {
        num_client_threads = atoi(argv[2]);
    }
    if (argc > 3) {
        num_worker_threads = atoi(argv[3]);
    }

    print_server_banner(port, num_client_threads, num_worker_threads);

    // Initialize networking
    if (init_networking() != 0) {
        return EXIT_FAILURE;
    }

    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Initialize storage system
    printf("[INIT] Initializing storage system...\n");
    if (storage_init() != 0) {
        printf("[ERROR] Failed to initialize storage system\n");
        cleanup_networking();
        return EXIT_FAILURE;
    }

    // Create queues
    printf("[INIT] Creating task queues...\n");
    g_client_queue = queue_create(MAX_CLIENTS);
    g_task_queue = queue_create(0);  // Unlimited task queue
    
    if (!g_client_queue || !g_task_queue) {
        printf("[ERROR] Failed to create queues\n");
        goto cleanup;
    }

    // Create thread pools
    printf("[INIT] Creating thread pools...\n");
    g_client_pool = client_pool_create(num_client_threads, g_client_queue, g_task_queue);
    g_worker_pool = worker_pool_create(num_worker_threads, g_task_queue);

    if (!g_client_pool || !g_worker_pool) {
        printf("[ERROR] Failed to create thread pools\n");
        goto cleanup;
    }

    // Start thread pools
    printf("[INIT] Starting %d client threads and %d worker threads...\n", 
           num_client_threads, num_worker_threads);
    if (client_pool_start(g_client_pool) != 0 || 
        worker_pool_start(g_worker_pool) != 0) {
        printf("[ERROR] Failed to start thread pools\n");
        goto cleanup;
    }

    // Create server socket
    printf("[INIT] Binding to port %d...\n", port);
    g_server_socket = create_server_socket(port);
    if (g_server_socket < 0) {
        goto cleanup;
    }

    printf("\n");
    printf("===============================================================\n");
    printf("  [READY] Server is running and accepting connections!\n");
    printf("===============================================================\n");
    printf("\n");

    // Main accept loop
    while (g_running) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        
        int client_fd = accept(g_server_socket, (struct sockaddr*)&client_addr, &addr_len);
        
        if (client_fd < 0) {
            if (g_running) {
                printf("[ERROR] Failed to accept client connection\n");
            }
            break;
        }

        // Get client IP address
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        
        printf("[CONNECT] New client from %s:%d (socket fd=%d)\n", 
               client_ip, ntohs(client_addr.sin_port), client_fd);

        // Create client info and push to queue
        ClientInfo *client = (ClientInfo*)malloc(sizeof(ClientInfo));
        if (!client) {
            printf("[ERROR] Failed to allocate memory for client info\n");
            close(client_fd);
            continue;
        }

        client->client_fd = client_fd;
        client->authenticated = false;
        client->username[0] = '\0';

        if (queue_push(g_client_queue, client) != 0) {
            printf("[ERROR] Failed to queue client\n");
            close(client_fd);
            free(client);
        }
    }

cleanup:
    LOG_INFO("Cleaning up server resources...");

    // Shutdown and destroy thread pools
    if (g_client_pool) {
        client_pool_shutdown(g_client_pool);
        client_pool_destroy(g_client_pool);
    }

    if (g_worker_pool) {
        worker_pool_shutdown(g_worker_pool);
        worker_pool_destroy(g_worker_pool);
    }

    // Destroy queues
    if (g_client_queue) {
        queue_destroy(g_client_queue);
    }
    if (g_task_queue) {
        queue_destroy(g_task_queue);
    }

    // Close server socket
    if (g_server_socket >= 0) {
        close(g_server_socket);
    }

    cleanup_networking();

    LOG_INFO("Server shutdown complete");
    return EXIT_SUCCESS;
}

