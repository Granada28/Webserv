#!/usr/bin/env python3
import sys

# Exact target size: 20 MB
TOTAL_BYTES = 20 * 1024 * 1024
CHUNK_SIZE = 65536  # 64 KB chunks to avoid high memory usage in Python

# Required CGI headers (must end with \r\n\r\n)
sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/plain\r\n")
sys.stdout.write(f"Content-Length: {TOTAL_BYTES}\r\n")
sys.stdout.write("\r\n")
sys.stdout.flush()

# Use a recognizable pattern so the tester can verify data integrity
# Each line is 64 bytes (63 'A's + '\n')
line = b"A" * 63 + b"\n"
chunk = line * (CHUNK_SIZE // len(line))

bytes_written = 0
while bytes_written < TOTAL_BYTES:
    remaining = TOTAL_BYTES - bytes_written
    to_write = chunk if remaining >= len(chunk) else chunk[:remaining]
    sys.stdout.buffer.write(to_write)
    bytes_written += len(to_write)

sys.stdout.buffer.flush()