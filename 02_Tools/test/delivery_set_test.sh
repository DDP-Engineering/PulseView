#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd -- "${HERE}/../.." && pwd)"
VERIFY="${REPO}/02_Tools/build/verify_delivery_set.sh"
COORDINATOR="${REPO}/02_Tools/build/build_delivery_set.ps1"
REV="abc123-dirty"
DEB_REV="abc123.dirty"
VERSION="1.2.0-beta.1"
DEB_VERSION="1.2.0~beta.1"

fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }

[ -f "${VERIFY}" ] || fail "delivery-set verifier does not exist"
[ -f "${COORDINATOR}" ] || fail "delivery-set coordinator does not exist"

for token in \
    'Windows x86_64 ZIP' \
    'Linux x86_64 AppImage' \
    'Linux x86_64 tarball' \
    'Raspberry Pi aarch64 AppImage' \
    'Raspberry Pi arm64 Debian package'; do
    grep -F -- "${token}" "${COORDINATOR}" >/dev/null \
        || fail "coordinator does not name phase: ${token}"
done

for command in \
    'build_windows_mxe.sh --stage' \
    'build_linux.sh' \
    'build_appimage.sh' \
    'build_appimage.sh --arch aarch64' \
    'build_deb.sh' \
    'package_windows.sh --rev' \
    'verify_delivery_set.sh --revision'; do
    grep -F -- "${command}" "${COORDINATOR}" >/dev/null \
        || fail "coordinator does not invoke: ${command}"
done

if command -v powershell.exe >/dev/null 2>&1; then
    PS_COORDINATOR=""
    if command -v cygpath >/dev/null 2>&1; then
        PS_COORDINATOR="$(cygpath -w "${COORDINATOR}")"
    elif command -v wslpath >/dev/null 2>&1; then
        PS_COORDINATOR="$(wslpath -w "${COORDINATOR}")"
    fi
    [ -n "${PS_COORDINATOR}" ] || fail "cannot map coordinator path for powershell.exe"
    PLAN="$(powershell.exe -NoProfile -ExecutionPolicy Bypass \
        -File "${PS_COORDINATOR}" -Plan | tr -d '\r')"
    for token in \
        'Windows x86_64 ZIP' \
        'Linux x86_64 AppImage' \
        'Linux x86_64 tarball' \
        'Raspberry Pi aarch64 AppImage' \
        'Raspberry Pi arm64 Debian package'; do
        grep -F -- "${token}" <<<"${PLAN}" >/dev/null \
            || fail "-Plan output omitted phase: ${token}"
    done
fi

TMP="$(mktemp -d)"
trap 'rm -rf -- "${TMP}"' EXIT

make_complete_set() {
    local dir="$1"
    mkdir -p "${dir}"
    printf 'windows\n' > "${dir}/pulseview-${VERSION}-${REV}-windows-x64.zip"
    printf 'linux appimage\n' > "${dir}/PulseView-x86_64.AppImage"
    printf 'linux tar\n' > "${dir}/pulseview-${VERSION}-${REV}-linux-x64.tar.gz"
    printf 'pi appimage\n' > "${dir}/PulseView-aarch64.AppImage"
    printf 'pi deb\n' > "${dir}/pulseview-ddp_${DEB_VERSION}+git${DEB_REV}_arm64.deb"
    printf 'Version: %s\nSource revision: %s\n' "${VERSION}" "${REV}" > "${dir}/README-AppImage.txt"
    printf 'Version: %s\nSource revision: %s\n' "${VERSION}" "${REV}" > "${dir}/README-AppImage-aarch64.txt"
}

GOOD="${TMP}/good"
make_complete_set "${GOOD}"
bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${GOOD}"

[ -f "${GOOD}/SHA256SUMS" ] || fail "complete set did not produce SHA256SUMS"
[ "$(wc -l < "${GOOD}/SHA256SUMS" | tr -d ' ')" = 5 ] \
    || fail "SHA256SUMS does not contain exactly five packages"
(cd "${GOOD}" && sha256sum --check SHA256SUMS >/dev/null) \
    || fail "generated checksums do not verify"

mapfile -t REQUIRED < <(awk '{print $2}' "${GOOD}/SHA256SUMS")
for missing in "${REQUIRED[@]}"; do
    CASE="${TMP}/missing-$(basename "${missing}" | tr '+.' '__')"
    make_complete_set "${CASE}"
    rm -f -- "${CASE}/${missing#\*}"
    if bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${CASE}" >/dev/null 2>&1; then
        fail "verifier accepted a set missing ${missing}"
    fi
    [ ! -e "${CASE}/SHA256SUMS" ] \
        || fail "failed verification left a checksum manifest"
done

DUPLICATE="${TMP}/duplicate"
make_complete_set "${DUPLICATE}"
printf 'duplicate\n' > "${DUPLICATE}/pulseview-1.1.0-${REV}-windows-x64.zip"
if bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${DUPLICATE}" >/dev/null 2>&1; then
    fail "verifier accepted two Windows packages"
fi
[ ! -e "${DUPLICATE}/SHA256SUMS" ] \
    || fail "duplicate failure left a checksum manifest"

WRONG_REV="${TMP}/wrong-revision"
make_complete_set "${WRONG_REV}"
printf 'Version: %s\nSource revision: stale\n' "${VERSION}" > "${WRONG_REV}/README-AppImage-aarch64.txt"
if bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${WRONG_REV}" >/dev/null 2>&1; then
    fail "verifier accepted mismatched AppImage provenance"
fi

WRONG_VERSION="${TMP}/wrong-version"
make_complete_set "${WRONG_VERSION}"
mv "${WRONG_VERSION}/pulseview-${VERSION}-${REV}-linux-x64.tar.gz" \
    "${WRONG_VERSION}/pulseview-1.1.0-${REV}-linux-x64.tar.gz"
if bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${WRONG_VERSION}" >/dev/null 2>&1; then
    fail "verifier accepted a package of another version"
fi

STALE_README="${TMP}/stale-readme-version"
make_complete_set "${STALE_README}"
printf 'Version: 1.1.0\nSource revision: %s\n' "${REV}" > "${STALE_README}/README-AppImage.txt"
if bash "${VERIFY}" --revision "${REV}" --version "${VERSION}" "${STALE_README}" >/dev/null 2>&1; then
    fail "verifier accepted an AppImage README of another version"
fi

if bash "${VERIFY}" --revision "${REV}" --version "1.2" "${GOOD}" >/dev/null 2>&1; then
    fail "verifier accepted a version that is not SemVer"
fi

printf 'PASS: complete delivery set is five exact same-version, same-revision packages with verified hashes\n'
