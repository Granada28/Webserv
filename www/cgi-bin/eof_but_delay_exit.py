#!/usr/bin/env python3
import os
import sys
import time

sys.stdout.write("Status: 200 OK\r\n")
sys.stdout.write("Content-Type: text/plain\r\n")
sys.stdout.write("\r\n")
sys.stdout.write("EOF sent early; process doing 200ms post-cleanup.")
sys.stdout.flush()

# Close stdout (fd 1) to send EOF while process keeps running
os.close(1)
time.sleep(0.2)