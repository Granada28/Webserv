#!/usr/bin/env python3
import time
import urllib.request
import urllib.error
from concurrent.futures import ThreadPoolExecutor, as_completed

# ── Configuration ─────────────────────────────────────────────────────────────
URL = "http://127.0.0.1:8080/cgi-bin/large_output.py"  # Adjust to your route
NUM_REQUESTS = 10                                      # Concurrent clients
EXPECTED_BYTES = 20 * 1024 * 1024                      # 20 MB
TIMEOUT_SEC = 30
# ──────────────────────────────────────────────────────────────────────────────

def fetch_once(worker_id: int) -> dict:
    start = time.perf_counter()
    bytes_received = 0
    try:
        req = urllib.request.Request(URL, method="GET")
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
            status = resp.status
            while True:
                chunk = resp.read(65536)
                if not chunk:
                    break
                bytes_received += len(chunk)

        elapsed = time.perf_counter() - start
        ok = (status == 200 and bytes_received == EXPECTED_BYTES)
        return {
            "id": worker_id,
            "ok": ok,
            "status": status,
            "bytes": bytes_received,
            "time": elapsed,
            "error": None if ok else f"Byte mismatch: got {bytes_received}, expected {EXPECTED_BYTES}",
        }
    except Exception as e:
        elapsed = time.perf_counter() - start
        return {
            "id": worker_id,
            "ok": False,
            "status": None,
            "bytes": bytes_received,
            "time": elapsed,
            "error": str(e),
        }

def main():
    print(f"Sending {NUM_REQUESTS} concurrent requests to {URL}...")
    total_start = time.perf_counter()

    results = []
    with ThreadPoolExecutor(max_workers=NUM_REQUESTS) as pool:
        futures = [pool.submit(fetch_once, i) for i in range(1, NUM_REQUESTS + 1)]
        for future in as_completed(futures):
            res = future.result()
            results.append(res)
            state = "PASS" if res["ok"] else "FAIL"
            mb = res["bytes"] / (1024 * 1024)
            print(
                f"[Worker {res['id']:02d}] {state} | "
                f"Status: {res['status']} | "
                f"Received: {mb:.2f} MB | "
                f"Time: {res['time']:.2f}s"
                + (f" | Error: {res['error']}" if res["error"] else "")
            )

    total_time = time.perf_counter() - total_start
    passed = sum(1 for r in results if r["ok"])
    print("-" * 65)
    print(f"Summary: {passed}/{NUM_REQUESTS} passed in {total_time:.2f}s")

if __name__ == "__main__":
    main()