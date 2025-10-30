# Dropbox Clone Server Makefile
# Multi-threaded file server with client and worker thread pools

CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -pthread -I./include
LDFLAGS = -pthread -lws2_32

# Binaries
SERVER_BIN = server.exe
CLIENT_BIN = client.exe

# Source files
SERVER_SRCS = src/main.c src/client_pool.c src/worker_pool.c src/queue.c \
              src/task.c src/storage.c src/protocol.c src/utils.c

CLIENT_SRCS = src/client.c src/utils.c

# Object files
SERVER_OBJS = $(SERVER_SRCS:.c=.o)
CLIENT_OBJS = $(CLIENT_SRCS:.c=.o)

# Targets
.PHONY: all clean server client dirs

all: dirs server client

dirs:
	@mkdir -p server_data/users

server: $(SERVER_BIN)

client: $(CLIENT_BIN)

$(SERVER_BIN): $(SERVER_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Server built successfully: $(SERVER_BIN)"

$(CLIENT_BIN): $(CLIENT_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "Client built successfully: $(CLIENT_BIN)"

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@rm -f $(SERVER_OBJS) $(CLIENT_OBJS) $(SERVER_BIN) $(CLIENT_BIN)
	@echo "Clean complete"

# Run targets
run-server: server
	./$(SERVER_BIN)

run-client: client
	./$(CLIENT_BIN) 127.0.0.1 8888 testuser testpass

# Help
help:
	@echo "Dropbox Clone Server - Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all         - Build both server and client (default)"
	@echo "  server      - Build server only"
	@echo "  client      - Build client only"
	@echo "  clean       - Remove all build artifacts"
	@echo "  run-server  - Build and run server"
	@echo "  run-client  - Build and run client (with default params)"
	@echo "  help        - Show this help message"
	@echo ""
	@echo "Usage:"
	@echo "  make              # Build everything"
	@echo "  make server       # Build server"
	@echo "  make client       # Build client"
	@echo "  make clean        # Clean build files"

