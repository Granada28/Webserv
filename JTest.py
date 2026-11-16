# This script tests multi-request handling in a single recv() call.
# Run ./weberv in one terminal, then run this script in another terminal to test multi-request handling in a single recv() call.
# type in Browser: http://localhost:9999/ and click button

import socket
from http.server import HTTPServer, BaseHTTPRequestHandler

HTML = """
<!DOCTYPE html>
<html>
<head><title>Batch Tester</title></head>
<body style="font-family:sans-serif; text-align:center; padding-top:50px;">
  <h2>Webserv Multi-Request in Single recv() Simulator</h2>
  <button style="font-size:18px; padding:10px 20px; cursor:pointer;" onclick="runTest()">
    Send 2 Requests in 1 recv()
  </button>
  <pre id="log" style="text-align:left; max-width:600px; margin:20px auto; background:#eee; padding:10px;"></pre>

  <script>
    async function runTest() {
      document.getElementById('log').textContent = "Sending...";
      const res = await fetch('/trigger');
      const text = await res.text();
      document.getElementById('log').textContent = text;
    }
  </script>
</body>
</html>
"""

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/':
            self.send_response(200)
            self.send_header('Content-Type', 'text/html')
            self.end_headers()
            self.wfile.write(HTML.encode())
        elif self.path == '/trigger':
            try:
                s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                s.settimeout(4.0)  # 1. Set timeout BEFORE connecting/reading
                s.connect(('127.0.0.1', 8080))

                payload = (
                    b"GET /test.html HTTP/1.1\r\nHost: localhost:8080\r\n\r\n"
                    b"GET /test.html HTTP/1.1\r\nHost: localhost:8080\r\n\r\n"
                    b"GET /cgi-bin/helloworld.py HTTP/1.1\r\nHost: localhost:8080\r\n\r\n"
                    b"GET /cgi-bin HTTP/1.1\r\nHost: localhost:8080\r\n\r\n"
                )
                s.sendall(payload)

                # 2. Loop until we receive responses or hit timeout
                full_resp = b""
                try:
                    while True:
                        chunk = s.recv(4096)
                        if not chunk:
                            break
                        full_resp += chunk
                        # Optional: if you know all 4 responses arrived, break early
                        #if full_resp.count(b"HTTP/1.1 ") >= 4:
                            #break
                except socket.timeout:
                    pass  # Stopped receiving after 4s

                s.close()

                self.send_response(200)
                self.end_headers()
                self.wfile.write(b"Response received from all Requests:\n\n" + full_resp)
            except Exception as e:
                self.send_response(500)
                self.end_headers()
                self.wfile.write(str(e).encode())

HTTPServer(('127.0.0.1', 9999), Handler).serve_forever()