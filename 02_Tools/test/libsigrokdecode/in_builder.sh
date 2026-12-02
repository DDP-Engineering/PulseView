#!/usr/bin/env bash
# Run a command against a fresh libsigrokdecode build inside the AppImage
# builder. Shared by the libsigrokdecode_*_test.sh entry points: exits 77 when
# no container engine or builder image is available, otherwise builds the tree
# under .work/char-tests/libsigrokdecode and runs the command there.
#
#   bash 02_Tools/test/libsigrokdecode/in_builder.sh CMD...
#
# CMD runs with SRD_TEST_OUT set to the build directory.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd -- "${HERE}/../../.." && pwd)"
ENGINE="${BUILDER_ENGINE:-docker}"
IMAGE_TAG="${BUILDER_TAG:-pulseview-builder-appimage:latest}"
VOLUME="${SRD_TEST_VOLUME:-pulseview-chartest-libsigrokdecode}"

if [ -f /.dockerenv ] || [ -f /run/.containerenv ]; then
    export SRD_TEST_OUT="${SRD_TEST_OUT:-${REPO}/.work/char-tests/libsigrokdecode}"
    bash "${HERE}/build_tree.sh" "${SRD_TEST_OUT}"
    cd "${SRD_TEST_OUT}"
    exec "$@"
fi

command -v "${ENGINE}" >/dev/null 2>&1 \
    || { printf 'skip: %s unavailable; run this in WSL or Linux\n' "${ENGINE}" >&2; exit 77; }
"${ENGINE}" image inspect "${IMAGE_TAG}" >/dev/null 2>&1 \
    || { printf 'skip: builder image %s not present\n' "${IMAGE_TAG}" >&2; exit 77; }

CMD=()
for a in "$@"; do
    case "${a}" in
        "${REPO}"/*) CMD+=("/work/${a#"${REPO}"/}") ;;
        *) CMD+=("${a}") ;;
    esac
done
exec bash "${REPO}/02_Tools/build/run_in_builder.sh" --image appimage --tag "${IMAGE_TAG}" \
    --volume "${VOLUME}" --keep-volume -- bash /work/02_Tools/test/libsigrokdecode/in_builder.sh "${CMD[@]}"
