#!/usr/bin/env bash
# Bench check of a real ATK-DL16: REQ-FUNC-4a87bdfa REQ-FUNC-c517e6ad REQ-FUNC-936096fa REQ-FUNC-492a5cdf REQ-DATA-3ba8c454 REQ-DATA-f6ea6d41 REQ-FUNC-d3dc4e70 REQ-DATA-dc104bf8 REQ-DATA-e8cacfab REQ-FUNC-12f1fe0d REQ-FUNC-47828854 REQ-FUNC-179cc7f1 REQ-REL-c9816d3e REQ-REL-ff7453f7 REQ-REL-d03d892b REQ-REL-c4189fac
#
# Needs the DL16 on USB with WinUSB bound, the Windows staged tree, and a
# jumper from PWM0 to one logic input (D1 unless --loop says otherwise): the
# DL16's own generator is the test signal. Uses only the libsigrok driver
# through sigrok-cli; it never sends a raw opcode.
#
#   bash 02_Tools/test/bench_atk_dl16.sh [--stage DIR] [--loop D8] [--unplug]

set -euo pipefail

REPO="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
STAGE="${REPO}/07_Delivery/staging/pulseview-windows-x86_64"
LOOP=D1
UNPLUG=0
while [ $# -gt 0 ]; do
    case "$1" in
        --stage) STAGE="${2:?--stage needs a directory}"; shift 2 ;;
        --loop) LOOP="${2:?--loop needs a channel such as D8}"; shift 2 ;;
        --unplug) UNPLUG=1; shift ;;
        *) echo "usage: bash $0 [--stage DIR] [--loop Dn] [--unplug]" >&2; exit 2 ;;
    esac
done

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) ;;
    *) echo 'skip: the DL16 is bound to WinUSB on the Windows host; run this there'; exit 77 ;;
esac
PY="$(command -v python3 || command -v python || true)"
[ -n "${PY}" ] || { echo 'skip: no python'; exit 77; }
CLI="${STAGE}/sigrok-cli.exe"
[ -f "${CLI}" ] || { echo "error: no ${CLI}; stage a Windows build first" >&2; exit 1; }
CHECK="${REPO}/02_Tools/test/bench_atk_dl16_check.py"

TMP="$(mktemp -d)"
PASSED=0
FAILED=0
NOT_RUN=()
cleanup() {
    "${CLI}" -d atk-dl16 --channel-group PWM0 --config enabled=0 --set >/dev/null 2>&1 || true
    rm -rf "${TMP}"
}
trap cleanup EXIT

dl16() { "${CLI}" -d atk-dl16 "$@"; }
pass() { PASSED=$((PASSED + 1)); printf 'PASS %s: %s\n' "$1" "$2"; }
fail() { FAILED=$((FAILED + 1)); printf 'FAIL %s: %s\n' "$1" "$2"; }

# pwm0 FREQ_HZ DUTY_PERCENT: start the generator that feeds the loop input.
pwm0() {
    dl16 --channel-group PWM0 --set \
        --config "enabled=1:output_frequency=$1:output_duty_cycle=$2" >"${TMP}/pwm.log" 2>&1
    ! grep -q 'Failed to set' "${TMP}/pwm.log" || { cat "${TMP}/pwm.log" >&2; return 1; }
}

# capture NAME SIGROK_CLI_ARGS...: write NAME.sr and NAME.err.
capture() {
    local name="$1"
    shift
    rm -f "${TMP}/${name}.sr"
    dl16 "$@" -o "${TMP}/${name}.sr" >"${TMP}/${name}.out" 2>"${TMP}/${name}.err" || true
}

# expect REQ WHAT NAME ANALYZER_ARGS...: run the analyzer on NAME.sr.
expect() {
    local req="$1" what="$2" name="$3" result
    shift 3
    if [ ! -s "${TMP}/${name}.sr" ]; then
        fail "${req}" "${what}: no capture ($(tr '\n' ' ' <"${TMP}/${name}.err"))"
    elif result="$("${PY}" "${CHECK}" "${TMP}/${name}.sr" "$@")"; then
        pass "${req}" "${what} ${result#ok }"
    else
        fail "${req}" "${what}: ${result}"
    fi
}

# refused REQ WHAT SIGROK_CLI_ARGS...: the driver must refuse the option.
refused() {
    local req="$1" what="$2"
    shift 2
    local log
    log="$(dl16 "$@" --set 2>&1 || true)"
    if grep -q 'Failed to set device option' <<<"${log}"; then
        pass "${req}" "${what} is refused"
    else
        fail "${req}" "${what} was accepted"
    fi
}

SCAN="$("${CLI}" --driver atk-dl16 --scan 2>&1 || true)"
FOUND="$(grep -c 'ATK DL16' <<<"${SCAN}" || true)"
[ "${FOUND}" -gt 0 ] || { echo 'skip: no ATK-DL16 on USB'; exit 77; }
echo "sigrok-cli: ${CLI}; loop: PWM0 -> ${LOOP}"
if [ "${FOUND}" -eq 1 ]; then pass REQ-FUNC-4a87bdfa 'scan finds exactly one DL16'
else fail REQ-FUNC-4a87bdfa "scan finds ${FOUND} DL16 entries"; fi

SHOW="$(dl16 --show 2>&1 || true)"
missing=""
for name in D0 D1 D2 D3 D4 D5 D6 D7 D8 D9 D10 D11 D12 D13 D14 D15 PWM0 PWM1 Logic; do
    grep -qw -- "${name}" <<<"${SHOW}" || missing="${missing} ${name}"
done
if [ -z "${missing}" ]; then pass REQ-FUNC-c517e6ad '--show lists D0-D15, PWM0, PWM1 and Logic'
else fail REQ-FUNC-c517e6ad "--show lacks${missing}"; fi

refused REQ-FUNC-936096fa '--samples 300000000' --config limit_samples=300000000
refused REQ-FUNC-936096fa '--samples 100' --config limit_samples=100
refused REQ-FUNC-492a5cdf 'samplerate 3 MHz' --config samplerate=3m
refused REQ-DATA-e8cacfab 'a 13 V threshold' --config logic_threshold_custom=13
refused REQ-FUNC-12f1fe0d 'the non-preset threshold pair 1.0-1.0' --config voltage_threshold=1.0-1.0
refused REQ-FUNC-d3dc4e70 'PWM at 30 MHz' --channel-group PWM0 --config output_frequency=30000000

pwm0 1000000 50
capture min --config samplerate=10m --samples 1024
expect REQ-FUNC-936096fa '1024 samples are accepted:' min --channel "${LOOP}" --samples 1024

# Every rate in the table, against PWM0 at a hundredth of it: 100-sample period.
for rate in 1m 2m 4m 5m 10m 20m 25m 40m 50m 100m 200m 250m 500m; do
    hz=$(( ${rate%m} * 1000000 ))
    pwm0 $((hz / 100)) 50
    capture "rate${rate}" --config "samplerate=${rate}" --samples 20000
    expect REQ-FUNC-492a5cdf "${rate}Hz, PWM0 at rate/100:" "rate${rate}" --channel "${LOOP}" \
        --samplerate "${hz}" --samples 20000 --period 100 --high 50 --unique
done

pwm0 1000000 50
capture buffered --config samplerate=10m --samples 100000
expect REQ-DATA-f6ea6d41 '100000 buffered samples at 10 MHz, only the loop input carries PWM0:' \
    buffered --channel "${LOOP}" --samples 100000 --period 10 --unique
capture single --config samplerate=10m --samples 100000 -C "${LOOP}"
expect REQ-DATA-3ba8c454 "only ${LOOP} enabled:" single --channel "${LOOP}" --samples 100000 --period 10

pwm0 1000000 25
capture duty25 --config samplerate=100m --samples 20000
expect REQ-FUNC-d3dc4e70 'PWM0 1 MHz at 25 %:' duty25 --channel "${LOOP}" --period 100 --high 25
pwm0 1000000 33.3
capture duty33 --config samplerate=200m --samples 20000
expect REQ-FUNC-d3dc4e70 'PWM0 1 MHz at 33.3 % (67 high ticks):' duty33 --channel "${LOOP}" --period 200 --high 67
NOT_RUN+=('REQ-FUNC-d3dc4e70 PWM1 at 2 MHz, 50 % (needs PWM1 wired or a scope)')

pwm0 1000000 50
capture low_threshold --config samplerate=10m:logic_threshold_custom=1.6 --samples 20000
expect REQ-DATA-dc104bf8 'threshold 1.6 V sees PWM0:' low_threshold --channel "${LOOP}" --period 10
capture high_threshold --config samplerate=10m:logic_threshold_custom=6.0 --samples 20000
expect REQ-DATA-dc104bf8 'threshold 6.0 V is above PWM0:' high_threshold --channel "${LOOP}" --constant
NOT_RUN+=('REQ-DATA-dc104bf8 D0 held at 1.4 V DC between 1.2 V and 1.6 V (needs a DC source)')

# A 1000-sample period, so a trigger placed anywhere but the edge is caught.
pwm0 10000 50
for edge in r f; do
    [ "${edge}" = r ] && kind=rising || kind=falling
    capture "trigger_${edge}" --config samplerate=10m:captureratio=25 --samples 20000 -t "${LOOP}=${edge}"
    expect REQ-FUNC-47828854 "trigger ${LOOP}=${edge} at 25 %:" "trigger_${edge}" --channel "${LOOP}" \
        --samples 20000 --edge-at 5000 --edge "${kind}"
done

pwm0 1000000 50
short=0
bad=0
for run in $(seq 1 20); do
    capture "repeat${run}" --config samplerate=10m --samples 200000
    if grep -q 'Short capture: device sent' "${TMP}/repeat${run}.err"; then
        short=$((short + 1))
    elif ! "${PY}" "${CHECK}" "${TMP}/repeat${run}.sr" --channel "${LOOP}" --samples 200000 >/dev/null 2>&1; then
        bad=$((bad + 1))
    fi
done
if [ "${bad}" -eq 0 ]; then pass REQ-REL-c9816d3e "20 back-to-back runs: $((20 - short)) full, ${short} reported short"
else fail REQ-REL-c9816d3e "${bad} of 20 runs neither full nor reported short"; fi
if [ "${short}" -eq 0 ]; then pass REQ-FUNC-179cc7f1 '20 back-to-back runs all complete'
else fail REQ-FUNC-179cc7f1 "${short} of 20 back-to-back runs came back short"; fi

dl16 --config samplerate=1m --continuous -O null >"${TMP}/cont.out" 2>"${TMP}/cont.err" &
CONT=$!
sleep 3
kill "${CONT}" 2>/dev/null || true
wait "${CONT}" 2>/dev/null || true
capture after_stop --config samplerate=10m --samples 100000
expect REQ-REL-d03d892b 'buffered capture right after an interrupted continuous one, PWM0 still running:' \
    after_stop --channel "${LOOP}" --samples 100000 --period 10
if grep -qi 'error' "${TMP}/after_stop.err"; then
    fail REQ-REL-ff7453f7 "capture after the stop logged: $(grep -i error "${TMP}/after_stop.err" | head -1)"
else
    pass REQ-REL-ff7453f7 'no USB error after stopping a continuous capture'
fi

if [ "${UNPLUG}" -eq 1 ]; then
    dl16 --config samplerate=1m --continuous -O null >"${TMP}/unplug.out" 2>"${TMP}/unplug.err" &
    CONT=$!
    echo '>>> unplug the DL16 now (60 s)'
    for _ in $(seq 1 60); do kill -0 "${CONT}" 2>/dev/null || break; sleep 1; done
    kill "${CONT}" 2>/dev/null || true
    wait "${CONT}" 2>/dev/null || true
    if grep -q 'Bulk read failed' "${TMP}/unplug.err"; then
        pass REQ-REL-c4189fac 'unplugging ends the continuous capture with a bulk read error'
    else
        fail REQ-REL-c4189fac "no bulk read error after the unplug: $(tr '\n' ' ' <"${TMP}/unplug.err")"
    fi
    echo '>>> plug the DL16 back in'
else
    NOT_RUN+=('REQ-REL-c4189fac unplug during a continuous capture (pass --unplug)')
fi

echo
for item in "${NOT_RUN[@]}"; do echo "not run: ${item}"; done
echo "=== ${PASSED} passed, ${FAILED} failed, ${#NOT_RUN[@]} not run"
[ "${FAILED}" -eq 0 ]
