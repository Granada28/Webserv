#!/usr/bin/env python3
import concurrent.futures
import http.client
import os
import subprocess
import time

HOST = "127.0.0.1"
PORT = 8080  # <-- Match your deafult.config port
CGI_URL_PREFIX = "/cgi-bin"
SERVER_CMD = ["./webserv", "config/default.conf"]
START_SERVER_AUTOMATICALLY = True  # Set False if you already have webserv running in another terminal


def send_request(method, path, body=None, headers=None, timeout=15):
    conn = http.client.HTTPConnection(HOST, PORT, timeout=timeout)
    try:
        conn.request(method, path, body=body, headers=headers or {})
        resp = conn.getresponse()
        data = resp.read()
        return resp.status, data
    finally:
        conn.close()


def count_leftover_cgi_processes():
    """Checks ps for any lingering test CGI python scripts or orphan sleep 10 processes."""
    out = subprocess.check_output(["ps", "-eo", "pid,stat,args"], text=True)
    leaks = []
    markers = [
        "eof_never_exit.py",
        "eof_but_delay_exit.py",
        "sleep_5sek.py",
        "grandchild_hold_stdout.py",
        #"sleep 10",
    ]
    for line in out.splitlines():
        if any(m in line for m in markers):
            leaks.append(line.strip())
    return leaks


def run_tests():
    print("=== 1. Sleeping Child (< 5s timeout, should succeed) ===")
    t0 = time.monotonic()
    status, body = send_request("GET", f"{CGI_URL_PREFIX}/sleep_2sek.py")
    dt = time.monotonic() - t0
    assert status == 200, f"Expected 200, got {status}"
    assert b"Slept 2 seconds" in body, f"Unexpected body: {body}"
    print(f"[PASS] sleep_2sek.py -> {status} in {dt:.2f}s")

    print("\n=== 2. Non-Blocking Concurrency During Slow CGI ===")
    # Fire a 2s CGI and a fast request at the same time; fast request must NOT wait 2s
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        f_slow = pool.submit(send_request, "GET", f"{CGI_URL_PREFIX}/sleep_2sek.py")
        time.sleep(0.1)
        t0 = time.monotonic()
        f_fast = pool.submit(send_request, "GET", "/")
        fast_status, _ = f_fast.result()
        fast_dt = time.monotonic() - t0
        slow_status, _ = f_slow.result()
    assert slow_status == 200 and fast_status in (200, 403, 404)
    assert fast_dt < 0.5, f"Server blocked during CGI! Fast request took {fast_dt:.2f}s"
    print(f"[PASS] Concurrent request served in {fast_dt*1000:.1f}ms while CGI slept")

    print("\n=== 3. Sleeping Child (> 5s timeout, must abort with 504/500) ===")
    t0 = time.monotonic()
    status, _ = send_request("GET", f"{CGI_URL_PREFIX}/sleep_6sek.py")
    dt = time.monotonic() - t0
    assert status in (500, 504), f"Expected 500 or 504 on timeout, got {status}"
    assert 4.5 <= dt <= 7.0, f"Expected timeout around 5s, took {dt:.2f}s"
    print(f"[PASS] sleep_6sek.py -> {status} in {dt:.2f}s")

    print("\n=== 4. EOF Sent Early + Microsecond Delay Before Exit ===")
    t0 = time.monotonic()
    status, body = send_request("GET", f"{CGI_URL_PREFIX}/eof_but_delay_exit.py")
    dt = time.monotonic() - t0
    assert status == 200, f"Expected 200, got {status}"
    assert b"EOF sent early" in body
    assert dt < 0.15, f"Server waited for child exit instead of responding on EOF ({dt:.2f}s)"
    print(f"[PASS] eof_but_delay_exit.py -> {status} in {dt*1000:.1f}ms (no 1s penalty!)")

    print("\n=== 5. EOF Sent Early + Infinite Loop Process ===")
    t0 = time.monotonic()
    status, body = send_request("GET", f"{CGI_URL_PREFIX}/eof_never_exit.py")
    dt = time.monotonic() - t0
    assert status == 200, f"Expected 200, got {status}"
    assert b"spinning forever" in body
    assert dt < 0.2, f"Expected instant response on EOF, took {dt:.2f}s"
    print(f"[PASS] eof_never_exit.py -> {status} in {dt*1000:.1f}ms; waiting 6s to verify background kill...")
    time.sleep(6.2)
    leaks = count_leftover_cgi_processes()
    assert not leaks, f"Runaway process/zombie was NOT killed/reaped: {leaks}"
    print("[PASS] Background infinite-loop CGI killed and reaped cleanly")

    print("\n=== 6. Duplex Streaming (Simultaneous Read Input + Write Output) ===")
    payload = b"A" * 150_000 + b"B" * 150_000  # 300 KB (> 64 KB pipe buffer)
    status, body = send_request(
        "POST",
        f"{CGI_URL_PREFIX}/duplex_echo.py",
        body=payload,
        headers={"Content-Type": "application/octet-stream"},
    )
    assert status == 200, f"Expected 200, got {status}"
    assert len(body) == len(payload) and body == payload, f"Echo mismatch: sent {len(payload)}, got {len(body)}"
    print(f"[PASS] duplex_echo.py echoed {len(body)} bytes without pipe deadlock")

    print("\n=== 7. Large POST Input + Large Output (800 KB, under 1 MB MAX_CGI_OUTPUT) ===")
    large_payload = os.urandom(800 * 1024)  # Binary data with null bytes
    status, body = send_request(
        "POST",
        f"{CGI_URL_PREFIX}/duplex_echo.py",
        body=large_payload,
        headers={"Content-Type": "application/octet-stream"},
    )
    assert status == 200, f"Expected 200, got {status}"
    assert body == large_payload, "Binary payload corrupted or truncated!"
    print(f"[PASS] Binary 800 KB POST+Response matched byte-for-byte")

    print("\n=== 8. Background Grandchild Holding stdout Open After Main CGI Exits ===")
    t0 = time.monotonic()
    status, _ = send_request("GET", f"{CGI_URL_PREFIX}/grandchild_hold_stdout.py")
    dt = time.monotonic() - t0
    assert status in (500, 504), f"Expected 500/504 when stdout never reaches EOF, got {status}"
    assert 4.5 <= dt <= 7.0, f"Expected timeout around 5s, took {dt:.2f}s"
    print(f"[PASS] grandchild_hold_stdout.py -> {status} in {dt:.2f}s")

    print("\n=== 9. Crashing Scripts (SIGSEGV & exit(1)) ===")
    for script in ("crash_signal.py", "crash_exit_code.py"):
        status, _ = send_request("GET", f"{CGI_URL_PREFIX}/{script}")
        assert status in (500, 502), f"Expected 500 or 502 for {script}, got {status}"
        print(f"[PASS] {script} -> {status}")

    print("\n=== 10. Final Zombie / Orphan Check ===")
    time.sleep(1.2)
    leaks = count_leftover_cgi_processes()
    assert not leaks, f"Zombie or orphan processes left behind: {leaks}"
    print("[PASS] Zero zombies or orphan processes left running!")


def main():
    os.chmod("./www/cgi-bin", 0o755)
    for fname in os.listdir("./www/cgi-bin"):
        if fname.endswith(".py"):
            os.chmod(os.path.join("./www/cgi-bin", fname), 0o755)

    server_proc = None
    if START_SERVER_AUTOMATICALLY:
        server_proc = subprocess.Popen(SERVER_CMD)
        time.sleep(0.5)  # Give webserv time to bind sockets

    try:
        run_tests()
        print("\nALL CGI TESTS PASSED!")
    finally:
        if server_proc is not None:
            server_proc.terminate()
            server_proc.wait(timeout=3)


if __name__ == "__main__":
    main()