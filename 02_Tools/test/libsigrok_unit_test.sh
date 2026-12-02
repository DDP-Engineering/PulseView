#!/usr/bin/env bash
# libsigrok's own Check suites (REQ-REL-50615f6b): build 05_Software/libsigrok
# in the AppImage builder and run `make check`, which runs tests/main (public
# API, shared library) and tests/internal (driver and core internals, linked
# statically with libusb replaced by in-process fakes, so no device can be
# reached).
#
# The build tree lives in .work/char-tests/libsigrok/, mounted as the
# builder's /build, so it is incremental across runs and never shared with
# another build. The source is copied there first: autogen.sh writes into the
# tree it runs in, and the repository's copy stays clean.
#
#   bash 02_Tools/test/libsigrok_unit_test.sh
#
# Exit 0 when every check passes, 77 when the container engine or the builder
# image is missing, anything else on a build or test failure. A staging-dir
# argument passed by run_tests.sh is ignored: this tests source, not a stage.

set -euo pipefail

REPO="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
ENGINE="${BUILDER_ENGINE:-docker}"
TAG="pulseview-builder-appimage:latest"
WORK="${REPO}/.work/char-tests/libsigrok"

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
mkdir -p /build/src /build/obj /build/serialport
# The pinned libserialport, linked in statically, as the product build has
# it; without it every serial driver drops out of the build under test.
if [ ! -f /build/prefix/lib/libserialport.a ]; then
    cp -a /work/05_Software/libserialport/. /build/serialport/
    cd /build/serialport
    { ./autogen.sh && ./configure --prefix=/build/prefix --disable-shared \
        --with-pic && make -j"$(nproc)" install; } >/build/serialport.log 2>&1
fi
export PKG_CONFIG_PATH=/build/prefix/lib/pkgconfig
cp -a -u /work/05_Software/libsigrok/. /build/src/
cd /build/src
[ -x configure ] || ./autogen.sh >/build/autogen.log 2>&1
cd /build/obj
[ -f Makefile ] || ../src/configure >/build/configure.log 2>&1
make -j"$(nproc)" >/build/make.log 2>&1 || { tail -n 40 /build/make.log; exit 1; }
rc=0
make -j"$(nproc)" check >/build/check.log 2>&1 || rc=$?
for t in main internal; do
    [ -f "tests/${t}.log" ] || continue
    printf "tests/%s: " "${t}"
    grep -E "^[0-9]+%: Checks:" "tests/${t}.log" || echo "no summary"
    grep -E ":[EF]:" "tests/${t}.log" || true
done
[ "${rc}" -eq 0 ] || tail -n 40 /build/check.log
exit "${rc}"
'
