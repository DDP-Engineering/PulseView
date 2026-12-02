#!/usr/bin/env bash
# The root VERSION file holds a valid product version, and product_version.sh
# accepts only SemVer x.y.z[-pre] and maps a pre-release to Debian's tilde.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
HELPER="${HERE}/../build/product_version.sh"

fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }
expect() {
    local got
    got="$(bash "${HELPER}" "${@:2}")" || fail "rejected: ${*:2}"
    [ "${got}" = "$1" ] || fail "${*:2} gave '${got}', expected '$1'"
}

bash "${HELPER}" >/dev/null || fail "the root VERSION file is not a valid product version"

expect 0.1.0 --value 0.1.0
expect 1.2.0-beta.1 --value 1.2.0-beta.1
expect 1.2.0~beta.1 --debian --value 1.2.0-beta.1
expect 0.1.0 --debian --value 0.1.0

for bad in 1.2 01.0.0 1.0.0+build v1.0.0 "1.0.0 " 1.0.0-beta..1 ""; do
    if bash "${HELPER}" --value "${bad}" >/dev/null 2>&1; then
        fail "accepted invalid version '${bad}'"
    fi
done

printf 'product version: all assertions passed\n'
