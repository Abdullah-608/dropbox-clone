#!/bin/bash
# Multi-client test script for Dropbox Clone Server

SERVER_HOST="127.0.0.1"
SERVER_PORT="8888"
NUM_CLIENTS=5

echo "=== Dropbox Clone - Multi-Client Test ==="
echo ""

# Check if server binary exists
if [ ! -f "../server" ]; then
    echo "Error: Server binary not found. Please run 'make server' first."
    exit 1
fi

# Start server in background
echo "Starting server on port $SERVER_PORT..."
../server $SERVER_PORT 10 20 &
SERVER_PID=$!

# Give server time to start
sleep 2

# Check if server is running
if ! ps -p $SERVER_PID > /dev/null; then
    echo "Error: Server failed to start"
    exit 1
fi

echo "Server started (PID: $SERVER_PID)"
echo ""

echo "Multi-client test ready!"
echo "Server is running with 10 client threads and 20 worker threads"
echo ""
echo "To test with multiple clients, open $NUM_CLIENTS terminal windows and run:"
echo "  ../client $SERVER_HOST $SERVER_PORT user1 pass1"
echo "  ../client $SERVER_HOST $SERVER_PORT user2 pass2"
echo "  ../client $SERVER_HOST $SERVER_PORT user3 pass3"
echo "  ... etc"
echo ""
echo "Each client can independently:"
echo "  - Upload files"
echo "  - Download files"
echo "  - List their files"
echo "  - Delete files"
echo ""
echo "This tests concurrent access and thread pool behavior."
echo ""

# Wait for user input
echo "Press Enter to stop server..."
read

# Cleanup
echo "Stopping server..."
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null

echo "Test complete"


