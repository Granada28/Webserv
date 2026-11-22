#!/usr/bin/env python3
import os
import sys

def main():
    method = os.environ.get("REQUEST_METHOD", "GET").upper()
    content_length_str = os.environ.get("CONTENT_LENGTH", "")
    
    # Optional debug output directly to your server's terminal (stderr)
    print(f">>> [CGI ECHO] Method={method}, CONTENT_LENGTH='{content_length_str}'", file=sys.stderr, flush=True)

    # Read raw bytes from stdin using sys.stdin.buffer (safe for both text and binary)
    body = b""
    if method in ("POST", "PUT", "PATCH"):
        if content_length_str.isdigit():
            remaining = int(content_length_str)
            chunks = []
            while remaining > 0:
                # Read in 64KB chunks to handle 100MB+ payloads efficiently
                chunk = sys.stdin.buffer.read(min(65536, remaining))
                if not chunk:
                    break  # EOF reached early
                chunks.append(chunk)
                remaining -= len(chunk)
            body = b"".join(chunks)
        else:
            # Fallback if CONTENT_LENGTH was omitted: read until EOF
            body = sys.stdin.buffer.read()

    print(f">>> [CGI ECHO] Read {len(body)} bytes from stdin", file=sys.stderr, flush=True)

    # Output mandatory CGI headers
    sys.stdout.buffer.write(b"Status: 200 OK\r\n")
    sys.stdout.buffer.write(b"Content-Type: application/octet-stream\r\n")
    sys.stdout.buffer.write(f"X-Received-Bytes: {len(body)}\r\n".encode("ascii"))
    sys.stdout.buffer.write(b"\r\n")

    # Echo the exact received body back
    sys.stdout.buffer.write(body)
    sys.stdout.buffer.flush()

if __name__ == "__main__":
    main()