# 🔧 Complete Technical Documentation - Dropbox Clone

## Table of Contents
1. [Project Architecture Overview](#1-project-architecture-overview)
2. [Threading Model](#2-threading-model)
3. [Synchronization Mechanisms](#3-synchronization-mechanisms)
4. [Socket Programming](#4-socket-programming)
5. [File-by-File Breakdown](#5-file-by-file-breakdown)
6. [Function Reference](#6-function-reference)
7. [Data Flow Diagram](#7-data-flow-diagram)
8. [System Calls Used](#8-system-calls-used)

---

## 1. Project Architecture Overview

### 1.1 High-Level Architecture

```
                    ┌─────────────────────────────────┐
                    │      Main Server Thread         │
                    │   (Accepts Connections)         │
                    └────────────┬────────────────────┘
                                 │
                                 ▼
                    ┌─────────────────────────────────┐
                    │      Client Queue               │
                    │   (Thread-Safe FIFO)            │
                    └────────────┬────────────────────┘
                                 │
                ┌────────────────┴────────────────┐
                │                                 │
                ▼                                 ▼
    ┌───────────────────────┐       ┌───────────────────────┐
    │  Client Handler       │       │  Client Handler       │
    │  Thread 1             │  ...  │  Thread N             │
    │  - Authenticate       │       │  - Authenticate       │
    │  - Parse Commands     │       │  - Parse Commands     │
    │  - Read Upload Data   │       │  - Read Upload Data   │
    └───────────┬───────────┘       └───────────┬───────────┘
                │                                 │
                └────────────────┬────────────────┘
                                 ▼
                    ┌─────────────────────────────────┐
                    │       Task Queue                │
                    │   (Thread-Safe FIFO)            │
                    └────────────┬────────────────────┘
                                 │
                ┌────────────────┴────────────────┐
                │                                 │
                ▼                                 ▼
    ┌───────────────────────┐       ┌───────────────────────┐
    │  Worker Thread 1      │       │  Worker Thread M      │
    │  - Upload             │  ...  │  - Upload             │
    │  - Download           │       │  - Download           │
    │  - List               │       │  - List               │
    │  - Delete             │       │  - Delete             │
    └───────────────────────┘       └───────────────────────┘
                │                                 │
                └────────────────┬────────────────┘
                                 ▼
                    ┌─────────────────────────────────┐
                    │      File Storage System        │
                    │   server_data/users/            │
                    └─────────────────────────────────┘
```

### 1.2 Why Dual Thread Pools?

**Separation of Concerns:**
- **Client Handler Threads**: Deal with I/O-bound network operations (reading commands, authentication)
- **Worker Threads**: Deal with CPU/Disk-bound operations (file reading/writing)

**Advantages:**
- **Prevents Blocking**: File operations don't block connection handling
- **Better Scalability**: Can tune each pool independently
- **Resource Management**: Limits concurrent file operations

---

## 2. Threading Model

### 2.1 POSIX Threads (pthread)

**What is pthread?**
- Portable Operating System Interface for threads
- Standard C library for creating and managing threads
- Works on Linux, macOS, Windows (via MinGW)

### 2.2 Thread Creation

**Code Example:**
```c
pthread_t thread_id;
pthread_create(&thread_id, NULL, thread_function, argument);
```

**Parameters:**
1. `pthread_t *thread_id`: Pointer to store thread identifier
2. `const pthread_attr_t *attr`: Thread attributes (NULL = default)
3. `void *(*start_routine)(void *)`: Function to run in thread
4. `void *arg`: Argument to pass to the function

**What happens:**
- OS allocates stack space for new thread
- New thread starts executing `start_routine`
- Original thread continues executing (returns immediately)

### 2.3 Thread Lifecycle

```
┌─────────────┐
│   CREATED   │ ← pthread_create()
└──────┬──────┘
       │
       ▼
┌─────────────┐
│   RUNNING   │ ← Executing thread_function
└──────┬──────┘
       │
       ▼
┌─────────────┐
│  BLOCKED    │ ← Waiting on mutex/condition variable
└──────┬──────┘
       │
       ▼
┌─────────────┐
│   EXITED    │ ← return from thread_function
└──────┬──────┘
       │
       ▼
┌─────────────┐
│   JOINED    │ ← pthread_join() cleans up
└─────────────┘
```

### 2.4 Thread Joining

**Code:**
```c
pthread_join(thread_id, NULL);
```

**What it does:**
- **Blocks** the calling thread until `thread_id` finishes
- Retrieves return value (if needed)
- **Cleans up** thread resources
- Prevents "zombie threads"

**Why it's important:**
- Without join, thread resources leak
- Parent must wait for children before exiting

---

## 3. Synchronization Mechanisms

### 3.1 Mutex (Mutual Exclusion)

**Purpose:** Protect shared data from race conditions

**Declaration:**
```c
pthread_mutex_t mutex;
```

**Initialization:**
```c
pthread_mutex_init(&mutex, NULL);
```

**Lock/Unlock:**
```c
pthread_mutex_lock(&mutex);    // Wait if already locked
// Critical section - only one thread here at a time
pthread_mutex_unlock(&mutex);  // Release lock
```

**How It Works:**
1. Thread calls `lock()` → Tries to acquire mutex
2. If mutex is available → Thread gets it, proceeds
3. If mutex is locked → Thread **blocks** (sleeps) until available
4. Thread calls `unlock()` → Releases mutex, wakes one waiting thread

**Example from queue.c:**
```c
pthread_mutex_lock(&queue->mutex);  // Enter critical section

// Only one thread can execute this at a time!
queue->size++;
queue->tail->next = node;

pthread_mutex_unlock(&queue->mutex);  // Exit critical section
```

**Why Needed:**
Without mutex, two threads could do this simultaneously:
```
Thread 1: Read size = 5
Thread 2: Read size = 5
Thread 1: Write size = 6
Thread 2: Write size = 6  ← WRONG! Should be 7
```

### 3.2 Condition Variables

**Purpose:** Signal between threads when conditions change

**Declaration:**
```c
pthread_cond_t cond;
```

**Wait (Block until signaled):**
```c
pthread_mutex_lock(&mutex);
while (condition_not_met) {
    pthread_cond_wait(&cond, &mutex);  // Atomically unlock and wait
}
// Condition is now met
pthread_mutex_unlock(&mutex);
```

**Signal (Wake one thread):**
```c
pthread_mutex_lock(&mutex);
condition_met = true;
pthread_cond_signal(&cond);  // Wake one waiting thread
pthread_mutex_unlock(&mutex);
```

**Broadcast (Wake all threads):**
```c
pthread_cond_broadcast(&cond);  // Wake ALL waiting threads
```

**How It Works:**

1. `pthread_cond_wait(&cond, &mutex)`:
   - **Atomically** unlocks mutex
   - Puts thread to sleep on condition variable
   - When woken up, **re-locks** mutex before returning

2. `pthread_cond_signal(&cond)`:
   - Wakes up **one** thread waiting on condition
   - Woken thread re-acquires mutex

3. `pthread_cond_broadcast(&cond)`:
   - Wakes up **all** threads waiting on condition
   - Used for shutdown signals

**Example from queue.c:**
```c
int queue_pop(Queue *queue) {
    pthread_mutex_lock(&queue->mutex);
    
    // Wait while queue is empty
    while (queue->size == 0 && !queue->shutdown) {
        pthread_cond_wait(&queue->cond_not_empty, &queue->mutex);
        // Thread sleeps here, releases mutex
        // When signaled, wakes up and re-acquires mutex
    }
    
    // Now we have data or shutdown signal
    if (queue->shutdown && queue->size == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return NULL;
    }
    
    void *data = queue->head->data;
    queue->head = queue->head->next;
    queue->size--;
    
    pthread_cond_signal(&queue->cond_not_full);  // Wake waiting pushers
    pthread_mutex_unlock(&queue->mutex);
    
    return data;
}
```

**Why Use Condition Variables?**

Without them, you'd need busy-waiting (wastes CPU):
```c
// BAD - Busy waiting
while (queue_is_empty(queue)) {
    // Spin forever, burning CPU cycles
}
```

With condition variables:
```c
// GOOD - Thread sleeps, OS can run other threads
pthread_cond_wait(&cond, &mutex);
```

---

## 4. Socket Programming

### 4.1 What is a Socket?

**Definition:** An endpoint for sending/receiving data across a network

**Think of it as:**
- A "phone line" between two programs
- Has an address (IP + Port)
- Can send and receive bytes

### 4.2 Socket Creation

**Code:**
```c
int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
```

**Parameters:**
1. `AF_INET`: Address Family = IPv4
2. `SOCK_STREAM`: Connection-oriented TCP (vs SOCK_DGRAM = UDP)
3. `0`: Protocol (0 = default for SOCK_STREAM = TCP)

**Returns:**
- File descriptor (integer) representing the socket
- -1 on error

**What happens:**
- OS allocates kernel resources for socket
- Returns a "handle" (file descriptor) to access it

### 4.3 Server Socket Setup

**Step 1: Bind to Address**
```c
struct sockaddr_in address;
address.sin_family = AF_INET;           // IPv4
address.sin_addr.s_addr = INADDR_ANY;   // Listen on all interfaces (0.0.0.0)
address.sin_port = htons(8888);         // Port 8888 (network byte order)

bind(socket_fd, (struct sockaddr*)&address, sizeof(address));
```

**`htons()` - Host TO Network Short:**
- Converts 16-bit port from host byte order to network byte order
- Network = Big Endian (most significant byte first)
- Host = CPU-dependent (x86 = Little Endian)
- Example: 8888 (0x22B8) → might become 0xB822

**Step 2: Listen for Connections**
```c
listen(socket_fd, MAX_CLIENTS);
```

**Parameters:**
- `socket_fd`: Socket to listen on
- `backlog`: Max pending connections queue (100)

**What happens:**
- Socket goes into "listening" mode
- OS can queue up to `backlog` connection requests

**Step 3: Accept Connections**
```c
struct sockaddr_in client_addr;
socklen_t addr_len = sizeof(client_addr);
int client_fd = accept(socket_fd, (struct sockaddr*)&client_addr, &addr_len);
```

**What happens:**
1. **Blocks** until a client connects
2. When client connects:
   - Creates a **new socket** for that specific client
   - Original socket keeps listening
   - Returns new socket file descriptor
3. `client_addr` filled with client's IP and port

**This is key:** One listening socket, many client sockets!

```
Listening Socket (fd=3)
    │
    ├──> Client Socket (fd=4) → Client A
    ├──> Client Socket (fd=5) → Client B
    └──> Client Socket (fd=6) → Client C
```

### 4.4 Client Socket Setup

**Step 1: Create Socket**
```c
int sock = socket(AF_INET, SOCK_STREAM, 0);
```

**Step 2: Connect to Server**
```c
struct sockaddr_in server_addr;
server_addr.sin_family = AF_INET;
server_addr.sin_port = htons(8888);
inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
```

**`inet_pton()` - Internet Presentation TO Network:**
- Converts "127.0.0.1" string to binary IP address
- Stores in `server_addr.sin_addr`

### 4.5 Sending Data

**Code:**
```c
char message[] = "Hello";
int sent = send(socket_fd, message, strlen(message), 0);
// Or on POSIX: write(socket_fd, message, strlen(message));
```

**What happens:**
1. Data copied from user space to kernel space
2. TCP breaks into packets if needed
3. Packets sent over network
4. Returns number of bytes **queued for sending** (not necessarily sent!)

**Partial Sends:**
```c
size_t total_sent = 0;
while (total_sent < data_size) {
    int sent = send(socket_fd, data + total_sent, data_size - total_sent, 0);
    if (sent <= 0) break;  // Error or connection closed
    total_sent += sent;
}
```

### 4.6 Receiving Data

**Code:**
```c
char buffer[1024];
int received = recv(socket_fd, buffer, sizeof(buffer), 0);
// Or on POSIX: read(socket_fd, buffer, sizeof(buffer));
```

**Returns:**
- `> 0`: Number of bytes received
- `0`: Connection closed by peer
- `-1`: Error

**What happens:**
1. **Blocks** until data arrives (or timeout/error)
2. Copies data from kernel buffer to user buffer
3. Returns how many bytes copied

**Important:** May receive less than requested!
```c
// Expecting 1000 bytes, might only get 100
int received = recv(fd, buffer, 1000, 0);  // Could return 100!
```

### 4.7 Closing Sockets

**Code:**
```c
close(socket_fd);  // POSIX
closesocket(socket_fd);  // Windows
```

**What happens:**
1. TCP sends FIN packet (graceful close)
2. Waits for peer acknowledgment
3. Releases kernel resources
4. File descriptor freed

---

## 5. File-by-File Breakdown

### 5.1 `main.c` - Server Entry Point

**Purpose:** Initialize server, create thread pools, accept connections

**Key Functions:**

#### `init_networking()`
```c
#ifdef _WIN32
    WSADATA wsa_data;
    WSAStartup(MAKEWORD(2, 2), &wsa_data);  // Initialize Winsock
#endif
```
- **Windows only**: Must call before using sockets
- Loads Winsock DLL
- MAKEWORD(2, 2) = Request Winsock version 2.2

#### `create_server_socket(port)`
```c
int server_fd = socket(AF_INET, SOCK_STREAM, 0);
```
1. **Creates socket**
2. **Sets SO_REUSEADDR**: Allows immediate reuse of port after crash
3. **Binds to port**
4. **Listens for connections**

**SO_REUSEADDR Explanation:**
```c
int opt = 1;
setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
```
- Without this: After server stops, port stays "in use" for 60 seconds (TIME_WAIT)
- With this: Can restart server immediately

#### `main()` - Main Loop
```c
while (g_running) {
    int client_fd = accept(g_server_socket, ...);  // BLOCKS here
    
    // Create ClientInfo
    ClientInfo *client = malloc(sizeof(ClientInfo));
    client->client_fd = client_fd;
    
    // Push to queue (client handlers will process it)
    queue_push(g_client_queue, client);
}
```

**Signal Handling:**
```c
signal(SIGINT, signal_handler);  // Ctrl+C
signal(SIGTERM, signal_handler); // kill command
```
- When signal received → `signal_handler()` called
- Sets `g_running = false`
- Accept loop exits
- Cleanup begins

---

### 5.2 `queue.c` - Thread-Safe Queue

**Purpose:** Producer-consumer queue with blocking operations

#### Data Structure
```c
typedef struct QueueNode {
    void *data;              // Payload (ClientInfo* or Task*)
    struct QueueNode *next;  // Next node in linked list
} QueueNode;

typedef struct {
    QueueNode *head;         // Front of queue
    QueueNode *tail;         // Back of queue
    int size;                // Current size
    int max_size;            // Max capacity (0 = unlimited)
    pthread_mutex_t mutex;   // Protects all fields
    pthread_cond_t cond_not_empty;  // Signals: "queue has data"
    pthread_cond_t cond_not_full;   // Signals: "queue has space"
    bool shutdown;           // Shutdown flag
} Queue;
```

#### `queue_push()` - Add Item
```c
int queue_push(Queue *queue, void *data) {
    pthread_mutex_lock(&queue->mutex);  // LOCK
    
    // Wait while full
    while (queue->max_size > 0 && queue->size >= queue->max_size) {
        pthread_cond_wait(&queue->cond_not_full, &queue->mutex);
        // Releases mutex, sleeps, re-acquires mutex when woken
    }
    
    if (queue->shutdown) {
        pthread_mutex_unlock(&queue->mutex);
        return -1;
    }
    
    // Create node
    QueueNode *node = malloc(sizeof(QueueNode));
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
    
    pthread_cond_signal(&queue->cond_not_empty);  // Wake a popper
    pthread_mutex_unlock(&queue->mutex);  // UNLOCK
    
    return 0;
}
```

**Why `while` instead of `if`?**
```c
// WRONG
if (queue->size == 0) {
    pthread_cond_wait(...);
}

// CORRECT
while (queue->size == 0) {
    pthread_cond_wait(...);
}
```
- **Spurious wakeups**: Thread can wake up even without signal
- **Multiple waiters**: Two threads wake, one consumes item, other must re-check

#### `queue_pop()` - Remove Item
```c
void* queue_pop(Queue *queue) {
    pthread_mutex_lock(&queue->mutex);
    
    // Wait while empty
    while (queue->size == 0 && !queue->shutdown) {
        pthread_cond_wait(&queue->cond_not_empty, &queue->mutex);
    }
    
    // Check shutdown
    if (queue->shutdown && queue->size == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return NULL;  // Exit signal
    }
    
    // Remove from queue
    QueueNode *node = queue->head;
    void *data = node->data;
    queue->head = node->next;
    
    if (!queue->head) {
        queue->tail = NULL;  // Queue is now empty
    }
    
    queue->size--;
    free(node);
    
    pthread_cond_signal(&queue->cond_not_full);  // Wake a pusher
    pthread_mutex_unlock(&queue->mutex);
    
    return data;
}
```

---

### 5.3 `client_pool.c` - Client Handler Threads

**Purpose:** Handle client connections, authentication, command parsing

#### Thread Function
```c
static void* client_handler_thread(void *arg) {
    while (!pool->shutdown) {
        // 1. Pop client from queue (BLOCKS here)
        ClientInfo *client = queue_pop(pool->client_queue);
        if (!client) break;  // Shutdown
        
        // 2. Read AUTH command
        char buffer[BUFFER_SIZE];
        protocol_read_line(client->client_fd, buffer, sizeof(buffer));
        
        // 3. Parse: "AUTH username password"
        char *cmd = strtok(buffer, " ");
        char *username = strtok(NULL, " ");
        char *password = strtok(NULL, " ");
        
        // 4. Authenticate
        if (!protocol_authenticate(username, password)) {
            protocol_send_response(client->client_fd, "AUTH_FAIL");
            close(client->client_fd);
            continue;
        }
        
        protocol_send_response(client->client_fd, "AUTH_OK");
        
        // 5. Command loop
        while (!pool->shutdown) {
            protocol_read_line(client->client_fd, buffer, sizeof(buffer));
            
            // Parse command and create task
            Task *task = NULL;
            protocol_parse_command(buffer, username, client->client_fd, &task);
            
            // Special handling for UPLOAD
            if (task->type == TASK_UPLOAD) {
                // Read file data NOW (before worker gets it)
                void *data = malloc(task->file_size);
                read(client->client_fd, data, task->file_size);
                task->data = data;
            }
            
            // Push task to worker queue
            queue_push(pool->task_queue, task);
        }
        
        close(client->client_fd);
    }
    return NULL;
}
```

**Why Read Upload Data Here?**

**Problem if worker reads:**
```
Time 1: Client sends "UPLOAD file.txt 100\n" + 100 bytes
Time 2: Client handler creates task, goes back to reading next command
Time 3: Worker thread tries to read 100 bytes from socket
Time 4: Client handler already read those bytes thinking they're a command!
```

**Solution:**
- Client handler reads upload data immediately
- Attaches to task
- Worker just saves the data (no socket I/O)

---

### 5.4 `worker_pool.c` - Worker Threads

**Purpose:** Execute file operations (upload, download, list, delete)

#### Thread Function
```c
static void* worker_thread(void *arg) {
    while (!pool->shutdown) {
        // 1. Pop task from queue (BLOCKS here)
        Task *task = queue_pop(pool->task_queue);
        if (!task) break;  // Shutdown
        
        // 2. Process based on type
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
        }
        
        // 3. Cleanup
        task_destroy(task);
    }
    return NULL;
}
```

#### `process_upload()`
```c
static int process_upload(Task *task) {
    // Data already in task->data (read by client handler)
    if (!task->data) {
        protocol_send_response(task->client_fd, "ERROR");
        return -1;
    }
    
    // Save to: server_data/users/{username}/{filename}
    storage_save_file(task->username, task->filename, 
                      task->data, task->file_size);
    
    protocol_send_response(task->client_fd, "OK");
    return 0;
}
```

#### `process_download()`
```c
static int process_download(Task *task) {
    void *data = NULL;
    size_t size = 0;
    
    // Load from disk
    storage_load_file(task->username, task->filename, &data, &size);
    
    // Send response: "OK 1234"
    char response[BUFFER_SIZE];
    snprintf(response, sizeof(response), "OK %zu", size);
    protocol_send_response(task->client_fd, response);
    
    // Send file data
    send(task->client_fd, data, size, 0);
    
    free(data);
    return 0;
}
```

---

### 5.5 `storage.c` - File Operations

#### `storage_save_file()`
```c
int storage_save_file(const char *username, const char *filename,
                      const void *data, size_t size) {
    // Build path: "server_data/users/alice/file.txt"
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s/%s", 
             USERS_DIR, username, filename);
    
    // Open file for writing (binary mode)
    FILE *fp = fopen(filepath, "wb");
    if (!fp) return -1;
    
    // Write data
    size_t written = fwrite(data, 1, size, fp);
    fclose(fp);
    
    if (written != size) return -1;
    return 0;
}
```

**`fopen()` modes:**
- `"r"`: Read text
- `"w"`: Write text (creates/truncates)
- `"a"`: Append text
- `"rb"`: Read binary
- `"wb"`: Write binary
- `"ab"`: Append binary
- `"r+"`: Read/write text (must exist)
- `"w+"`: Read/write text (creates/truncates)
- `"a+"`: Read/append text

**Binary vs Text:**
- Text mode: Converts `\n` to `\r\n` on Windows
- Binary mode: No conversion, exact bytes

#### `storage_load_file()`
```c
int storage_load_file(const char *username, const char *filename,
                      void **data_out, size_t *size_out) {
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s/%s", 
             USERS_DIR, username, filename);
    
    FILE *fp = fopen(filepath, "rb");
    if (!fp) return -1;
    
    // Get file size
    fseek(fp, 0, SEEK_END);      // Move to end
    long file_size = ftell(fp);   // Get position (= size)
    fseek(fp, 0, SEEK_SET);      // Move back to start
    
    // Allocate buffer
    void *buffer = malloc(file_size);
    if (!buffer) {
        fclose(fp);
        return -1;
    }
    
    // Read entire file
    size_t read_bytes = fread(buffer, 1, file_size, fp);
    fclose(fp);
    
    if (read_bytes != file_size) {
        free(buffer);
        return -1;
    }
    
    *data_out = buffer;
    *size_out = file_size;
    return 0;
}
```

**`fseek()` whence parameters:**
- `SEEK_SET`: From beginning of file
- `SEEK_CUR`: From current position
- `SEEK_END`: From end of file

**`ftell()`:**
- Returns current file position (byte offset from start)
- After `fseek(fp, 0, SEEK_END)`, `ftell()` returns file size

---

### 5.6 `protocol.c` - Protocol Handling

#### `protocol_read_line()` - Read Until '\n'
```c
int protocol_read_line(int fd, char *buffer, size_t size) {
    size_t pos = 0;
    while (pos < size - 1) {
        char c;
        int n = recv(fd, &c, 1, 0);  // Read ONE byte
        
        if (n < 0) return -1;   // Error
        if (n == 0) break;      // Connection closed
        
        if (c == '\n') break;   // End of line
        if (c != '\r') {        // Skip carriage return
            buffer[pos++] = c;
        }
    }
    
    buffer[pos] = '\0';  // Null terminate
    return pos;
}
```

**Why read one byte at a time?**
- Simple line protocol
- Alternative: buffered reading (more complex but faster)

#### `protocol_authenticate()` - Password Verification
```c
bool protocol_authenticate(const char *username, const char *password) {
    // Open password file: "server_data/passwords.txt"
    FILE *fp = fopen("server_data/passwords.txt", "a+");
    // "a+" = Read/append, create if doesn't exist
    
    // Search for user
    char line[256];
    bool user_found = false;
    bool authenticated = false;
    
    while (fgets(line, sizeof(line), fp)) {
        char stored_user[64];
        char stored_pass[64];
        
        // Parse: "username:password\n"
        if (sscanf(line, "%63[^:]:%63s", stored_user, stored_pass) == 2) {
            if (strcmp(stored_user, username) == 0) {
                user_found = true;
                // Check password
                if (strcmp(stored_pass, password) == 0) {
                    authenticated = true;
                }
                break;
            }
        }
    }
    
    // First-time user? Register them
    if (!user_found) {
        fprintf(fp, "%s:%s\n", username, password);
        fflush(fp);  // Force write to disk
        authenticated = true;
    }
    
    fclose(fp);
    return authenticated;
}
```

**`sscanf()` format `%63[^:]`:**
- `%63`: Read max 63 characters
- `[^:]`: Character class = anything except ':'
- Result: Read until ':' character

**`fflush()`:**
- Forces buffered data to be written to disk
- Without it, data stays in memory buffer
- Important for password file (need immediate write)

---

### 5.7 `client.c` - Client Application

#### Main Loop
```c
int main() {
    // 1. Connect to server
    int sock = connect_to_server("127.0.0.1", 8888);
    
    // 2. Authenticate
    char username[64], password[64];
    printf("Username: ");
    fgets(username, sizeof(username), stdin);
    printf("Password: ");
    fgets(password, sizeof(password), stdin);
    
    // Send: "AUTH username password\n"
    char auth_cmd[256];
    snprintf(auth_cmd, sizeof(auth_cmd), "AUTH %s %s\n", username, password);
    send(sock, auth_cmd, strlen(auth_cmd), 0);
    
    // Receive response
    char response[256];
    protocol_read_line(sock, response, sizeof(response));
    
    if (strcmp(response, "AUTH_OK") != 0) {
        printf("Authentication failed!\n");
        return 1;
    }
    
    // 3. Command loop
    while (1) {
        printf("Enter choice (1-6): ");
        char input[256];
        fgets(input, sizeof(input), stdin);
        
        if (strcmp(input, "1") == 0) {  // LIST
            send(sock, "LIST\n", 5, 0);
            // ... handle response
        }
        else if (strcmp(input, "2") == 0) {  // UPLOAD
            // ... handle upload
        }
        // ... other commands
    }
    
    close(sock);
    return 0;
}
```

---

## 6. Function Reference

### 6.1 Standard C Functions

#### Memory Management
```c
void* malloc(size_t size);
```
- Allocates `size` bytes of memory
- Returns pointer to allocated memory
- Returns NULL if allocation fails
- Memory is **uninitialized** (contains garbage)

```c
void free(void *ptr);
```
- Deallocates memory pointed to by `ptr`
- `ptr` must be from malloc/calloc/realloc
- After free, pointer is invalid (don't use!)

#### String Functions
```c
size_t strlen(const char *str);
```
- Returns length of string (excluding null terminator)
- Counts until '\0'

```c
char* strcpy(char *dest, const char *src);
```
- Copies src to dest
- **DANGEROUS**: No bounds checking
- Can overflow dest buffer

```c
char* strncpy(char *dest, const char *src, size_t n);
```
- Copies at most n characters
- **SAFER** than strcpy
- May not null-terminate if src >= n characters

```c
int strcmp(const char *s1, const char *s2);
```
- Compares two strings lexicographically
- Returns: 0 if equal, <0 if s1 < s2, >0 if s1 > s2

```c
char* strtok(char *str, const char *delim);
```
- Splits string by delimiter
- First call: `strtok(str, delim)` returns first token
- Subsequent calls: `strtok(NULL, delim)` returns next token
- **Modifies original string** (replaces delimiters with '\0')

Example:
```c
char str[] = "UPLOAD file.txt 100";
char *cmd = strtok(str, " ");      // "UPLOAD"
char *filename = strtok(NULL, " "); // "file.txt"
char *size = strtok(NULL, " ");     // "100"
```

```c
int snprintf(char *str, size_t size, const char *format, ...);
```
- Like printf, but writes to string
- At most `size-1` characters (reserves 1 for '\0')
- Returns number of characters that would be written (excluding '\0')
- **SAFE**: Never overflows buffer

```c
int sscanf(const char *str, const char *format, ...);
```
- Like scanf, but reads from string
- Returns number of successfully parsed items

#### File I/O
```c
FILE* fopen(const char *path, const char *mode);
```
- Opens file at `path` with `mode`
- Returns FILE pointer (file handle)
- Returns NULL on error

```c
int fclose(FILE *stream);
```
- Closes file
- Flushes any buffered data
- Returns 0 on success, EOF on error

```c
size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream);
```
- Reads `nmemb` items of `size` bytes each
- Returns number of items read (may be less than nmemb!)

```c
size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream);
```
- Writes `nmemb` items of `size` bytes each
- Returns number of items written

```c
int fseek(FILE *stream, long offset, int whence);
```
- Moves file position
- `whence`: SEEK_SET, SEEK_CUR, or SEEK_END

```c
long ftell(FILE *stream);
```
- Returns current file position

```c
int fflush(FILE *stream);
```
- Flushes output buffer to disk
- Important for writes that need to be immediate

#### Console I/O
```c
int printf(const char *format, ...);
```
- Prints to stdout (console)
- Returns number of characters printed

```c
int fprintf(FILE *stream, const char *format, ...);
```
- Prints to file stream
- `fprintf(stdout, ...)` = `printf(...)`
- `fprintf(stderr, ...)` = error output

```c
char* fgets(char *s, int size, FILE *stream);
```
- Reads line from stream into s
- Reads until newline or size-1 characters
- **Includes newline in result**
- Returns s on success, NULL on EOF/error

### 6.2 Socket Functions

#### `socket()`
```c
int socket(int domain, int type, int protocol);
```
- Creates socket
- `domain`: AF_INET (IPv4), AF_INET6 (IPv6)
- `type`: SOCK_STREAM (TCP), SOCK_DGRAM (UDP)
- `protocol`: 0 (default)

#### `bind()`
```c
int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
```
- Associates socket with address (IP + Port)
- Server must bind before listen

#### `listen()`
```c
int listen(int sockfd, int backlog);
```
- Marks socket as passive (accepting connections)
- `backlog`: Max pending connections

#### `accept()`
```c
int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
```
- **Blocks** until client connects
- Returns new socket for that client
- Original socket continues listening

#### `connect()`
```c
int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
```
- Client connects to server
- Performs TCP 3-way handshake

#### `send()` / `recv()`
```c
ssize_t send(int sockfd, const void *buf, size_t len, int flags);
ssize_t recv(int sockfd, void *buf, size_t len, int flags);
```
- Send/receive data
- May send/receive less than requested!
- `flags`: Usually 0

#### `close()` / `closesocket()`
```c
int close(int fd);              // POSIX
int closesocket(SOCKET s);      // Windows
```
- Closes socket
- Sends TCP FIN packet

### 6.3 pthread Functions

#### `pthread_create()`
```c
int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                   void *(*start_routine)(void *), void *arg);
```
- Creates new thread
- `thread`: Output - thread ID
- `attr`: Thread attributes (NULL = default)
- `start_routine`: Function to run
- `arg`: Argument to pass to function

#### `pthread_join()`
```c
int pthread_join(pthread_t thread, void **retval);
```
- Waits for thread to finish
- `retval`: Output - thread's return value

#### `pthread_mutex_init()`
```c
int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr);
```
- Initializes mutex
- `attr`: NULL = default

#### `pthread_mutex_lock()`
```c
int pthread_mutex_lock(pthread_mutex_t *mutex);
```
- Acquires mutex
- **Blocks** if already locked

#### `pthread_mutex_unlock()`
```c
int pthread_mutex_unlock(pthread_mutex_t *mutex);
```
- Releases mutex
- Wakes one waiting thread

#### `pthread_cond_init()`
```c
int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr);
```
- Initializes condition variable

#### `pthread_cond_wait()`
```c
int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex);
```
- **Atomically** unlocks mutex and waits
- When woken, re-locks mutex before returning

#### `pthread_cond_signal()`
```c
int pthread_cond_signal(pthread_cond_t *cond);
```
- Wakes **one** waiting thread

#### `pthread_cond_broadcast()`
```c
int pthread_cond_broadcast(pthread_cond_t *cond);
```
- Wakes **all** waiting threads

---

## 7. Data Flow Diagram

### Upload Flow

```
┌─────────┐
│ Client  │
└────┬────┘
     │ 1. Send "UPLOAD file.txt 100\n"
     │ 2. Send 100 bytes of data
     ▼
┌──────────────────┐
│  Client Handler  │
│    Thread        │
└────┬─────────────┘
     │ 3. Read "UPLOAD file.txt 100\n"
     │ 4. Parse command
     │ 5. Read 100 bytes from socket
     │ 6. Create Task with data
     ▼
┌──────────────────┐
│   Task Queue     │
└────┬─────────────┘
     │ 7. Task pushed to queue
     ▼
┌──────────────────┐
│  Worker Thread   │
└────┬─────────────┘
     │ 8. Pop task from queue
     │ 9. Call storage_save_file()
     ▼
┌──────────────────┐
│  File System     │
│  server_data/... │
└────┬─────────────┘
     │ 10. File written to disk
     ▼
┌──────────────────┐
│  Worker Thread   │
└────┬─────────────┘
     │ 11. Send "OK\n" to client
     ▼
┌─────────┐
│ Client  │ 12. Receive "OK"
└─────────┘
```

### Download Flow

```
┌─────────┐
│ Client  │ 1. Send "DOWNLOAD file.txt\n"
└────┬────┘
     ▼
┌──────────────────┐
│  Client Handler  │ 2. Parse command
│    Thread        │ 3. Create Task
└────┬─────────────┘
     ▼
┌──────────────────┐
│   Task Queue     │
└────┬─────────────┘
     ▼
┌──────────────────┐
│  Worker Thread   │ 4. Pop task
└────┬─────────────┘
     │ 5. Call storage_load_file()
     ▼
┌──────────────────┐
│  File System     │ 6. Read from disk
└────┬─────────────┘
     ▼
┌──────────────────┐
│  Worker Thread   │ 7. Send "OK 100\n"
└────┬─────────────┘ 8. Send 100 bytes
     ▼
┌─────────┐
│ Client  │ 9. Receive size + data
└─────────┘
```

---

## 8. System Calls Used

### 8.1 What is a System Call?

**Definition:** Request to OS kernel to perform privileged operation

**User Space vs Kernel Space:**
```
┌─────────────────────────────────────┐
│        User Space                   │
│  ┌──────────────────────────────┐  │
│  │  Your Program                │  │
│  │  socket(), read(), malloc()  │  │
│  └───────────┬──────────────────┘  │
│              │ System Call          │
├──────────────┼──────────────────────┤
│  Kernel Space│                      │
│  ┌───────────▼──────────────────┐  │
│  │  Operating System Kernel     │  │
│  │  - Manage memory             │  │
│  │  - Handle I/O                │  │
│  │  - Schedule threads          │  │
│  └──────────────────────────────┘  │
└─────────────────────────────────────┘
```

### 8.2 Common System Calls in This Project

| System Call | Category | Purpose |
|-------------|----------|---------|
| `socket()` | Network | Create socket |
| `bind()` | Network | Bind socket to address |
| `listen()` | Network | Listen for connections |
| `accept()` | Network | Accept client connection |
| `connect()` | Network | Connect to server |
| `send()`/`recv()` | Network | Send/receive data |
| `close()` | I/O | Close file descriptor |
| `open()` | I/O | Open file |
| `read()` | I/O | Read from file/socket |
| `write()` | I/O | Write to file/socket |
| `malloc()` | Memory | Allocate memory |
| `free()` | Memory | Free memory |
| `pthread_create()` | Thread | Create thread |
| `pthread_join()` | Thread | Wait for thread |
| `pthread_mutex_lock()` | Sync | Lock mutex |

### 8.3 How System Calls Work

```
1. Your code calls: socket(AF_INET, SOCK_STREAM, 0)

2. Library (libc) wraps in system call:
   - Puts arguments in registers
   - Executes special CPU instruction (syscall/int 0x80)
   
3. CPU switches to kernel mode:
   - Saves user state
   - Jumps to kernel code
   
4. Kernel executes request:
   - Validates parameters
   - Allocates kernel resources
   - Updates kernel data structures
   
5. Kernel returns to user mode:
   - Returns file descriptor (e.g., 3)
   - Restores user state
   
6. Your code continues with fd = 3
```

**Cost:** System calls are expensive (~100-1000 CPU cycles)

**Why?** Mode switch, context save/restore, kernel execution

---

## 9. Memory Management

### 9.1 Memory Layout

```
High Address
┌──────────────────┐
│     Stack        │ ← Local variables, function calls
│    (grows down)  │   pthread stacks for each thread
├──────────────────┤
│       ↓          │
│                  │
│       ↑          │
├──────────────────┤
│     Heap         │ ← malloc() allocations
│    (grows up)    │   Task*, ClientInfo*, file buffers
├──────────────────┤
│  Uninitialized   │ ← Global variables (BSS)
│      Data        │
├──────────────────┤
│   Initialized    │ ← Initialized globals, constants
│      Data        │
├──────────────────┤
│      Code        │ ← Program instructions
└──────────────────┘
Low Address
```

### 9.2 Memory Leaks

**Example Leak:**
```c
void bad_function() {
    Task *task = malloc(sizeof(Task));
    // ... use task ...
    // FORGOT to free(task) !
    // Memory leaked - can't be recovered
}
```

**Fixed:**
```c
void good_function() {
    Task *task = malloc(sizeof(Task));
    // ... use task ...
    free(task);  // ✓ Memory released
}
```

**In This Project:**
- Tasks created → freed after processing
- ClientInfo created → freed after disconnect
- File buffers allocated → freed after upload/download
- Queue nodes allocated → freed when queue destroyed

---

## 10. Race Conditions Examples

### 10.1 What is a Race Condition?

**Definition:** When output depends on timing of uncontrollable events (thread scheduling)

**Example: Bank Account**

```c
// Shared variable
int balance = 100;

// Thread A: Deposit 50
void deposit() {
    int temp = balance;  // Read: 100
    temp = temp + 50;    // Calculate: 150
    balance = temp;      // Write: 150
}

// Thread B: Deposit 30
void deposit() {
    int temp = balance;  // Read: 100
    temp = temp + 30;    // Calculate: 130
    balance = temp;      // Write: 130
}
```

**Timeline (Race Condition):**
```
Time 0: balance = 100

Time 1: Thread A reads balance (100)
Time 2: Thread B reads balance (100)  ← Both read old value!
Time 3: Thread A calculates (100 + 50 = 150)
Time 4: Thread B calculates (100 + 30 = 130)
Time 5: Thread A writes 150
Time 6: Thread B writes 130  ← Overwrites A's update!

Final: balance = 130  (WRONG! Should be 180)
```

**Fixed with Mutex:**
```c
pthread_mutex_t mutex;
int balance = 100;

void deposit(int amount) {
    pthread_mutex_lock(&mutex);    // LOCK
    int temp = balance;
    temp = temp + amount;
    balance = temp;
    pthread_mutex_unlock(&mutex);  // UNLOCK
}

// Now only one thread can execute at a time
// Thread B waits at lock until Thread A unlocks
// Final: balance = 180 ✓
```

### 10.2 Race Conditions in This Project (Prevented)

#### Queue Size
```c
// WITHOUT MUTEX - RACE CONDITION
queue->size++;

// Two threads could:
// Thread 1: Read size = 5
// Thread 2: Read size = 5
// Thread 1: Write size = 6
// Thread 2: Write size = 6  ← WRONG!

// WITH MUTEX - CORRECT
pthread_mutex_lock(&queue->mutex);
queue->size++;
pthread_mutex_unlock(&queue->mutex);
```

#### File Descriptor Close
```c
// WITHOUT PROTECTION
if (client->fd > 0) {
    close(client->fd);
}
// Thread A checks fd > 0: true
// Thread B closes fd
// Thread A tries to close fd: ERROR (already closed!)

// WITH PROTECTION (in our code)
// Each client handled by one thread only
// No sharing of client objects
```

---

## 11. Deadlock

### 11.1 What is Deadlock?

**Definition:** Two or more threads waiting for each other forever

**Example:**
```c
pthread_mutex_t mutex_A, mutex_B;

// Thread 1
pthread_mutex_lock(&mutex_A);
pthread_mutex_lock(&mutex_B);  // Waits for B
pthread_mutex_unlock(&mutex_B);
pthread_mutex_unlock(&mutex_A);

// Thread 2
pthread_mutex_lock(&mutex_B);
pthread_mutex_lock(&mutex_A);  // Waits for A
pthread_mutex_unlock(&mutex_A);
pthread_mutex_unlock(&mutex_B);

// DEADLOCK:
// Thread 1 holds A, wants B
// Thread 2 holds B, wants A
// Both wait forever!
```

### 11.2 Deadlock Prevention

**Rule: Always acquire locks in same order**

```c
// CORRECT
// Thread 1
pthread_mutex_lock(&mutex_A);
pthread_mutex_lock(&mutex_B);
...
pthread_mutex_unlock(&mutex_B);
pthread_mutex_unlock(&mutex_A);

// Thread 2
pthread_mutex_lock(&mutex_A);  // Same order!
pthread_mutex_lock(&mutex_B);
...
pthread_mutex_unlock(&mutex_B);
pthread_mutex_unlock(&mutex_A);
```

**In This Project:**
- Each queue has ONE mutex
- No nested locking (one lock at a time)
- No circular wait → No deadlock possible

---

## 12. Project Compilation

### 12.1 Makefile Explanation

```makefile
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -pthread -I./include
LDFLAGS = -pthread -lws2_32
```

**Flags:**
- `-Wall`: Enable all warnings
- `-Wextra`: Enable extra warnings
- `-std=c11`: Use C11 standard
- `-pthread`: Enable POSIX threads
- `-I./include`: Add include directory for headers
- `-lws2_32`: Link Windows socket library

### 12.2 Compilation Steps

```makefile
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
```

**What happens:**
1. **Preprocessing**: Expand #include, #define
2. **Compilation**: C code → Assembly
3. **Assembly**: Assembly → Object code (.o)
4. Object file contains machine code + unresolved symbols

```makefile
$(SERVER_BIN): $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
```

**Linking:**
- Combines all .o files
- Resolves symbols (connects function calls to definitions)
- Links libraries (pthread, ws2_32)
- Creates executable

---

## 13. Performance Considerations

### 13.1 Bottlenecks

1. **Disk I/O**
   - Reading/writing files is slow
   - Solution: Worker threads handle this, don't block clients

2. **Network I/O**
   - Sending large files over network is slow
   - Solution: Use separate threads, don't block server accept()

3. **Mutex Contention**
   - If many threads wait on same mutex → serialization
   - Solution: Keep critical sections short

4. **Context Switching**
   - OS switching between threads has overhead
   - Solution: Don't create too many threads

### 13.2 Scalability

**How many threads?**

```
Client Threads = Expected concurrent connections / 2
Worker Threads = Number of CPU cores * 2
```

**Example:**
- 4-core CPU
- Expect 50 concurrent clients
- Client threads: 25
- Worker threads: 8

**Why?**
- Client threads mostly wait on network (I/O bound)
- Worker threads mostly compute/disk (CPU bound)
- More threads than cores → context switching overhead

---

## 14. Error Handling

### 14.1 Always Check Return Values

**Bad:**
```c
malloc(1024);  // What if it returns NULL?
send(fd, data, len, 0);  // What if connection dropped?
```

**Good:**
```c
void *ptr = malloc(1024);
if (!ptr) {
    fprintf(stderr, "Out of memory!\n");
    return -1;
}

int sent = send(fd, data, len, 0);
if (sent < 0) {
    fprintf(stderr, "Send failed: %s\n", strerror(errno));
    return -1;
}
```

### 14.2 Cleanup on Error

```c
Task *task = malloc(sizeof(Task));
if (!task) return -1;

void *data = malloc(file_size);
if (!data) {
    free(task);  // ← Cleanup task before returning!
    return -1;
}

// ... use task and data ...

free(data);
free(task);
return 0;
```

---

## 15. Summary

This project demonstrates:

1. **Multi-threading**: Client and worker thread pools
2. **Synchronization**: Mutexes and condition variables
3. **Socket Programming**: TCP client-server communication
4. **File I/O**: Reading/writing user files
5. **Producer-Consumer Pattern**: Thread-safe queues
6. **Resource Management**: Proper cleanup and error handling

**Key Concepts Learned:**
- How threads share memory
- Why and when to use mutexes
- How condition variables enable efficient waiting
- How sockets enable network communication
- How to structure a concurrent server application

**Real-World Applications:**
- Web servers (Apache, Nginx)
- Database servers (MySQL, PostgreSQL)
- File sharing services (Dropbox, Google Drive)
- Game servers
- Chat applications

---

**This is a production-grade architecture used in real systems!** 🎉


