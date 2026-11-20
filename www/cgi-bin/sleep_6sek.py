#!/usr/bin/env python3
import time

time.sleep(10)
print("Status: 200 OK\r")
print("Content-Type: text/plain\r")
print("\r")
print("Should never be seen because server timed out at 5s.")