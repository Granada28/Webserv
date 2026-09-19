#!/bin/bash
# ─────────────────────────────────────────────────────────────────────────────
# ConfigParser test suite
# ─────────────────────────────────────────────────────────────────────────────

BINARY="./webserv"
PASS=0
FAIL=0
TMPDIR_LOCAL="/tmp/webserv_tests"
mkdir -p "$TMPDIR_LOCAL"

GREEN='\033[0;32m'
RED='\033[0;31m'
CYAN='\033[0;36m'
RESET='\033[0m'

run_test() {
    local desc="$1"
    local config="$2"
    local expect_exit="$3"   # 0 = should succeed, 1 = should fail
    local expect_msg="$4"    # substring to find in output (optional)

    local file="$TMPDIR_LOCAL/test_$$.conf"
    echo "$config" > "$file"

    # Run with 2s timeout so a successful start doesn't hang forever
    output=$(timeout 2s $BINARY "$file" 2>&1)
    actual_exit=$?
    # timeout returns 124; treat that as 0 (server started, ran fine)
    [ $actual_exit -eq 124 ] && actual_exit=0

    local ok=1
    [ "$actual_exit" -ne "$expect_exit" ] && ok=0
    if [ -n "$expect_msg" ] && ! echo "$output" | grep -q "$expect_msg"; then
        ok=0
    fi

    if [ $ok -eq 1 ]; then
        echo -e "  ${GREEN}PASS${RESET}  $desc"
        PASS=$((PASS + 1))
    else
        echo -e "  ${RED}FAIL${RESET}  $desc"
        echo -e "        exit=$actual_exit (expected $expect_exit)"
        [ -n "$expect_msg" ] && echo -e "        expected msg: '$expect_msg'"
        echo -e "        output: $output"
        FAIL=$((FAIL + 1))
    fi
    rm -f "$file"
}

echo ""
echo -e "${CYAN}══════════════════════════════════════════════════════${RESET}"
echo -e "${CYAN}  ConfigParser Test Suite                              ${RESET}"
echo -e "${CYAN}══════════════════════════════════════════════════════${RESET}"
echo ""

# ── Usage / argument checks ──────────────────────────────────────────────────
echo "[ Usage ]"
output=$($BINARY 2>&1); ex=$?
if [ $ex -eq 1 ] && echo "$output" | grep -q "Usage"; then
    echo -e "  ${GREEN}PASS${RESET}  No argument -> usage error"
    PASS=$((PASS+1))
else
    echo -e "  ${RED}FAIL${RESET}  No argument should print Usage (exit=1)"
    FAIL=$((FAIL+1))
fi

output=$($BINARY /nonexistent_42_test.conf 2>&1); ex=$?
if [ $ex -eq 1 ] && echo "$output" | grep -q "cannot open"; then
    echo -e "  ${GREEN}PASS${RESET}  Nonexistent file -> error"
    PASS=$((PASS+1))
else
    echo -e "  ${RED}FAIL${RESET}  Nonexistent file should fail"
    FAIL=$((FAIL+1))
fi
echo ""

# ── Valid configs ────────────────────────────────────────────────────────────
echo "[ Valid configs ]"
run_test "Minimal server block" \
    "server { listen 8181; root /tmp; }" \
    0 "Config loaded: 1"

run_test "Port only (no host)" \
    "server { listen 9090; root /tmp; }" \
    0 "Config loaded"

run_test "Host:port format" \
    "server { listen 127.0.0.1:8282; root /tmp; }" \
    0 "Config loaded"

run_test "server_name directive" \
    "server { listen 8383; server_name localhost example.com; root /tmp; }" \
    0 "Config loaded"

run_test "Multiple server blocks" \
    "server { listen 8484; root /tmp; } server { listen 8585; root /tmp; }" \
    0 "Config loaded: 2"

run_test "error_page single code" \
    "server { listen 8686; root /tmp; error_page 404 /404.html; }" \
    0 "Config loaded"

run_test "error_page multiple codes" \
    "server { listen 8787; root /tmp; error_page 500 502 503 /5xx.html; }" \
    0 "Config loaded"

run_test "client_max_body_size M suffix" \
    "server { listen 8888; root /tmp; client_max_body_size 10M; }" \
    0 "Config loaded"

run_test "client_max_body_size K suffix" \
    "server { listen 8889; root /tmp; client_max_body_size 512K; }" \
    0 "Config loaded"

run_test "client_max_body_size G suffix" \
    "server { listen 8890; root /tmp; client_max_body_size 1G; }" \
    0 "Config loaded"

run_test "location with allowed_methods" \
    "server { listen 8891; root /tmp; location / { allowed_methods GET POST; } }" \
    0 "Config loaded"

run_test "location autoindex on" \
    "server { listen 8892; root /tmp; location /files { autoindex on; } }" \
    0 "Config loaded"

run_test "location autoindex off" \
    "server { listen 8893; root /tmp; location /files { autoindex off; } }" \
    0 "Config loaded"

run_test "location with index" \
    "server { listen 8894; root /tmp; location / { index index.html; } }" \
    0 "Config loaded"

run_test "location with upload_store" \
    "server { listen 8895; root /tmp; location /up { upload_store /tmp/uploads; } }" \
    0 "Config loaded"

run_test "location with cgi_pass and cgi_ext" \
    "server { listen 8896; root /tmp; location /cgi { cgi_pass /usr/bin/python3; cgi_ext .py; } }" \
    0 "Config loaded"

run_test "location cgi_ext without dot" \
    "server { listen 8897; root /tmp; location /cgi { cgi_ext py; } }" \
    0 "Config loaded"

run_test "location return redirect" \
    "server { listen 8898; root /tmp; location /old { return 301 /new; } }" \
    0 "Config loaded"

run_test "location return 302" \
    "server { listen 8899; root /tmp; location /g { return 302 https://github.com; } }" \
    0 "Config loaded"

run_test "comment lines ignored" \
    "# this is a comment
     server { # inline comment
         listen 8900;
         root /tmp; # another comment
     }" \
    0 "Config loaded"

run_test "location client_max_body_size override" \
    "server { listen 8901; root /tmp; client_max_body_size 1M; location /up { client_max_body_size 50M; } }" \
    0 "Config loaded"

run_test "default.conf (full example)" \
    "" 0 ""   # tested separately below
# Override: test the actual default.conf
output=$(timeout 2s $BINARY config/default.conf 2>&1); ex=$?
[ $ex -eq 124 ] && ex=0
if [ $ex -eq 0 ] && echo "$output" | grep -q "Config loaded: 3"; then
    echo -e "  ${GREEN}PASS${RESET}  default.conf loads 3 server blocks"
    PASS=$((PASS+1))
else
    echo -e "  ${RED}FAIL${RESET}  default.conf should load 3 blocks (got: $output)"
    FAIL=$((FAIL+1))
fi
echo ""

# ── Invalid configs — must fail with exit 1 ──────────────────────────────────
echo "[ Invalid configs — must be rejected ]"
run_test "No server blocks" \
    "# empty file" \
    1 "no server blocks"

run_test "Missing listen directive" \
    "server { root /tmp; }" \
    1 "missing 'listen'"

run_test "Port out of range (high)" \
    "server { listen 99999; root /tmp; }" \
    1 "out of range"

run_test "Port out of range (zero)" \
    "server { listen 0; root /tmp; }" \
    1 "out of range"

run_test "Invalid port (letters)" \
    "server { listen abc; root /tmp; }" \
    1 "invalid port"

run_test "Duplicate listen" \
    "server { listen 8181; listen 8182; root /tmp; }" \
    1 "duplicate 'listen'"

run_test "Unknown HTTP method PATCH" \
    "server { listen 8181; location / { allowed_methods PATCH; } }" \
    1 "unknown HTTP method"

run_test "Unknown HTTP method PUT" \
    "server { listen 8181; location / { allowed_methods GET PUT; } }" \
    1 "unknown HTTP method"

run_test "error_page code too low (200)" \
    "server { listen 8181; root /tmp; error_page 200 /ok.html; }" \
    1 "out of range"

run_test "error_page code too high (999)" \
    "server { listen 8181; root /tmp; error_page 999 /err.html; }" \
    1 "out of range"

run_test "return code not 3xx-5xx (200)" \
    "server { listen 8181; root /tmp; location / { return 200 /ok; } }" \
    1 "out of range"

run_test "client_max_body_size invalid suffix" \
    "server { listen 8181; root /tmp; client_max_body_size 10X; }" \
    1 "unknown size suffix"

run_test "client_max_body_size non-numeric" \
    "server { listen 8181; root /tmp; client_max_body_size abc; }" \
    1 "invalid size value"

run_test "Missing closing brace" \
    "server { listen 8181; root /tmp;" \
    1 "end of file"

run_test "autoindex invalid value" \
    "server { listen 8181; root /tmp; location / { autoindex yes; } }" \
    1 "invalid 'autoindex'"

run_test "Top-level garbage token" \
    "garbage { listen 8181; }" \
    1 "expected 'server'"

echo ""
echo -e "${CYAN}══════════════════════════════════════════════════════${RESET}"
echo -e "  Results: ${GREEN}${PASS} passed${RESET}  ${RED}${FAIL} failed${RESET}"
echo -e "${CYAN}══════════════════════════════════════════════════════${RESET}"
echo ""

# Exit with failure if any test failed
[ $FAIL -eq 0 ]
