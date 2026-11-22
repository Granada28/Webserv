#!/usr/bin/env python3
import os
import sys

content_length = int(os.environ.get("CONTENT_LENGTH", "0"))

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: application/octet-stream\r\n")
sys.stdout.write("\r\n")
sys.stdout.flush()

remaining = content_length
while remaining > 0:
    chunk = sys.stdin.buffer.read(min(8192, remaining))
    if not chunk:
        break
    remaining -= len(chunk)
    # Write immediately while still reading stdin to stress duplex pipe handling
    sys.stdout.buffer.write(chunk)
    sys.stdout.buffer.flush()


# Why This Catches Pipe Deadlocks in webserv
# On Linux, each pipe (cgi_stdin and cgi_stdout) has a fixed kernel buffer of 64 KB. 
# When you send a 300 KB payload:

    # 1. Your server writes the first ~64 KB into cgi_stdin.
    # 2. duplex_echo.py reads 8 KB chunks and writes them into cgi_stdout.
    # 3. After 8 iterations (64 KB), kernel buffer of cgi_stdout fills up because your server hasn't drained it yet.
    # 4. Now duplex_echo.py blocks inside sys.stdout.buffer.write(chunk), waiting for your server to read from cgi_stdout. 
    # 5. Because it is blocked, it stops reading from cgi_stdin.
    # 6. Shortly after, cgi_stdin's kernel buffer also fills up, so your server can no longer write to cgi_stdin.

    # If your server is half-duplex 
        # it tries to finish writing all 300 KB to cgi_stdin before it ever starts reading from cgi_stdout): both processes freeze forever (deadlock). 
        # Your server is waiting for cgi_stdin to drain, and the CGI is waiting for cgi_stdout to drain.

    # If your server is full-duplex 
        #(both cgi_stdin with EPOLLOUT and cgi_stdout with EPOLLIN are active in epoll at the same time):
        # epoll sees cgi_stdin is full, skips writing to it, sees cgi_stdout is ready to read, calls readCgi() to drain it—which unblocks the CGI script so it can read the next 8 KB from cgi_stdin, repeating smoothly until all 300 KB are echoed back.