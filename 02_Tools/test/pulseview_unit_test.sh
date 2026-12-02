#!/usr/bin/env bash
# PulseView's Boost.Test suite (REQ-TEST-442012b8): build 05_Software/pulseview
# with ENABLE_TESTS in the AppImage builder, against libserialport, libsigrok
# (with its C++ bindings) and libsigrokdecode built from this repository, and
# run test/pulseview-test headless (QT_QPA_PLATFORM=offscreen). No device is
# reached: the tests use libsigrok's demo driver only.
#
# The build tree lives in .work/char-tests/pulseview/build/, mounted as the
# builder's /build, so it is incremental across runs and never shared with
# another build. Sources are copied there first, so the repository stays
# clean; headers are installed with their timestamps kept, so an unchanged
# library does not force a full PulseView rebuild. The Boost.Test report goes
# to that directory as test-report.txt.
#
#   bash 02_Tools/test/pulseview_unit_test.sh [-- boost.test arguments]
#
# Exit 0 when every test passes, 77 when the container engine or the builder
# image is missing, anything else on a build or test failure; a test run that
# takes over 15 minutes is killed and fails with 124. A staging-dir argument
# passed by run_tests.sh is ignored: this tests source, not a stage. Do not
# start two runs at once: they share the build tree.

set -euo pipefail

REPO="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
ENGINE="${BUILDER_ENGINE:-docker}"
TAG="pulseview-builder-appimage:latest"
WORK="${REPO}/.work/char-tests/pulseview/build"

TEST_ARGS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --) shift; TEST_ARGS=("$@"); break ;;
        *)  shift ;;
    esac
done

if ! command -v "${ENGINE}" >/dev/null 2>&1; then
    printf 'skip: container engine %s not found (run inside WSL)\n' "${ENGINE}"
    exit 77
fi
if ! "${ENGINE}" image inspect "${TAG}" >/dev/null 2>&1; then
    printf 'skip: builder image %s not present\n' "${TAG}"
    exit 77
fi

mkdir -p "${WORK}"

BUILDER_ENGINE="${ENGINE}" bash "${REPO}/02_Tools/build/run_in_builder.sh" \
    --image appimage --volume "${WORK}" --keep-volume -- \
    bash -c '
set -euo pipefail
PREFIX=/build/prefix
export PKG_CONFIG_PATH="${PREFIX}/lib/pkgconfig"
export LD_LIBRARY_PATH="${PREFIX}/lib"
JOBS="$(nproc)"
mkdir -p /build/src "${PREFIX}"

for name in libserialport libsigrok libsigrokdecode pulseview; do
    mkdir -p "/build/src/${name}"
    cp -a -u "/work/05_Software/${name}/." "/build/src/${name}/"
done

for name in libserialport libsigrok libsigrokdecode; do
    cd "/build/src/${name}"
    [ -x configure ] || ./autogen.sh >"/build/${name}-autogen.log" 2>&1
    [ -f Makefile ] || ./configure --prefix="${PREFIX}" \
        >"/build/${name}-configure.log" 2>&1
    make -j"${JOBS}" install INSTALL="install -p" >"/build/${name}-make.log" 2>&1 \
        || { tail -n 40 "/build/${name}-make.log"; exit 1; }
done
[ -f "${PREFIX}/lib/pkgconfig/libsigrokcxx.pc" ] \
    || { echo "error: libsigrok was built without its C++ bindings"; exit 1; }

mkdir -p /build/pulseview-obj
cd /build/pulseview-obj
[ -f Makefile ] || cmake /build/src/pulseview -G "Unix Makefiles" \
    -DENABLE_TESTS=y -DDISABLE_WERROR=y >/build/pulseview-cmake.log 2>&1 \
    || { tail -n 40 /build/pulseview-cmake.log; exit 1; }
make -j"${JOBS}" pulseview-test >/build/pulseview-make.log 2>&1 \
    || { grep -E "error|Error" /build/pulseview-make.log | head -n 60; exit 1; }

RUNTIME="$(mktemp -d)"
export HOME="${RUNTIME}" XDG_CONFIG_HOME="${RUNTIME}/config"
export XDG_RUNTIME_DIR="${RUNTIME}/run" QT_QPA_PLATFORM=offscreen
export SIGROKDECODE_DIR="${PREFIX}/share/libsigrokdecode/decoders"
mkdir -p "${XDG_RUNTIME_DIR}" && chmod 700 "${XDG_RUNTIME_DIR}"

rc=0
timeout 900 ./test/pulseview-test --log_level=error --report_level=detailed \
    --report_sink="${RUNTIME}/test-report.txt" "$@" \
    >"${RUNTIME}/test-run.log" 2>&1 || rc=$?
cp "${RUNTIME}/test-report.txt" "${RUNTIME}/test-run.log" /build/
grep -E "error|fatal|exception" "${RUNTIME}/test-run.log" | tail -n 80 || true
sed -n "1,4p" "${RUNTIME}/test-report.txt"
exit "${rc}"
' pulseview_unit_test ${TEST_ARGS[@]+"${TEST_ARGS[@]}"}
