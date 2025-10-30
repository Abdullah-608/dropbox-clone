#include "../include/common.h"
#include <signal.h>
#include <ctype.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define close closesocket
#define write(fd, buf, len) send(fd, buf, len, 0)
#define read(fd, buf, len) recv(fd, buf, len, 0)
#define strcasecmp _stricmp
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <strings.h>
#endif

static int g_socket = -1;

void signal_handler(int signum) {
    (void)signum;  // Suppress unused parameter warning
    if (g_socket >= 0) {
        close(g_socket);
    }
    exit(0);
}

// Read a line from socket (until newline)
static int protocol_read_line(int fd, char *buffer, size_t size) {
    if (!buffer || size == 0) {
        return -1;
    }

    size_t pos = 0;
    while (pos < size - 1) {
        char c;
        int n = read(fd, &c, 1);
        
        if (n < 0) {
            return -1;  // Error
        } else if (n == 0) {
            break;  // Connection closed
        }

        if (c == '\n') {
            break;
        }

        if (c != '\r') {  // Skip carriage return
            buffer[pos++] = c;
        }
    }

    buffer[pos] = '\0';
    return pos;
}

int init_networking(void) {
#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        return -1;
    }
#endif
    return 0;
}

void cleanup_networking(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

int connect_to_server(const char *host, int port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        fprintf(stderr, "Failed to create socket\n");
        return -1;
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, host, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid address\n");
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        fprintf(stderr, "Failed to connect to server\n");
        close(sock);
        return -1;
    }

    printf("Connected to server %s:%d\n", host, port);
    return sock;
}

void print_banner(void) {
    printf("\n");
    printf("===============================================================\n");
    printf("           DROPBOX CLONE - FILE STORAGE CLIENT\n");
    printf("                Multi-threaded File Server\n");
    printf("===============================================================\n");
    printf("\n");
}

void print_menu(void) {
    printf("\n");
    printf("===============================================================\n");
    printf("                        MAIN MENU\n");
    printf("===============================================================\n");
    printf("  1. LIST       - List all your files\n");
    printf("  2. UPLOAD     - Upload a file\n");
    printf("  3. DOWNLOAD   - Download a file\n");
    printf("  4. DELETE     - Delete a file from server\n");
    printf("  5. HELP       - Show command help\n");
    printf("  6. QUIT       - Disconnect and exit\n");
    printf("===============================================================\n");
    printf("\n");
}

void print_help(void) {
    printf("\n");
    printf("===============================================================\n");
    printf("                      COMMAND HELP\n");
    printf("===============================================================\n");
    printf("\n");
    printf("LIST - List all files\n");
    printf("   Usage: Type 'list' or '1'\n");
    printf("   Shows all files stored in your account\n");
    printf("\n");
    printf("UPLOAD - Upload a file\n");
    printf("   Usage: Type 'upload' or '2'\n");
    printf("   Two methods available:\n");
    printf("     1. Type text content directly (for quick notes)\n");
    printf("     2. Upload from file path (for existing files)\n");
    printf("   Example: C:/Users/YourName/Documents/file.txt\n");
    printf("\n");
    printf("DOWNLOAD - Download a file\n");
    printf("   Usage: Type 'download' or '3'\n");
    printf("   Two options:\n");
    printf("     1. Display content on screen\n");
    printf("     2. Save to disk (specify path or use current dir)\n");
    printf("\n");
    printf("DELETE - Delete a file\n");
    printf("   Usage: Type 'delete' or '4'\n");
    printf("   You'll be prompted for the filename\n");
    printf("   Warning: This action cannot be undone!\n");
    printf("\n");
    printf("QUIT - Exit the client\n");
    printf("   Usage: Type 'quit' or '6'\n");
    printf("   Disconnects from server and closes the client\n");
    printf("\n");
}

void print_usage(const char *prog) {
    printf("Usage: %s [host] [port]\n", prog);
    printf("If no arguments provided, you'll be prompted for connection details.\n");
    printf("\n");
    printf("Example: %s 127.0.0.1 8888\n", prog);
}

int main(int argc, char *argv[]) {
    char host[256] = "127.0.0.1";
    int port = 8888;
    char username[MAX_USERNAME];
    char password[MAX_PASSWORD];

    print_banner();

    // Optional: Allow command line override for server address
    if (argc >= 3) {
        snprintf(host, sizeof(host), "%s", argv[1]);
        port = atoi(argv[2]);
    }

    signal(SIGINT, signal_handler);

    if (init_networking() != 0) {
        return EXIT_FAILURE;
    }

    // Connect to server
    printf("Connecting to server at %s:%d...\n", host, port);
    g_socket = connect_to_server(host, port);
    if (g_socket < 0) {
        cleanup_networking();
        return EXIT_FAILURE;
    }

    // Login or Signup
    printf("\n===============================================================\n");
    printf("                    AUTHENTICATION\n");
    printf("===============================================================\n");
    printf("\n");
    printf("Note: Any username/password combination will work.\n");
    printf("      First time users are automatically registered.\n");
    printf("\n");
    
    printf("Username: ");
    if (!fgets(username, sizeof(username), stdin)) {
        close(g_socket);
        cleanup_networking();
        return EXIT_FAILURE;
    }
    username[strcspn(username, "\n")] = 0;

    printf("Password: ");
    if (!fgets(password, sizeof(password), stdin)) {
        close(g_socket);
        cleanup_networking();
        return EXIT_FAILURE;
    }
    password[strcspn(password, "\n")] = 0;

    // Authenticate
    char auth_cmd[BUFFER_SIZE];
    snprintf(auth_cmd, sizeof(auth_cmd), "%s %s %s\n", CMD_AUTH, username, password);
    
    if (write(g_socket, auth_cmd, strlen(auth_cmd)) < 0) {
        fprintf(stderr, "[ERROR] Failed to send authentication\n");
        close(g_socket);
        cleanup_networking();
        return EXIT_FAILURE;
    }

    // Read authentication response
    char response[BUFFER_SIZE];
    int n = protocol_read_line(g_socket, response, sizeof(response));
    
    if (n <= 0 || strcmp(response, RESP_AUTH_OK) != 0) {
        fprintf(stderr, "[ERROR] Authentication failed! Check username/password.\n");
        close(g_socket);
        cleanup_networking();
        return EXIT_FAILURE;
    }

    printf("\n[SUCCESS] Authentication successful! Welcome, %s!\n", username);
    print_menu();

    // Command loop
    while (1) {
        printf("Enter choice (1-6): ");
        fflush(stdout);

        char input[BUFFER_SIZE];
        if (!fgets(input, sizeof(input), stdin)) {
            break;
        }

        // Remove newline
        input[strcspn(input, "\n")] = 0;

        if (strlen(input) == 0) {
            continue;
        }

        // Parse menu choice
        if (strcmp(input, "1") == 0 || strcasecmp(input, "list") == 0) {
            // LIST command
            printf("\n[LIST] Listing your files...\n");
            char cmd[] = "LIST\n";
            write(g_socket, cmd, strlen(cmd));
            
            n = protocol_read_line(g_socket, response, sizeof(response));
            if (n > 0 && strncmp(response, RESP_OK, strlen(RESP_OK)) == 0) {
                int file_count = atoi(response + strlen(RESP_OK) + 1);
                if (file_count == 0) {
                    printf("   (No files stored yet)\n");
                } else {
                    printf("   Found %d file(s):\n", file_count);
                    for (int i = 0; i < file_count; i++) {
                        char filename[MAX_FILENAME];
                        if (protocol_read_line(g_socket, filename, sizeof(filename)) > 0) {
                            printf("   %d. %s\n", i+1, filename);
                        }
                    }
                }
            } else {
                printf("   [ERROR] Failed to list files\n");
            }
            
        } else if (strcmp(input, "2") == 0 || strcasecmp(input, "upload") == 0) {
            // UPLOAD command
            printf("\n[UPLOAD] Upload File\n");
            printf("===============================================================\n");
            printf("Choose upload method:\n");
            printf("  1. Type text content directly\n");
            printf("  2. Upload from file on disk\n");
            printf("Choice (1 or 2): ");
            
            char method[10];
            if (!fgets(method, sizeof(method), stdin)) continue;
            method[strcspn(method, "\n")] = 0;
            
            char filename[MAX_FILENAME];
            char *content = NULL;
            int content_len = 0;
            
            if (strcmp(method, "1") == 0) {
                // Type content directly
                printf("\nFilename to save as: ");
                if (!fgets(filename, sizeof(filename), stdin)) continue;
                filename[strcspn(filename, "\n")] = 0;
                
                printf("File content (type your text, then press Enter):\n> ");
                char text_content[BUFFER_SIZE];
                if (!fgets(text_content, sizeof(text_content), stdin)) continue;
                
                content_len = strlen(text_content);
                content = text_content;
                
            } else if (strcmp(method, "2") == 0) {
                // Upload from disk
                printf("\nFile path (on your PC): ");
                char filepath[MAX_PATH];
                if (!fgets(filepath, sizeof(filepath), stdin)) continue;
                filepath[strcspn(filepath, "\n")] = 0;
                
                // Open and read file
                FILE *fp = fopen(filepath, "rb");
                if (!fp) {
                    printf("[ERROR] Cannot open file: %s\n", filepath);
                    continue;
                }
                
                // Get file size
                fseek(fp, 0, SEEK_END);
                content_len = ftell(fp);
                fseek(fp, 0, SEEK_SET);
                
                // Read file
                char *file_content = malloc(content_len);
                if (!file_content) {
                    printf("[ERROR] Memory allocation failed\n");
                    fclose(fp);
                    continue;
                }
                
                fread(file_content, 1, content_len, fp);
                fclose(fp);
                
                content = file_content;
                
                // Extract filename from path
                char *last_slash = strrchr(filepath, '/');
                char *last_backslash = strrchr(filepath, '\\');
                char *base_name = filepath;
                
                if (last_slash && (!last_backslash || last_slash > last_backslash)) {
                    base_name = last_slash + 1;
                } else if (last_backslash) {
                    base_name = last_backslash + 1;
                }
                
                snprintf(filename, sizeof(filename), "%s", base_name);
                printf("Uploading as: %s (%d bytes)\n", filename, content_len);
                
            } else {
                printf("[ERROR] Invalid choice\n");
                continue;
            }
            
            // Send UPLOAD command
            char upload_cmd[BUFFER_SIZE];
            snprintf(upload_cmd, sizeof(upload_cmd), "UPLOAD %s %d\n", filename, content_len);
            write(g_socket, upload_cmd, strlen(upload_cmd));
            
            // Send file content
            int sent = 0;
            while (sent < content_len) {
                int chunk = write(g_socket, content + sent, content_len - sent);
                if (chunk <= 0) {
                    printf("[ERROR] Failed to send file data\n");
                    break;
                }
                sent += chunk;
            }
            
            // Free allocated memory if we read from disk
            if (strcmp(method, "2") == 0) {
                free(content);
            }
            
            // Get response
            n = protocol_read_line(g_socket, response, sizeof(response));
            if (n > 0 && strcmp(response, RESP_OK) == 0) {
                printf("[SUCCESS] File '%s' uploaded successfully (%d bytes)\n", filename, content_len);
            } else {
                printf("[ERROR] Upload failed: %s\n", response);
            }
            
        } else if (strcmp(input, "3") == 0 || strcasecmp(input, "download") == 0) {
            // DOWNLOAD command
            printf("\n[DOWNLOAD] Download File\n");
            printf("===============================================================\n");
            
            char filename[MAX_FILENAME];
            printf("Filename on server: ");
            if (!fgets(filename, sizeof(filename), stdin)) continue;
            filename[strcspn(filename, "\n")] = 0;
            
            // Send DOWNLOAD command
            char download_cmd[BUFFER_SIZE];
            snprintf(download_cmd, sizeof(download_cmd), "DOWNLOAD %s\n", filename);
            write(g_socket, download_cmd, strlen(download_cmd));
            
            // Get response
            n = protocol_read_line(g_socket, response, sizeof(response));
            if (n > 0 && strncmp(response, RESP_OK, strlen(RESP_OK)) == 0) {
                int file_size = atoi(response + strlen(RESP_OK) + 1);
                printf("Downloading %d bytes...\n", file_size);
                
                char *file_data = malloc(file_size + 1);
                int received = 0;
                while (received < file_size) {
                    int chunk = read(g_socket, file_data + received, file_size - received);
                    if (chunk <= 0) break;
                    received += chunk;
                }
                file_data[received] = '\0';
                
                // Ask where to save
                printf("\nChoose download method:\n");
                printf("  1. Display content on screen\n");
                printf("  2. Save to file on disk\n");
                printf("Choice (1 or 2): ");
                
                char save_method[10];
                if (!fgets(save_method, sizeof(save_method), stdin)) {
                    free(file_data);
                    continue;
                }
                save_method[strcspn(save_method, "\n")] = 0;
                
                if (strcmp(save_method, "1") == 0) {
                    // Display on screen
                    printf("\n========== File Content ==========\n");
                    printf("%s", file_data);
                    if (received > 0 && file_data[received-1] != '\n') printf("\n");
                    printf("==================================\n");
                    printf("[SUCCESS] Downloaded %d bytes\n", received);
                    
                } else if (strcmp(save_method, "2") == 0) {
                    // Save to disk
                    printf("Save to path (press Enter for current dir): ");
                    char save_path[MAX_PATH];
                    if (!fgets(save_path, sizeof(save_path), stdin)) {
                        free(file_data);
                        continue;
                    }
                    save_path[strcspn(save_path, "\n")] = 0;
                    
                    char full_path[MAX_PATH];
                    if (strlen(save_path) == 0) {
                        snprintf(full_path, sizeof(full_path), "%s", filename);
                    } else {
                        snprintf(full_path, sizeof(full_path), "%s/%s", save_path, filename);
                    }
                    
                    FILE *fp = fopen(full_path, "wb");
                    if (!fp) {
                        printf("[ERROR] Cannot create file: %s\n", full_path);
                    } else {
                        fwrite(file_data, 1, received, fp);
                        fclose(fp);
                        printf("[SUCCESS] File saved to: %s (%d bytes)\n", full_path, received);
                    }
                } else {
                    printf("[ERROR] Invalid choice\n");
                }
                
                free(file_data);
            } else {
                printf("[ERROR] Download failed - file not found or error\n");
            }
            
        } else if (strcmp(input, "4") == 0 || strcasecmp(input, "delete") == 0) {
            // DELETE command
            printf("\n[DELETE] Delete File\n");
            printf("===============================================================\n");
            
            char filename[MAX_FILENAME];
            printf("Filename: ");
            if (!fgets(filename, sizeof(filename), stdin)) continue;
            filename[strcspn(filename, "\n")] = 0;
            
            printf("[WARNING] Are you sure? (yes/no): ");
            char confirm[10];
            if (!fgets(confirm, sizeof(confirm), stdin)) continue;
            confirm[strcspn(confirm, "\n")] = 0;
            
            if (strcasecmp(confirm, "yes") != 0 && strcasecmp(confirm, "y") != 0) {
                printf("Cancelled.\n");
                continue;
            }
            
            // Send DELETE command
            char delete_cmd[BUFFER_SIZE];
            snprintf(delete_cmd, sizeof(delete_cmd), "DELETE %s\n", filename);
            write(g_socket, delete_cmd, strlen(delete_cmd));
            
            // Get response
            n = protocol_read_line(g_socket, response, sizeof(response));
            if (n > 0 && strcmp(response, RESP_OK) == 0) {
                printf("[SUCCESS] File '%s' deleted successfully\n", filename);
            } else {
                printf("[ERROR] Delete failed - file not found or error\n");
            }
            
        } else if (strcmp(input, "5") == 0 || strcasecmp(input, "help") == 0) {
            // HELP
            print_help();
            
        } else if (strcmp(input, "6") == 0 || strcasecmp(input, "quit") == 0) {
            // QUIT
            printf("\n[QUIT] Disconnecting from server...\n");
            char quit_cmd[] = "QUIT\n";
            write(g_socket, quit_cmd, strlen(quit_cmd));
            protocol_read_line(g_socket, response, sizeof(response));
            printf("[SUCCESS] Goodbye!\n\n");
            break;
            
        } else if (strcmp(input, "menu") == 0) {
            print_menu();
            
        } else {
            printf("[ERROR] Invalid choice. Type '5' or 'help' for available commands.\n");
        }
    }

    close(g_socket);
    cleanup_networking();
    return EXIT_SUCCESS;
}

