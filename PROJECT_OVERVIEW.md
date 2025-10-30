# 📦 Dropbox Clone - Project Overview

## Quick Summary

A **multi-threaded file server** in C that implements cloud storage functionality using:
- **2 Thread Pools** (Client Handlers + Workers)
- **Thread-Safe Queues** with mutexes and condition variables
- **TCP Socket Programming** for network communication
- **POSIX Threads** for concurrency
- **Per-User File Storage** with authentication

---

## Architecture at a Glance

```
Clients → [Accept Thread] → [Client Queue] → [Client Handlers (5 threads)]
                                                      ↓
                                              Parse Commands
                                              Read Upload Data
                                                      ↓
                                              [Task Queue]
                                                      ↓
                                       [Worker Pool (10 threads)]
                                                      ↓
                                         Execute File Operations
                                                      ↓
                                            [File Storage System]
```

---

## Key Technologies

### 1. **POSIX Threads (pthread)**
- `pthread_create()` - Create new threads
- `pthread_join()` - Wait for thread completion
- Each thread runs independently with shared memory

### 2. **Mutexes (pthread_mutex_t)**
- Protect shared data from race conditions
- Only one thread can hold mutex at a time
- Used to protect: queue size, queue head/tail

### 3. **Condition Variables (pthread_cond_t)**
- Signal between threads when conditions change
- Efficient waiting (thread sleeps instead of spinning)
- Used for: queue empty/full notifications

### 4. **TCP Sockets**
- Connection-oriented communication
- Client connects to server on port 8888
- Reliable, ordered data delivery

---

## How It Works - Step by Step

### Server Startup
1. Create listening socket on port 8888
2. Initialize 2 thread pools (5 client threads, 10 worker threads)
3. Create 2 thread-safe queues (client queue, task queue)
4. All threads start and wait for work

### Client Connection
1. Main thread accepts connection → gets client socket
2. Create `ClientInfo` object with socket
3. Push to **Client Queue**
4. Client handler thread pops from queue (unblocks)

### Authentication
1. Client handler reads: `AUTH username password`
2. Check `server_data/passwords.txt`:
   - User exists? Verify password
   - New user? Register them
3. Send back: `AUTH_OK` or `AUTH_FAIL`

### Upload File
1. Client sends: `UPLOAD filename.txt 100` + 100 bytes of data
2. Client handler:
   - Parses command
   - **Reads 100 bytes from socket** (important!)
   - Creates `Task` object with data
   - Pushes to **Task Queue**
3. Worker thread pops task from queue (unblocks)
4. Worker saves data to `server_data/users/username/filename.txt`
5. Worker sends: `OK`

### Download File
1. Client sends: `DOWNLOAD filename.txt`
2. Client handler creates task → pushes to queue
3. Worker thread:
   - Reads file from disk
   - Sends: `OK 100` (size)
   - Sends: 100 bytes of data
4. Client receives and saves

### List Files
1. Client sends: `LIST`
2. Worker reads directory: `server_data/users/username/`
3. Sends: `OK 3` (count)
4. Sends each filename on separate line

### Delete File
1. Client sends: `DELETE filename.txt`
2. Worker calls `remove("server_data/users/username/filename.txt")`
3. Sends: `OK`

---

## Thread Synchronization Examples

### Producer-Consumer Pattern (Queue)

**Producer (Main Thread):**
```c
pthread_mutex_lock(&queue->mutex);
// Add client to queue
queue->size++;
pthread_cond_signal(&queue->cond_not_empty);  // Wake a consumer
pthread_mutex_unlock(&queue->mutex);
```

**Consumer (Client Handler Thread):**
```c
pthread_mutex_lock(&queue->mutex);
while (queue->size == 0) {
    pthread_cond_wait(&queue->cond_not_empty, &queue->mutex);
    // Thread sleeps here, releases mutex
}
// Process item
queue->size--;
pthread_mutex_unlock(&queue->mutex);
```

**Why This Works:**
- Mutex prevents race conditions on `queue->size`
- Condition variable prevents busy-waiting (CPU waste)
- Thread sleeps until signaled (efficient)

---

## File Structure

```
dropbox-clone/
├── include/          # Header files (.h)
│   ├── common.h      # Constants, macros, includes
│   ├── queue.h       # Thread-safe queue
│   ├── task.h        # Task structure
│   ├── client_pool.h # Client thread pool
│   ├── worker_pool.h # Worker thread pool
│   ├── protocol.h    # Protocol parsing
│   ├── storage.h     # File operations
│   └── utils.h       # Helper functions
│
├── src/              # Source files (.c)
│   ├── main.c        # Server entry, accept loop
│   ├── queue.c       # Queue implementation
│   ├── task.c        # Task management
│   ├── client_pool.c # Client handler threads
│   ├── worker_pool.c # Worker threads
│   ├── protocol.c    # Authentication, parsing
│   ├── storage.c     # File I/O
│   ├── utils.c       # Utilities
│   └── client.c      # Client application
│
├── server_data/      # Storage directory
│   ├── passwords.txt # User credentials
│   └── users/        # Per-user directories
│       ├── alice/    # Alice's files
│       ├── bob/      # Bob's files
│       └── ...
│
├── Makefile          # Build system
└── README.md         # Documentation
```

---

## Important Functions Explained

### `pthread_create()`
```c
pthread_t thread_id;
pthread_create(&thread_id, NULL, worker_function, argument);
```
- Creates new thread
- Thread runs `worker_function(argument)`
- Parent continues immediately

### `pthread_mutex_lock()`
```c
pthread_mutex_lock(&mutex);
// Critical section - only one thread here
pthread_mutex_unlock(&mutex);
```
- Acquires exclusive access
- Blocks if another thread holds it
- Prevents race conditions

### `pthread_cond_wait()`
```c
pthread_mutex_lock(&mutex);
while (!condition) {
    pthread_cond_wait(&cond, &mutex);  // Sleep until signaled
}
// Condition is true, mutex still held
pthread_mutex_unlock(&mutex);
```
- Atomically unlocks mutex and sleeps
- When signaled, wakes up and re-locks mutex
- Always use in `while` loop (spurious wakeups)

### `socket()`
```c
int fd = socket(AF_INET, SOCK_STREAM, 0);
```
- Creates communication endpoint
- AF_INET = IPv4
- SOCK_STREAM = TCP
- Returns file descriptor

### `accept()`
```c
int client_fd = accept(server_fd, &addr, &addrlen);
```
- **Blocks** until client connects
- Returns new socket for that client
- Original socket keeps listening

### `send()` / `recv()`
```c
send(fd, data, size, 0);    // Send data
recv(fd, buffer, size, 0);  // Receive data
```
- May send/receive less than requested
- Always check return value
- Loop until all data sent/received

---

## Protocol Format

All commands are text-based, newline-terminated:

```
Client → Server:
  AUTH username password\n
  
Server → Client:
  AUTH_OK\n
  or AUTH_FAIL\n
  
Client → Server:
  UPLOAD filename size\n
  [binary data]
  
Server → Client:
  OK\n
  
Client → Server:
  DOWNLOAD filename\n
  
Server → Client:
  OK size\n
  [binary data]
  
Client → Server:
  LIST\n
  
Server → Client:
  OK count\n
  filename1\n
  filename2\n
  ...
  
Client → Server:
  DELETE filename\n
  
Server → Client:
  OK\n
```

---

## Race Condition Prevention

### Problem: Two threads increment counter
```c
// Thread A: counter = 5
// Thread A: counter = counter + 1 (6)
// Thread B: counter = 5  ← Reads old value!
// Thread B: counter = counter + 1 (6)
// Thread A: writes 6
// Thread B: writes 6  ← WRONG! Should be 7
```

### Solution: Mutex protection
```c
pthread_mutex_lock(&mutex);
counter++;  // Only one thread here at a time
pthread_mutex_unlock(&mutex);
// Now: Thread B waits until Thread A unlocks
// Result: counter = 7 ✓
```

---

## Deadlock Prevention

### Bad (Deadlock possible):
```c
// Thread 1
lock(mutex_A);
lock(mutex_B);

// Thread 2
lock(mutex_B);
lock(mutex_A);
// DEADLOCK: Each holds one, waits for other!
```

### Good (No deadlock):
```c
// Thread 1
lock(mutex_A);
lock(mutex_B);

// Thread 2
lock(mutex_A);  // Same order!
lock(mutex_B);
// OK: If Thread 1 has A, Thread 2 waits. No circular wait.
```

**In This Project:**
- Each queue has ONE mutex
- No nested locks → No deadlock possible

---

## Memory Management

### Heap Allocations
- `malloc()` - Allocate memory
- `free()` - Release memory
- **Always pair them!**

### Example:
```c
Task *task = malloc(sizeof(Task));  // Allocate
// ... use task ...
free(task);  // Free (prevent leak)
```

### In This Project:
- Tasks: Created when command received, freed after processing
- ClientInfo: Created on connect, freed on disconnect
- File buffers: Allocated for upload/download, freed after send
- Queue nodes: Allocated on push, freed on pop

---

## Performance Tuning

### Thread Pool Sizing

**Client Threads:**
- Handle network I/O (mostly waiting)
- Rule of thumb: Expected connections / 2
- Example: 50 clients → 25 threads

**Worker Threads:**
- Handle file I/O (CPU/disk intensive)
- Rule of thumb: CPU cores × 2
- Example: 4 cores → 8 threads

**Why separate pools?**
- Network operations don't block file operations
- File operations don't block accepting new clients
- Better resource utilization

### Bottlenecks
1. **Disk I/O** - Reading/writing files is slow
2. **Network I/O** - Sending large files is slow
3. **Mutex contention** - Too many threads waiting on same lock

---

## Testing

### Single Client Test
```bash
# Terminal 1
./server.exe

# Terminal 2
./client.exe
Username: alice
Password: pass123

> 2 (Upload)
> 1 (Type content)
> test.txt
> Hello World
[SUCCESS]

> 3 (Download)
> test.txt
[Displays content]
```

### Multiple Clients Test
```bash
# Terminal 1: Server
./server.exe

# Terminal 2: Client 1
./client.exe  # Login as alice

# Terminal 3: Client 2
./client.exe  # Login as bob

# Terminal 4: Client 3
./client.exe  # Login as charlie

# All can upload/download simultaneously!
```

---

## System Calls Summary

| System Call | Purpose |
|-------------|---------|
| `socket()` | Create socket |
| `bind()` | Bind socket to port |
| `listen()` | Listen for connections |
| `accept()` | Accept client (blocks) |
| `send()`/`recv()` | Send/receive data |
| `close()` | Close socket |
| `malloc()` | Allocate memory |
| `free()` | Free memory |
| `fopen()` | Open file |
| `fread()`/`fwrite()` | Read/write file |
| `fclose()` | Close file |
| `pthread_create()` | Create thread |
| `pthread_join()` | Wait for thread |
| `pthread_mutex_lock()` | Lock mutex |
| `pthread_cond_wait()` | Wait on condition |

---

## Real-World Comparison

This architecture is similar to:

### **Apache Web Server**
- Multi-threaded request handling
- Worker threads process requests
- Thread pool limits concurrent load

### **Dropbox**
- File sync service
- Per-user storage
- Client-server communication

### **FTP Server**
- File transfer protocol
- Upload/download files
- User authentication

---

## Learning Outcomes

✅ **Threading**: Created and managed multiple threads  
✅ **Synchronization**: Used mutexes and condition variables  
✅ **Socket Programming**: TCP client-server communication  
✅ **File I/O**: Read/write files, directory operations  
✅ **Producer-Consumer**: Implemented with thread-safe queues  
✅ **Memory Management**: Dynamic allocation and cleanup  
✅ **Error Handling**: Robust error checking  
✅ **Cross-Platform**: Works on Linux, macOS, Windows  

---

## Possible Improvements

### Security
- Hash passwords (bcrypt)
- Add SSL/TLS encryption
- Rate limiting for authentication

### Features
- File versioning
- File sharing between users
- Resume interrupted transfers
- Compression

### Performance
- Zero-copy file transfer (sendfile)
- Asynchronous I/O (io_uring, epoll)
- Connection pooling
- Caching

---

## Conclusion

This project demonstrates a **production-grade architecture** for building scalable, concurrent server applications. The dual thread pool design with synchronized queues is a common pattern used in:

- Web servers
- Database servers  
- Game servers
- Chat applications
- Any I/O-heavy server application

The key concepts—threads, mutexes, condition variables, sockets—are fundamental to systems programming and used throughout the industry.

---

**🎉 Congratulations on building a real concurrent server!**


