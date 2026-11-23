import concurrent.futures
import http.client
import time

HOST = "127.0.0.1"
PORT = 8080
PATH = "/directory/youpi.bla"
WORKERS = 20
REQUESTS_PER_WORKER = 5
BODY_SIZE = 100_000_000
CHUNK_SIZE = 65536


class ChunkedByteStream:
    """Streams BODY_SIZE bytes in CHUNK_SIZE chunks without allocating 100 MB in RAM."""

    def __init__(self, total_size: int, chunk_size: int = CHUNK_SIZE, fill_byte: bytes = b"Q"):
        self.remaining = total_size
        self.chunk = fill_byte * min(chunk_size, total_size)

    def read(self, n: int = -1) -> bytes:
        if self.remaining <= 0:
            return b""
        if n is None or n < 0:
            to_send = min(len(self.chunk), self.remaining)
        else:
            to_send = min(len(self.chunk), self.remaining, n)
        self.remaining -= to_send
        return self.chunk[:to_send]


def run_worker(worker_id: int) -> list[dict]:
    results = []
    conn = http.client.HTTPConnection(HOST, PORT, timeout=60)

    for req_idx in range(1, REQUESTS_PER_WORKER + 1):
        start = time.monotonic()
        body = ChunkedByteStream(BODY_SIZE, CHUNK_SIZE, fill_byte=b"Q")
        headers = {
            "Host": f"{HOST}:{PORT}",
            "Content-Type": "test/file",
            "Transfer-Encoding": "chunked",
        }

        try:
            conn.request("POST", PATH, body=body, headers=headers)
            resp = conn.getresponse()
            resp_body = resp.read()
            elapsed = time.monotonic() - start

            entry = {
                "worker": worker_id,
                "req": req_idx,
                "status": resp.status,
                "reason": resp.reason,
                "resp_len": len(resp_body),
                "elapsed": round(elapsed, 3),
                "error": None,
            }

            if resp.status != 200:
                print(
                    f"[FAIL] worker={worker_id} req={req_idx} "
                    f"status={resp.status} ({resp.reason}) "
                    f"resp_len={len(resp_body)} elapsed={elapsed:.3f}s"
                )
                # If server closed or sent non-200, reconnect for next iteration
                conn.close()
                conn = http.client.HTTPConnection(HOST, PORT, timeout=60)

        except Exception as exc:
            elapsed = time.monotonic() - start
            entry = {
                "worker": worker_id,
                "req": req_idx,
                "status": None,
                "reason": None,
                "resp_len": 0,
                "elapsed": round(elapsed, 3),
                "error": f"{type(exc).__name__}: {exc}",
            }
            print(
                f"[ERR ] worker={worker_id} req={req_idx} "
                f"error={type(exc).__name__}: {exc} elapsed={elapsed:.3f}s"
            )
            conn.close()
            conn = http.client.HTTPConnection(HOST, PORT, timeout=60)

        results.append(entry)

    conn.close()
    return results


def main() -> None:
    print(
        f"Starting {WORKERS} workers x {REQUESTS_PER_WORKER} requests "
        f"POST http://{HOST}:{PORT}{PATH} ({BODY_SIZE} bytes each)..."
    )
    t0 = time.monotonic()
    all_results = []

    with concurrent.futures.ThreadPoolExecutor(max_workers=WORKERS) as pool:
        futures = [pool.submit(run_worker, w) for w in range(1, WORKERS + 1)]
        for fut in concurrent.futures.as_completed(futures):
            all_results.extend(fut.result())

    total_time = time.monotonic() - t0
    ok = [r for r in all_results if r["status"] == 200]
    bad_status = [r for r in all_results if r["status"] is not None and r["status"] != 200]
    errors = [r for r in all_results if r["error"] is not None]

    print("-" * 60)
    print(f"Done in {total_time:.2f}s | Total: {len(all_results)} | 200 OK: {len(ok)} | Non-200: {len(bad_status)} | Exceptions: {len(errors)}")

    if bad_status:
        print("\nNon-200 responses:")
        for r in bad_status:
            print(" ", r)

    if errors:
        print("\nExceptions:")
        for r in errors:
            print(" ", r)


if __name__ == "__main__":
    main()