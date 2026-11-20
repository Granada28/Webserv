#!/usr/bin/env python3
import os
import sys
import time

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/plain\r\n")
sys.stdout.write("\r\n")
sys.stdout.write("EOF sent, now spinning forever in background.")
sys.stdout.flush()

os.close(1)
while True:
    time.sleep(0.5)