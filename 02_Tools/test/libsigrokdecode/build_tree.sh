#!/usr/bin/env bash
# Build libsigrokdecode, its Check suite and the srd_drive harness inside the
# AppImage builder, in a copy of the tree, so autotools never writes into
# 05_Software. Incremental: a second run only rebuilds what changed.
#
#   bash 02_Tools/test/libsigrokdecode/build_tree.sh OUT_DIR
#
# Leaves OUT_DIR/src (configured tree, tests/main) and OUT_DIR/srd_drive.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd -- "${HERE}/../../.." && pwd)"
SRC="${REPO}/05_Software/libsigrokdecode"
OUT="${1:?usage: build_tree.sh OUT_DIR}"
JOBS="$(nproc)"

mkdir -p "${OUT}/src"
cp -a -u "${SRC}/." "${OUT}/src/"
cd "${OUT}/src"
[ -f configure ] || ./autogen.sh >"${OUT}/autogen.log" 2>&1
[ -f Makefile ] || ./configure >"${OUT}/configure.log" 2>&1
make -j"${JOBS}" >"${OUT}/make.log" 2>&1
make -j"${JOBS}" check TESTS= >"${OUT}/make-check-build.log" 2>&1

if [ ! -x "${OUT}/srd_drive" ] || [ "${HERE}/srd_drive.c" -nt "${OUT}/srd_drive" ] \
   || [ .libs/libsigrokdecode.so -nt "${OUT}/srd_drive" ]; then
    # shellcheck disable=SC2046
    gcc -std=c11 -Wall -Wextra -Werror -O1 -o "${OUT}/srd_drive" "${HERE}/srd_drive.c" \
        -I"${OUT}/src" $(pkg-config --cflags glib-2.0 python3-embed) \
        -L"${OUT}/src/.libs" -lsigrokdecode -Wl,-rpath,"${OUT}/src/.libs" \
        $(pkg-config --libs glib-2.0 python3-embed)
fi
