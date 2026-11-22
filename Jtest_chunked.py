#!/usr/bin/env python3
import http.client
import socket
import sys
import time

HOST = "127.0.0.1"
PORT = 8080
CGI_PATH = "/cgi-bin/echo_body.py"

def test_small_multichunk():
    print("--- Test 1: Small Multi-Chunk Request ---")
    chunks = [b"Hello, ", b"chunked ", b"world! ", b"1234567890"]
    expected = b"".join(chunks)

    def chunk_gen():
        for c in chunks:
            yield c

    conn = http.client.HTTPConnection(HOST, PORT, timeout=10)
    # Do NOT pass "Transfer-Encoding" in headers when using encode_chunked=True,
    # otherwise http.client skips chunk framing!
    conn.request(
        "POST",
        CGI_PATH,
        body=chunk_gen(),
        headers={"Content-Type": "text/plain"},
        encode_chunked=True,
    )
    res = conn.getresponse()
    body = res.read()
    conn.close()

    received_header = res.getheader("X-Received-Bytes")
    assert res.status == 200, f"Expected 200 OK, got {res.status} {res.reason}"
    assert received_header == str(len(expected)), (
        f"CGI reported {received_header} bytes, expected {len(expected)}"
    )
    assert body == expected, f"Body mismatch!\nExpected: {expected!r}\nGot:      {body!r}"
    print(f"[PASS] Status {res.status}, {len(body)}/{len(expected)} bytes verified.\n")


def test_raw_split_chunks_and_extensions():
    print("--- Test 2: Raw Socket Split Packets & Chunk Extensions ---")
    # Tests chunk extensions (;ext=val) and chunks split mid-header / mid-payload across TCP sends
    wire_parts = [
        b"POST " + CGI_PATH.encode() + b" HTTP/1.1\r\n",
        f"Host: {HOST}:{PORT}\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n".encode(),
        b"5;ext=foo\r\nHel",
        b"lo\r\n7;bar=123\r\n World!\r\n",
        b"0\r\n\r\n",
    ]
    expected = b"Hello World!"

    sock = socket.create_connection((HOST, PORT), timeout=10)
    for part in wire_parts:
        sock.sendall(part)
        time.sleep(0.02)  # Force separate recv() calls on the server

    raw_response = b""
    while True:
        data = sock.recv(4096)
        if not data:
            break
        raw_response += data
    sock.close()

    header_block, _, body = raw_response.partition(b"\r\n\r\n")
    status_line = header_block.split(b"\r\n")[0].decode("ascii", errors="replace")
    assert "200" in status_line, f"Expected 200 OK, got: {status_line}"
    assert body == expected, f"Body mismatch!\nExpected: {expected!r}\nGot:      {body!r}"
    print(f"[PASS] {status_line}, {len(body)}/{len(expected)} bytes verified.\n")

def test_100mb_chunked():
    print("--- Test 3: 100 MB Chunked Stress Test (ubuntu_tester equivalent) ---")
    total_size = 100_000_000
    chunk_size = 1_000_000  # 100 chunks of 1 MB
    num_chunks = total_size // chunk_size

    single_chunk = (b"0123456789ABCDEF" * (chunk_size // 16 + 1))[:chunk_size]
    expected = single_chunk * num_chunks

    def chunk_generator():
        for _ in range(num_chunks):
            yield single_chunk

    start = time.time()
    conn = http.client.HTTPConnection(HOST, PORT, timeout=30)
    # Remove "Transfer-Encoding" from headers and set encode_chunked=True
    conn.request(
        "POST",
        CGI_PATH,
        body=chunk_generator(),
        headers={"Content-Type": "application/octet-stream"},
        encode_chunked=True,
    )
    res = conn.getresponse()
    body = res.read()
    conn.close()
    elapsed = time.time() - start

    received_header = res.getheader("X-Received-Bytes")
    assert res.status == 200, f"Expected 200 OK, got {res.status} {res.reason}"
    assert received_header == str(total_size), (
        f"CGI stdin received {received_header} bytes, expected {total_size}"
    )
    assert len(body) == total_size, (
        f"Returned body length is {len(body)}, expected {total_size}"
    )
    assert body == expected, "Returned 100 MB content does not match sent payload!"
    print(f"[PASS] 100 MB roundtrip verified in {elapsed:.2f}s!\n")
    

if __name__ == "__main__":
    try:
        test_small_multichunk()
        test_raw_split_chunks_and_extensions()
        test_100mb_chunked()
        print("ALL CHUNKED TESTS PASSED!")
    except AssertionError as e:
        print(f"\n[FAIL] {e}", file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        print(f"\n[ERROR] Connection/Runtime error: {e}", file=sys.stderr)
        sys.exit(1)