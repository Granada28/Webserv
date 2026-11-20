#!/usr/bin/env python3
import os
import subprocess
import sys

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/plain\r\n")
sys.stdout.write("\r\n")
sys.stdout.write("Main process exiting, grandchild holding stdout open...")
sys.stdout.flush()

# Spawn background child that inherits stdout (fd 1) and sleeps 10s
subprocess.Popen(["sleep", "10"], close_fds=False)
os._exit(0)