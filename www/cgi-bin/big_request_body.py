#!/usr/bin/env python3
import hashlib
import os
import sys

content_length = int(os.environ.get("CONTENT_LENGTH", "0"))
hasher = hashlib.sha256()
bytes_read = 0

while bytes_read < content_length:
    to_read = min(65536, content_length - bytes_read)
    chunk = sys.stdin.buffer.read(to_read)
    if not chunk:
        break
    hasher.update(chunk)
    bytes_read += len(chunk)

body = f"READ={bytes_read}\nSHA256={hasher.hexdigest()}\n".encode("utf-8")

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/plain\r\n")
sys.stdout.write(f"Content-Length: {len(body)}\r\n")
sys.stdout.write("\r\n")
sys.stdout.flush()
sys.stdout.buffer.write(body)
sys.stdout.buffer.flush()