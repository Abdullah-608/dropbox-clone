#!/usr/bin/env python3
"""
Python test client for Dropbox Clone Server
Demonstrates automated testing and multiple concurrent clients
"""

import socket
import sys
import time
import threading
import os

SERVER_HOST = "127.0.0.1"
SERVER_PORT = 8888
BUFFER_SIZE = 4096

class DropboxClient:
    def __init__(self, host, port, username, password):
        self.host = host
        self.port = port
        self.username = username
        self.password = password
        self.socket = None
        
    def connect(self):
        """Connect to server and authenticate"""
        try:
            self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.socket.connect((self.host, self.port))
            print(f"[{self.username}] Connected to {self.host}:{self.port}")
            
            # Authenticate
            auth_cmd = f"AUTH {self.username} {self.password}\n"
            self.socket.send(auth_cmd.encode())
            
            response = self.recv_line()
            if response == "AUTH_OK":
                print(f"[{self.username}] Authentication successful")
                return True
            else:
                print(f"[{self.username}] Authentication failed: {response}")
                return False
        except Exception as e:
            print(f"[{self.username}] Connection error: {e}")
            return False
    
    def recv_line(self):
        """Receive a line from server"""
        data = b""
        while True:
            chunk = self.socket.recv(1)
            if not chunk:
                break
            if chunk == b"\n":
                break
            if chunk != b"\r":
                data += chunk
        return data.decode().strip()
    
    def send_command(self, command):
        """Send command to server"""
        self.socket.send(f"{command}\n".encode())
        
    def list_files(self):
        """List files on server"""
        print(f"[{self.username}] Listing files...")
        self.send_command("LIST")
        
        response = self.recv_line()
        if response.startswith("OK"):
            count = int(response.split()[1])
            print(f"[{self.username}] Found {count} files:")
            for i in range(count):
                filename = self.recv_line()
                print(f"[{self.username}]   - {filename}")
        else:
            print(f"[{self.username}] List failed: {response}")
    
    def upload_file(self, filename, content):
        """Upload file to server"""
        print(f"[{self.username}] Uploading {filename} ({len(content)} bytes)...")
        
        cmd = f"UPLOAD {filename} {len(content)}"
        self.send_command(cmd)
        
        # Send file data
        self.socket.send(content)
        
        response = self.recv_line()
        if response == "OK":
            print(f"[{self.username}] Upload successful")
        else:
            print(f"[{self.username}] Upload failed: {response}")
    
    def download_file(self, filename):
        """Download file from server"""
        print(f"[{self.username}] Downloading {filename}...")
        
        self.send_command(f"DOWNLOAD {filename}")
        
        response = self.recv_line()
        if response.startswith("OK"):
            size = int(response.split()[1])
            data = b""
            while len(data) < size:
                chunk = self.socket.recv(min(BUFFER_SIZE, size - len(data)))
                if not chunk:
                    break
                data += chunk
            print(f"[{self.username}] Downloaded {len(data)} bytes")
            return data
        else:
            print(f"[{self.username}] Download failed: {response}")
            return None
    
    def delete_file(self, filename):
        """Delete file from server"""
        print(f"[{self.username}] Deleting {filename}...")
        
        self.send_command(f"DELETE {filename}")
        
        response = self.recv_line()
        if response == "OK":
            print(f"[{self.username}] Delete successful")
        else:
            print(f"[{self.username}] Delete failed: {response}")
    
    def quit(self):
        """Disconnect from server"""
        self.send_command("QUIT")
        response = self.recv_line()
        self.socket.close()
        print(f"[{self.username}] Disconnected")

def test_single_client():
    """Test with a single client"""
    print("=== Single Client Test ===\n")
    
    client = DropboxClient(SERVER_HOST, SERVER_PORT, "testuser", "testpass")
    
    if not client.connect():
        return False
    
    # Test operations
    client.list_files()
    
    # Upload test file
    test_content = b"This is a test file created by Python client\n" * 10
    client.upload_file("test.txt", test_content)
    
    client.list_files()
    
    # Download test file
    downloaded = client.download_file("test.txt")
    if downloaded == test_content:
        print(f"[{client.username}] Content verification: PASSED")
    else:
        print(f"[{client.username}] Content verification: FAILED")
    
    # Delete test file
    client.delete_file("test.txt")
    
    client.list_files()
    
    client.quit()
    
    print("\n=== Single Client Test Complete ===\n")
    return True

def client_worker(client_id):
    """Worker function for multi-client test"""
    username = f"user{client_id}"
    password = f"pass{client_id}"
    
    client = DropboxClient(SERVER_HOST, SERVER_PORT, username, password)
    
    if not client.connect():
        return
    
    # Each client performs operations
    for i in range(3):
        filename = f"file{client_id}_{i}.txt"
        content = f"Client {client_id}, File {i}\n".encode() * 100
        
        client.upload_file(filename, content)
        time.sleep(0.1)
        
        client.list_files()
        time.sleep(0.1)
        
        client.download_file(filename)
        time.sleep(0.1)
    
    # Cleanup
    for i in range(3):
        filename = f"file{client_id}_{i}.txt"
        client.delete_file(filename)
        time.sleep(0.1)
    
    client.quit()

def test_multi_client(num_clients=5):
    """Test with multiple concurrent clients"""
    print(f"=== Multi-Client Test ({num_clients} clients) ===\n")
    
    threads = []
    for i in range(num_clients):
        thread = threading.Thread(target=client_worker, args=(i,))
        threads.append(thread)
        thread.start()
        time.sleep(0.2)  # Stagger client connections
    
    # Wait for all clients to finish
    for thread in threads:
        thread.join()
    
    print(f"\n=== Multi-Client Test Complete ===\n")

def main():
    if len(sys.argv) < 2:
        print("Usage: python client_test.py <single|multi>")
        print("  single - Run single client test")
        print("  multi  - Run multi-client test")
        sys.exit(1)
    
    mode = sys.argv[1]
    
    if mode == "single":
        test_single_client()
    elif mode == "multi":
        num_clients = int(sys.argv[2]) if len(sys.argv) > 2 else 5
        test_multi_client(num_clients)
    else:
        print(f"Unknown mode: {mode}")
        sys.exit(1)

if __name__ == "__main__":
    main()


