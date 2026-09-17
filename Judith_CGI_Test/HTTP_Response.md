
# calc.py sends this back to the Server (CGI Response)
```
Plain Text
Content-Type: text/html

<!DOCTYPE html>
<html><body>
<h1>Hello from CGI!</h1>
<p><strong>Method:</strong> GET</p>
<p><strong>Raw Input:</strong> user=Alice&lang=en</p>
<h3>Parsed Parameters:</h3>
<ul>
<li><strong>user:</strong> Alice</li>
<li><strong>lang:</strong> en</li>
</ul>
</body></html>
```

# Your Server Must Send this HTTP Response to the Client:
# Added Line Terminators: The script emitted Unix newlines (\n), but standard HTTP response headers must strictly end in CRLF (\r\n).

```
HTTP
HTTP/1.1 200 OK             # status line. In bad case: Status: 400 Bad Request
Content-Type: text/html
Content-Length: 88      # added
Connection: close       # added, preferred for CGI requests

<!DOCTYPE html>
<html><body>
<h1>Hello from CGI!</h1>
<p>Raw Query: a=5&b=10</p>
</body></html>
```
