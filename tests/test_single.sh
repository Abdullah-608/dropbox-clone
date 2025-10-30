#!/bin/bash
# Single client test script for Dropbox Clone Server

SERVER_HOST="127.0.0.1"
SERVER_PORT="8888"
USERNAME="testuser"
PASSWORD="testpass"

echo "=== Dropbox Clone - Single Client Test ==="
echo ""

# Check if server binary exists
if [ ! -f "../server" ]; then
    echo "Error: Server binary not found. Please run 'make server' first."
    exit 1
fi

# Check if client binary exists
if [ ! -f "../client" ]; then
    echo "Error: Client binary not found. Please run 'make client' first."
    exit 1
fi

# Start server in background
echo "Starting server on port $SERVER_PORT..."
../server $SERVER_PORT 5 10 &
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

# Create test file
TEST_FILE="test_upload.txt"
echo "This is a test file for upload" > $TEST_FILE

# Test commands via client
echo "Testing commands..."
echo ""

# Note: For automated testing, you'd need to pipe commands
# For now, this demonstrates manual usage
echo "To test manually, run in another terminal:"
echo "  ../client $SERVER_HOST $SERVER_PORT $USERNAME $PASSWORD"
echo ""
echo "Then try these commands:"
echo "  LIST"
echo "  UPLOAD $TEST_FILE $(stat -f%z $TEST_FILE 2>/dev/null || stat -c%s $TEST_FILE 2>/dev/null)"
echo "  LIST"
echo "  DOWNLOAD $TEST_FILE"
echo "  DELETE $TEST_FILE"
echo "  QUIT"
echo ""

# Wait for user input
echo "Press Enter to stop server..."
read

# Cleanup
echo "Stopping server..."
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null

rm -f $TEST_FILE

echo "Test complete"


