# Make sure your client_max_body_size in .con
#!/usr/bin/env python3
import hashlib
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed

# ── Configuration ─────────────────────────────────────────────────────────────
URL = "http://127.0.0.1:8080/cgi-bin/big_request_body.py"  # Adjust to your CGI route
PAYLOAD_SIZE = 20 * 1024 * 1024                     # 20 MB
NUM_REQUESTS = 5                                    # Concurrent POSTs
TIMEOUT_SEC = 30
# ──────────────────────────────────────────────────────────────────────────────

PAYLOAD = (b"0123456789ABCDEF" * 4096) * (PAYLOAD_SIZE // 65536)
EXPECTED_HASH = hashlib.sha256(PAYLOAD).hexdigest()

def post_once(worker_id: int) -> dict:
    start = time.perf_counter()
    try:
        req = urllib.request.Request(
            URL,
            data=PAYLOAD,
            method="POST",
            headers={"Content-Type": "application/octet-stream"},
        )
        with urllib.request.urlopen(req, timeout=TIMEOUT_SEC) as resp:
            status = resp.status
            text = resp.read().decode("utf-8", errors="replace")

        elapsed = time.perf_counter() - start
        expected_out = f"READ={PAYLOAD_SIZE}\nSHA256={EXPECTED_HASH}\n"
        ok = (status == 200 and text == expected_out)
        return {
            "id": worker_id,
            "ok": ok,
            "status": status,
            "time": elapsed,
            "error": None if ok else f"Unexpected response: {text.strip()!r}",
        }
    except Exception as e:
        return {
            "id": worker_id,
            "ok": False,
            "status": None,
            "time": time.perf_counter() - start,
            "error": str(e),
        }

def main():
    print(f"Sending {NUM_REQUESTS} concurrent {PAYLOAD_SIZE // (1024*1024)} MB POSTs to {URL}...")
    with ThreadPoolExecutor(max_workers=NUM_REQUESTS) as pool:
        futures = [pool.submit(post_once, i) for i in range(1, NUM_REQUESTS + 1)]
        for f in as_completed(futures):
            r = f.result()
            state = "PASS" if r["ok"] else "FAIL"
            print(
                f"[Worker {r['id']:02d}] {state} | Status: {r['status']} | "
                f"Time: {r['time']:.2f}s" + (f" | {r['error']}" if r["error"] else "")
            )

if __name__ == "__main__":
    main()