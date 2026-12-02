#!/usr/bin/env bash
# REQ-PLAT-fe3980e4: build libsigrokdecode with Check in the AppImage builder and run its unit suite.
#
# make check runs tests/main (core, decoder, inst and session suites), which
# no other 02_Tools script runs. The build also proves the configure defaults
# the suite relies on: Check detected and the IRMP library built.
# A staging directory passed by run_tests.sh is ignored.
#
# Exit codes: 0 pass, 1 fail, 77 no container engine or builder image.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
exec bash "${HERE}/libsigrokdecode/in_builder.sh" bash "${HERE}/libsigrokdecode/check_suite.sh"
