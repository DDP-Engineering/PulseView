#!/usr/bin/env bash
# Run libsigrokdecode's Check unit suite (make check) in the build tree that
# in_builder.sh prepared, and verify the build options it depends on: Check
# detected, IRMP support library built by default.

set -euo pipefail

OUT="${SRD_TEST_OUT:?run through in_builder.sh}"
FAILED=0
pass() { printf '    ok    %s\n' "$*"; }
fail() { printf '    FAIL  %s\n' "$*"; FAILED=$((FAILED + 1)); }

cd "${OUT}/src"
grep -qE '^ - check >= 0\.9\.4\.+ [0-9]' "${OUT}/configure.log" \
    && pass "configure detects Check" || fail "configure summary lacks Check"
grep -qE '^  - IRMP support library \.+ yes$' "${OUT}/configure.log" \
    && pass "configure enables IRMP by default" || fail "IRMP support library not 'yes'"
[ -f .libs/libirmp.so ] && pass "libirmp.so built" || fail "libirmp.so missing"
grep -q '^TESTS = tests/main' Makefile && pass "make check runs tests/main" \
    || fail "TESTS is not tests/main"

if make check >"${OUT}/make-check.log" 2>&1; then
    pass "make check"
else
    fail "make check (see ${OUT}/make-check.log)"
fi
grep -E '^[0-9]+%: Checks: ' tests/main.log || fail "no Check summary in tests/main.log"
grep -E ':[EF]:' tests/main.log || true

[ "${FAILED}" -eq 0 ] || exit 1
