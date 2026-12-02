#!/usr/bin/env bash
# Print the product version from the root VERSION file, the one source of the
# product version (01_Documentation/Releases.md).
#
#   product_version.sh [--debian] [--value VERSION | REPO]
#
# --debian  print the Debian upstream form: the pre-release hyphen becomes a
#           tilde, so 0.2.0~beta.1 sorts before 0.2.0 as SemVer requires.
# --value   check and print VERSION instead of reading the file.

set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd -- "${SCRIPT_DIR}/../.." && pwd)"
DEBIAN=0
VALUE=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --debian) DEBIAN=1; shift ;;
        --value)  VALUE="${2:?--value needs a version}"; shift 2 ;;
        -*)       echo "error: unknown option: $1" >&2; exit 2 ;;
        *)        REPO="$1"; shift ;;
    esac
done

if [ -z "${VALUE}" ]; then
    FILE="${REPO}/VERSION"
    [ -f "${FILE}" ] || { echo "error: missing ${FILE}" >&2; exit 1; }
    VALUE="$(head -n 1 "${FILE}" | tr -d '\r')"
fi

# SemVer x.y.z with an optional pre-release of dot-separated alphanumeric
# identifiers; no build metadata, which the package names add themselves.
SEMVER='^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-[0-9A-Za-z]+(\.[0-9A-Za-z]+)*)?$'
[[ "${VALUE}" =~ ${SEMVER} ]] \
    || { echo "error: version is not x.y.z or x.y.z-pre: ${VALUE}" >&2; exit 1; }

if [ "${DEBIAN}" -eq 1 ]; then
    VALUE="${VALUE/-/\~}"
fi
printf '%s\n' "${VALUE}"
