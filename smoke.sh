#!/usr/bin/env bash
# Phase 1-2 checks: health, login, role protection.
set -euo pipefail
BASE=${BASE:-http://localhost:8080}
AE=${ADMIN_EMAIL:-admin@test.local}; AP=${ADMIN_PASSWORD:-Test-12345-Pass}
J=$(mktemp -d)
code() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
fail() { echo "SMOKE FAIL: $*"; exit 1; }

curl -fsS "$BASE/health" >/dev/null || fail "/health"
[ "$(code "$BASE/login")" = 200 ] || fail "login page"
[ "$(code "$BASE/admin/users")" = 302 ] || fail "anonymous should be redirected from /admin/users"
[ "$(code "$BASE/courses")" = 302 ] || fail "anonymous should be redirected from /courses"
[ "$(code -c "$J/a" -d "email=$AE&password=$AP" "$BASE/login")" = 302 ] || fail "admin login"
[ "$(code -b "$J/a" "$BASE/admin/users")" = 200 ] || fail "admin users page"
[ "$(code -c "$J/s" -d 'full_name=Smoke+Student&email=smoke@test.local&password=Student-12345' "$BASE/register")" = 302 ] || fail "register"
[ "$(code -b "$J/s" "$BASE/admin/users")" = 403 ] || fail "student must get 403 on /admin/users"
echo "smoke OK"
