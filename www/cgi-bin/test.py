#!/usr/bin/env python3
"""
test.py — simple Hello World CGI script for 42 webserv
"""
import os

print("Content-Type: text/plain; charset=utf-8\r")
print("\r")
print("Hello World from Python CGI!")
print("Method:", os.environ.get("REQUEST_METHOD", "GET"))
query = os.environ.get("QUERY_STRING", "")
if query:
    print("Query:", query)
