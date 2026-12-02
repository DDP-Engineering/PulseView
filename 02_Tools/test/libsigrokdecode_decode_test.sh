#!/usr/bin/env bash
# REQ-FUNC-f9a157d9: decode generated captures through the real libsigrokdecode engine and decoders.
#
# Builds libsigrokdecode and the srd_drive harness in the AppImage builder,
# then runs every 02_Tools/test/libsigrokdecode/test_*.py module: each test
# feeds a generated capture through decoder stacks and asserts on the
# annotations, Python, binary, logic and meta output and the library log.
# Extra arguments select modules or a test name: [MODULE ...] [-k SUBSTR].
# A staging directory passed by run_tests.sh is ignored.
#
# Exit codes: 0 pass, 1 fail, 77 no container engine or builder image.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ARGS=()
for a in "$@"; do
    [ -d "${a}" ] || ARGS+=("${a}")
done
exec bash "${HERE}/libsigrokdecode/in_builder.sh" \
    python3 -B "${HERE}/libsigrokdecode/run.py" ${ARGS[@]+"${ARGS[@]}"}
