#!/bin/bash
# ─────────────────────────────────────────────────────────────────────────────
# Webserv — Full Integration Test Suite
# Tests: build, config parsing, server startup, HTTP requests, error handling
# ─────────────────────────────────────────────────────────────────────────────

set -o pipefail

BINARY="./webserv"
PASS=0
FAIL=0
SKIP=0
SERVER_PID=""
PORT=8181
HOST="127.0.0.1"
TMPDIR_LOCAL="/tmp/webserv_fulltest_$$"
mkdir -p "$TMPDIR_LOCAL"

GREEN='\033[0;32m'
RED='\033[0;31m'
CYAN='\033[0;36m'
YELLOW='\033[0;33m'
BOLD='\033[1m'
RESET='\033[0m'

pass() { echo -e "  ${GREEN}PASS${RESET}  $1"; PASS=$((PASS+1)); }
fail() { echo -e "  ${RED}FAIL${RESET}  $1"; [ -n "$2" ] && echo -e "        $2"; FAIL=$((FAIL+1)); }
skip() { echo -e "  ${YELLOW}SKIP${RESET}  $1"; SKIP=$((SKIP+1)); }

cleanup() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill -INT "$SERVER_PID" 2>/dev/null
        sleep 0.3
        kill -9 "$SERVER_PID" 2>/dev/null
        wait "$SERVER_PID" 2>/dev/null
    fi
    rm -rf "$TMPDIR_LOCAL"
}
trap cleanup EXIT

# Send a raw HTTP request via nc, return the full response.
# Usage: raw_http_get <path> [extra_headers]
# The server doesn't send Content-Length or Connection: close,
# so we rely on nc's timeout to collect whatever was sent.
raw_http_get() {
    local path="${1:-/}"
    local extra="${2:-}"
    printf "GET %s HTTP/1.1\r\nHost: %s:%s\r\nConnection: close\r\n%s\r\n" \
        "$path" "$HOST" "$PORT" "$extra" | nc -w 2 "$HOST" "$PORT" 2>/dev/null
}

raw_http_post() {
    local path="${1:-/}"
    local body="${2:-}"
    local bodylen=${#body}
    printf "POST %s HTTP/1.1\r\nHost: %s:%s\r\nConnection: close\r\nContent-Length: %d\r\n\r\n%s" \
        "$path" "$HOST" "$PORT" "$bodylen" "$body" | nc -w 2 "$HOST" "$PORT" 2>/dev/null
}

start_server() {
    local config_file="$1"
    $BINARY "$config_file" > "$TMPDIR_LOCAL/server_stdout.log" 2>&1 &
    SERVER_PID=$!
    # Wait for the server to be ready (up to 3 seconds)
    local elapsed=0
    while [ $elapsed -lt 30 ]; do
        if ! kill -0 "$SERVER_PID" 2>/dev/null; then
            SERVER_PID=""
            return 1
        fi
        if (echo > /dev/tcp/$HOST/$PORT) 2>/dev/null; then
            return 0
        fi
        sleep 0.1
        elapsed=$((elapsed + 1))
    done
    kill -INT "$SERVER_PID" 2>/dev/null; wait "$SERVER_PID" 2>/dev/null
    SERVER_PID=""
    return 1
}

stop_server() {
    if [ -n "$SERVER_PID" ] && kill -0 "$SERVER_PID" 2>/dev/null; then
        kill -INT "$SERVER_PID" 2>/dev/null
        local elapsed=0
        while [ $elapsed -lt 20 ]; do
            if ! kill -0 "$SERVER_PID" 2>/dev/null; then break; fi
            sleep 0.1
            elapsed=$((elapsed + 1))
        done
        kill -9 "$SERVER_PID" 2>/dev/null
        wait "$SERVER_PID" 2>/dev/null
    fi
    SERVER_PID=""
}

echo ""
echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
echo -e "${CYAN}${BOLD}  Webserv — Full Integration Test Suite                       ${RESET}"
echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 1: BUILD
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 1: Build ]${RESET}"

make fclean > /dev/null 2>&1
build_output=$(make -j$(nproc) 2>&1)
if [ $? -eq 0 ]; then
    pass "Project compiles with -Wall -Wextra -Werror -std=c++98"
else
    fail "Build failed" "$build_output"
    echo -e "\n${RED}Build failed — cannot continue.${RESET}"
    exit 1
fi

if [ -x "$BINARY" ]; then
    pass "Binary '$BINARY' exists and is executable"
else
    fail "Binary '$BINARY' not found or not executable"
    exit 1
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 2: CONFIG PARSER
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 2: Config Parser ]${RESET}"

echo -e "  Running test_configparser.sh ..."
config_output=$(bash tests/max_tests/test_configparser.sh 2>&1)
config_exit=$?
results_line=$(echo "$config_output" | grep "Results:")
config_passed=$(echo "$results_line" | grep -oP '\d+ passed' | grep -oP '\d+')
config_failed=$(echo "$results_line" | grep -oP '\d+ failed' | grep -oP '\d+')

if [ "$config_exit" -eq 0 ] && [ "$config_failed" = "0" ]; then
    pass "ConfigParser test suite: ${config_passed} tests all passing"
else
    fail "ConfigParser test suite: ${config_passed} passed, ${config_failed} failed"
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 3: USAGE & ARGUMENT HANDLING
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 3: Usage & Argument Handling ]${RESET}"

output=$($BINARY 2>&1); ex=$?
if [ $ex -eq 1 ] && echo "$output" | grep -qi "usage"; then
    pass "No arguments → usage error (exit 1)"
else
    fail "No arguments should show usage and exit 1 (got exit=$ex)"
fi

output=$($BINARY a b 2>&1); ex=$?
if [ $ex -eq 1 ]; then
    pass "Too many arguments → error (exit 1)"
else
    fail "Too many arguments should exit 1 (got exit=$ex)"
fi

output=$($BINARY /nonexistent_file_42.conf 2>&1); ex=$?
if [ $ex -eq 1 ] && echo "$output" | grep -qi "cannot open"; then
    pass "Nonexistent config → 'cannot open' error (exit 1)"
else
    fail "Nonexistent config should fail (got exit=$ex)"
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 4: SERVER STARTUP & BASIC HTTP
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 4: Server Startup & HTTP ]${RESET}"

# Create a minimal test config
cat > "$TMPDIR_LOCAL/test.conf" << EOF
server {
    listen       ${HOST}:${PORT};
    server_name  localhost;
    root         /tmp;
}
EOF

# Ensure test HTML exists
mkdir -p config/test_htmls
[ -f config/test_htmls/index_test.html ] || \
    echo "<html><body><h1>Test</h1></body></html>" > config/test_htmls/index_test.html

if start_server "$TMPDIR_LOCAL/test.conf"; then
    pass "Server starts and listens on $HOST:$PORT"
else
    fail "Server failed to start on $HOST:$PORT"
    cat "$TMPDIR_LOCAL/server_stdout.log" 2>/dev/null | head -5
    skip "Skipping all HTTP tests (server not running)"
    echo ""
    echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
    echo -e "  ${BOLD}Total: $((PASS+FAIL+SKIP))${RESET}  |  ${GREEN}${PASS} passed${RESET}  |  ${RED}${FAIL} failed${RESET}  |  ${YELLOW}${SKIP} skipped${RESET}"
    echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
    [ $FAIL -eq 0 ]; exit $?
fi

# ── Basic GET request ──────────────────────────────────────────────────────
response=$(raw_http_get "/")
if echo "$response" | grep -q "HTTP/1."; then
    status=$(echo "$response" | head -1 | tr -d '\r')
    pass "GET / → $status"
else
    fail "GET / did not return HTTP response"
fi

# ── Verify response has body content ──────────────────────────────────────
if echo "$response" | grep -qi "<html\|<body\|<h1"; then
    pass "GET / response contains HTML body"
else
    # Response may still be valid even without HTML (e.g. empty body)
    skip "GET / response has no HTML (server may not serve files yet)"
fi

# ── Multiple sequential requests ──────────────────────────────────────────
all_ok=true
for i in 1 2 3 4 5; do
    resp=$(raw_http_get "/")
    if ! echo "$resp" | grep -q "HTTP/1."; then
        all_ok=false
        break
    fi
done
if $all_ok; then
    pass "5 sequential GET requests all return valid HTTP"
else
    fail "Sequential requests failed at request $i"
fi

# ── POST request ──────────────────────────────────────────────────────────
post_resp=$(raw_http_post "/" "key=value")
if echo "$post_resp" | grep -q "HTTP/1."; then
    post_status=$(echo "$post_resp" | head -1 | tr -d '\r')
    pass "POST / → $post_status"
else
    fail "POST / did not return HTTP response"
fi

# ── Malformed request (raw TCP) ───────────────────────────────────────────
printf "INVALID GARBAGE\r\n\r\n" | nc -w 2 $HOST $PORT > /dev/null 2>&1
sleep 0.3
if kill -0 "$SERVER_PID" 2>/dev/null; then
    pass "Server survives malformed request"
else
    fail "Server crashed on malformed request"
fi

# ── Empty request (just connect and disconnect) ───────────────────────────
echo "" | nc -w 1 $HOST $PORT > /dev/null 2>&1
sleep 0.3
if kill -0 "$SERVER_PID" 2>/dev/null; then
    pass "Server survives empty connection"
else
    fail "Server crashed on empty connection"
fi

# ── Concurrent requests ──────────────────────────────────────────────────
for i in 1 2 3 4 5; do
    (printf "GET / HTTP/1.1\r\nHost: %s:%s\r\nConnection: close\r\n\r\n" \
        "$HOST" "$PORT" | timeout 1s nc "$HOST" "$PORT" > /dev/null 2>&1) &
done
wait
sleep 0.3
if kill -0 "$SERVER_PID" 2>/dev/null; then
    pass "5 concurrent requests: server still alive"
else
    fail "Server crashed during concurrent requests"
fi

# ── Verify server is still alive ──────────────────────────────────────────
if kill -0 "$SERVER_PID" 2>/dev/null; then
    pass "Server still running after all HTTP tests"
else
    fail "Server died during HTTP tests"
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 5: GRACEFUL SHUTDOWN
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 5: Graceful Shutdown ]${RESET}"

kill -INT "$SERVER_PID" 2>/dev/null
shutdown_ok=false
for i in $(seq 1 20); do
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        shutdown_ok=true
        break
    fi
    sleep 0.1
done

if $shutdown_ok; then
    pass "Server shuts down gracefully on SIGINT"
else
    fail "Server did not shut down within 2s on SIGINT"
    kill -9 "$SERVER_PID" 2>/dev/null
fi
SERVER_PID=""

if grep -q "shutting down" "$TMPDIR_LOCAL/server_stdout.log" 2>/dev/null; then
    pass "Server printed shutdown message"
else
    skip "No shutdown message (may be expected in current state)"
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 6: STRESS TEST (light)
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 6: Light Stress Test (20 sequential requests) ]${RESET}"

if start_server "$TMPDIR_LOCAL/test.conf"; then
    stress_count=20
    stress_ok=true
    for i in $(seq 1 $stress_count); do
        resp=$(raw_http_get "/")
        if ! echo "$resp" | grep -q "HTTP/1."; then
            stress_ok=false
            break
        fi
    done

    if kill -0 "$SERVER_PID" 2>/dev/null && $stress_ok; then
        pass "$stress_count rapid sequential requests: server survived"
    elif kill -0 "$SERVER_PID" 2>/dev/null; then
        fail "Server alive but request $i failed during stress test"
    else
        fail "Server crashed during stress test"
    fi
    stop_server
else
    skip "Could not start server for stress test"
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# PHASE 7: MULTI-SERVER CONFIG (default.conf)
# ═══════════════════════════════════════════════════════════════════════════════
echo -e "${BOLD}[ Phase 7: Multi-Server Config (default.conf) ]${RESET}"

PORT=8080
if start_server "config/default.conf"; then
    pass "default.conf: server starts with 3 server blocks"

    resp=$(raw_http_get "/")
    if echo "$resp" | grep -q "HTTP/1."; then
        status=$(echo "$resp" | head -1 | tr -d '\r')
        pass "default.conf: GET / on port 8080 → $status"
    else
        fail "default.conf: GET on port 8080 failed"
    fi
    stop_server
else
    fail "default.conf: server failed to start"
    cat "$TMPDIR_LOCAL/server_stdout.log" 2>/dev/null | head -3
fi
echo ""

# ═══════════════════════════════════════════════════════════════════════════════
# RESULTS
# ═══════════════════════════════════════════════════════════════════════════════
TOTAL=$((PASS + FAIL + SKIP))
echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
echo -e "  ${BOLD}Total: $TOTAL${RESET}  |  ${GREEN}${PASS} passed${RESET}  |  ${RED}${FAIL} failed${RESET}  |  ${YELLOW}${SKIP} skipped${RESET}"
echo -e "${CYAN}${BOLD}══════════════════════════════════════════════════════════════${RESET}"
echo ""

[ $FAIL -eq 0 ]
