#!/usr/bin/env python3
import html
import os
import sys
from urllib.parse import parse_qsl

query_string = os.environ.get("QUERY_STRING", "")
params = parse_qsl(query_string, keep_blank_values=True)

lines = [
    "<!DOCTYPE html>",
    "<html>",
    '<head><meta charset="utf-8"><title>Query String</title></head>',
    "<body>",
    "<h1>Query String</h1>",
    f"<p><strong>Raw:</strong> {html.escape(query_string) or '(empty)'}</p>",
]

if params:
    lines.append("<ul>")
    for key, value in params:
        lines.append(
            f"<li><strong>{html.escape(key)}</strong> = {html.escape(value)}</li>"
        )
    lines.append("</ul>")
else:
    lines.append("<p>No parameters provided.</p>")

lines.append("</body></html>")

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/html; charset=utf-8\r\n")
sys.stdout.write("\r\n")
sys.stdout.write("\n".join(lines))
sys.stdout.flush()