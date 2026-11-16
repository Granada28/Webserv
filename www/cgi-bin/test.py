#!/usr/bin/env python3
"""
test.py — simple CGI test script for 42 webserv
"""
import os
import sys
import datetime

print("Content-Type: text/html\r")
print("\r")

env_vars = [
    'REQUEST_METHOD', 'QUERY_STRING', 'CONTENT_LENGTH', 'CONTENT_TYPE',
    'SCRIPT_NAME', 'PATH_INFO', 'SERVER_PROTOCOL', 'SERVER_NAME', 'SERVER_PORT'
]

now = datetime.datetime.utcnow().strftime('%Y-%m-%d %H:%M:%S UTC')

print(f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <title>CGI Test</title>
  <style>
    body {{ background:#0f172a; color:#f8fafc; font-family:system-ui,sans-serif; padding:2rem; }}
    h1   {{ color:#38bdf8; margin-bottom:1rem; }}
    table{{ border-collapse:collapse; width:100%; max-width:640px; }}
    th,td{{ border:1px solid #334155; padding:.5rem .75rem; text-align:left; font-size:.9rem; }}
    th   {{ background:#1e293b; color:#94a3b8; font-weight:600; }}
    td:first-child{{ color:#38bdf8; font-family:monospace; }}
    .ts  {{ color:#94a3b8; font-size:.8rem; margin-top:1rem; }}
  </style>
</head>
<body>
  <h1>⚙️ CGI Script Running</h1>
  <table>
    <tr><th>Variable</th><th>Value</th></tr>
""")

for var in env_vars:
    val = os.environ.get(var, '<not set>')
    print(f'    <tr><td>{var}</td><td>{val}</td></tr>')

print(f"""  </table>
  <p class="ts">Generated at {now}</p>
</body>
</html>""")
