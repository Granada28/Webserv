#!/bin/bash
pkill -f "webserv config" 2>/dev/null
sleep 0.3
./webserv config/test.conf > /tmp/srv.log 2>&1 &
SRV=$!
sleep 0.5

PASS=0; FAIL=0

check() {
  local name="$1" expected="$2"
  shift 2
  local got
  got=$(curl -s --max-time 3 -o /dev/null -w "%{http_code}" "$@" 2>/dev/null)
  if [ "$got" = "$expected" ]; then
    echo "✅ PASS  $name  (HTTP $got)"
    PASS=$((PASS+1))
  else
    echo "❌ FAIL  $name  (got HTTP $got, expected $expected)"
    FAIL=$((FAIL+1))
  fi
}

check "GET /"                   "200" "http://127.0.0.1:8080/"
check "GET /nonexistent → 404"  "404" "http://127.0.0.1:8080/nonexistent"
check "POST / with body → 200"  "200" -X POST -d "x=1" "http://127.0.0.1:8080/"
check "DELETE / → 405"          "405" -X DELETE "http://127.0.0.1:8080/"
check "GET /uploads (dir) → 200" "200" "http://127.0.0.1:8080/uploads"

echo ""
echo "--- startup errors ---"
OUT=$(./webserv 2>&1)
echo "No args:          $OUT"
OUT=$(./webserv /no_such.conf 2>&1)
echo "Bad config file:  $OUT"

kill $SRV 2>/dev/null
wait $SRV 2>/dev/null

echo ""
echo "Results: $PASS passed, $FAIL failed"
