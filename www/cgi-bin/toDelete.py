#!/usr/bin/env python3
import os

target = "toDelete.txt"

print("Content-Type: text/plain\r\n\r\n", end="")

try:
    os.remove(target)
    print(f"Deleted '{target}' from {os.getcwd()}")
except FileNotFoundError:
    print(f"Not found: '{target}' in {os.getcwd()}")
except OSError as e:
    print(f"Error deleting '{target}': {e}")