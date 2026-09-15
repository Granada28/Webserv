#!/usr/bin/env python3
import os
import urllib.parse

# 1. Mandatory header
print("Content-Type: text/html")

# 2. Mandatory blank line separating headers from body
print()

# 3. The response body
print("<!DOCTYPE html>")
print("<html><body>")
print("<h1>Hello from CGI!</h1>")

# Reading environment variables passed by webserv
query = os.environ.get("QUERY_STRING", "")
print(f"<p>Raw Query: {query}</p>")

print("</body></html>")



# calc.py sends this back to the Server
Content-Type: text/html

<!DOCTYPE html>
<html><body>
<h1>Hello from CGI!</h1>
<p>Raw Query: a=5&b=10</p>
</body></html>

# Your Server Must Send this HTTP Response to the Client:
# Added Line Terminators: The script emitted Unix newlines (\n), but standard HTTP response headers must strictly end in CRLF (\r\n).

HTTP/1.1 200 OK             # status line. In bad case: Status: 400 Bad Request
Content-Type: text/html
Content-Length: 88      # added
Connection: close       # added, preferred for CGI requests

<!DOCTYPE html>
<html><body>
<h1>Hello from CGI!</h1>
<p>Raw Query: a=5&b=10</p>
</body></html>

