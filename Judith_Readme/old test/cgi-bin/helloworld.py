#!/usr/bin/env python3
import os
import sys
import urllib.parse

# --- TEST 1: Print directly to your terminal via STDERR ---
# print(">>> [CGI DEBUG STDERR] Python script successfully started!", file=sys.stderr, flush=True)


# 1. Mandatory header seperated by crlf
print("Content-Type: text/html\r\n\r\n", end="", flush=True)

# --- TEST 2: First pipe write test ---
# print(">>> [CGI DEBUG STDERR] Headers sent, writing HTML...", file=sys.stderr, flush=True)


# Determine HTTP method (default to GET if not set)
method = os.environ.get("REQUEST_METHOD", "GET").upper()
raw_input_data = ""

# Read input based on the request method
if method == "POST":
    try:
        # Standard CGI: read exactly CONTENT_LENGTH bytes from stdin
        content_length = int(os.environ.get("CONTENT_LENGTH", 0))
        if content_length > 0:
            raw_input_data = sys.stdin.read(content_length)
    except (ValueError, IOError):
        raw_input_data = ""
else:
    # GET: read from QUERY_STRING
    raw_input_data = os.environ.get("QUERY_STRING", "")

# Parse the key-value pairs (works for both GET queries and POST urlencoded bodies)
parsed_data = urllib.parse.parse_qs(raw_input_data)

# 3. The response body
print("<!DOCTYPE html>")
print("<html><body>")
print("<h1>Hello from CGI!</h1>")
print(f"<p><strong>Method:</strong> {method}</p>")
print(f"<p><strong>Raw Input:</strong> {raw_input_data}</p>")

print("<h3>Parsed Parameters:</h3>")
print("<ul>")
for key, values in parsed_data.items():
    print(f"<li><strong>{key}:</strong> {', '.join(values)}</li>")
print("</ul>")

print("</body></html>")

# --- TEST 3: Force flush everything into the pipe right before exiting ---
sys.stdout.flush()
print(">>> [CGI DEBUG STDERR] Python script finished cleanly and flushed stdout!", file=sys.stderr, flush=True)