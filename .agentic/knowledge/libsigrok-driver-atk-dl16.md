<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-driver-atk-dl16

Paths below are relative to `05_Software/libsigrok/` unless they start with
`02_Tools/`, `04_HardwareDocu/` or `05_Software/`.

## Routing

- Signals: ALIENTEK ATK DL16 (Plus/Pro), driver id `atk-dl16`, USB 1A86:FFCC,
  16-channel logic capture, DL16 trigger, threshold, RLE, continuous mode,
  PWM0/PWM1 generators, DL16 short captures.
- First entry point: `src/hardware/atk-dl16/protocol.h` (wire constants and
  their rationale), then `04_HardwareDocu/ATK_DL16/Protocol_Extraction.md`
  sections 16 to 18, which supersede earlier sections where they conflict.
- Focused tests: driver presence only (`02_Tools/build/verify_linux_stage.sh`,
  `02_Tools/test/appimage_runtime_smoke.sh`,
  `02_Tools/test/arm64_appimage_runtime_smoke.sh`); behavior is bench-verified.
- Look-alikes elsewhere: USB helpers -> `libsigrok-transport-comm`; upstream
  logic analyzers such as kingst-la2016 (whose PWM channel-group pattern this
  driver follows; the wire protocol is unrelated) ->
  `libsigrok-drivers-la-usb-vendor`; the other first-party driver ->
  `libsigrok-driver-hantek-dso3062l`.

## Purpose and boundaries

First-party libusb driver for the ALIENTEK ATK DL16 16-channel logic analyzer
and its two PWM generator outputs, written in this repository from the
vendor's GPL-3.0 ATK-Logic sources and USB captures (`protocol.h:30-40`,
protocol document section 1). The FPGA image is resident: the driver uploads
no firmware or bitstream and only toggles the FPGA reset line with MCU command
0x87. The 1 GHz rate, the vendor "Auto" mode, the identity query and the
bootloader are not used.

## Public interface

- Driver `atk-dl16`, long name `ALIENTEK ATK DL16`; registered by
  `configure.ac:345` (libusb) and `Makefile.am:446-450`.
- USB VID 0x1A86, PID 0xFFCC, interface 0, bulk OUT 0x02, bulk IN 0x81; matched
  by VID:PID only; scan option `conn` (bus.address). Windows needs a WinUSB
  binding.
- Channels: logic `D0`..`D15` (index n = bit n of the sample word, enabled) in
  group `Logic`; disabled channels `PWM0` and `PWM1`, each in its own group.

| Key | Access | Values | Default |
|---|---|---|---|
| SAMPLERATE | GET/SET/LIST | 1, 2, 4, 5, 10, 20, 25, 40, 50, 100, 200, 250, 500 MHz | 10 MHz |
| LIMIT_SAMPLES | GET/SET/LIST | 1024 .. 256000000 | 1000000 |
| CAPTURE_RATIO | GET/SET | 1 .. 90 % | 1 |
| VOLTAGE_THRESHOLD | GET/SET/LIST | preset pairs at 0.6, 0.7, 0.9, 1.2, 1.5, 1.6, 2.5 V | 1.6 V |
| LOGIC_THRESHOLD_CUSTOM | GET/SET | volts | 1.6 |
| CONTINUOUS | GET/SET | stream instead of buffer | false |
| RLE | GET/SET | run-length encoded transfer | false |
| TRIGGER_MATCH | LIST | ZERO, ONE, RISING, FALLING, EDGE | — |
| PWM0/PWM1: ENABLED, OUTPUT_FREQUENCY, DUTY_CYCLE | GET/SET | bool; (0, 20 MHz]; (0, 100) % | false, 1000 Hz, 50 % |

- Acquisition: a 10 ms timer source reads up to 48 x 64 KiB per poll; samples
  are sent as logic packets with unit size 2; the trigger fires in hardware.

## Invariants

- OUT frames are `[0x0A][cmd][len][data][0x0B][CRC32 LE]` with the reflected
  CRC-32 over cmd..data (`protocol.c:48-73`, `129-146`; document sections 10
  and 15).
- Acquisition commands 0x11, 0x12 and 0x15 follow an 8-byte zero lead, are
  padded to 2048 bytes and word-interleaved (word i to `(i%4)*512 + (i/4)*2`);
  PWM command 0x17 is sent short (`protocol.c:75-92`, `148-153`, `378`, `394`;
  document section 14).
- 0x87 SetReset is a raw 512-byte MCU write `0a 87 <state>` without length,
  footer or CRC (`protocol.c:186-205`; document section 16).
- 0x11 carries 13 bytes: flags (buffer, RLE), threshold (sign bit 7, tenths of
  a volt), rate index + 1, depth and trigger depth as 5-byte little-endian
  values (`protocol.c:226-269`).
- 0x12 carries 9 bytes: eight nibble-pair bytes (even channel in the high
  nibble; 0xF enabled without condition, 0x0 disabled, ZERO 0x8, ONE 0xC,
  RISING 0x9, FALLING 0xA, EDGE 0xB) plus an "instantly" flag set when no
  match is configured (`protocol.c:277-357`).
- Arming order: wake (0x87 01), 50 ms, drain, 0x11, 50 ms, 0x12, and no 0x15
  while arming (`protocol.c:811-829`; document sections 16 and 17).
- Frames are ignored until the 0x12 acknowledgement with status 3 or the first
  data frame; another status fails the run (`protocol.c:609-631`, `698-715`).
- Each de-interleaved 2048-byte IN block holds one frame at offset 0; data
  frames carry one channel's bits, transposed least significant bit first into
  16-bit samples, emitting only the length common to all channels
  (`protocol.c:535-639`).
- RLE is byte-level `[count][value]`, with split pairs carried across frames
  (`protocol.c:485-533`).
- The order-3 frame holds the trigger position and, in buffer mode, the
  expected byte count per channel; completion is reached on those counts, the
  sample limit, end-of-capture plus four empty polls, or 10 s without data
  (`protocol.c:640-697`, `865-974`).
- Teardown sends 0x15, drains, then sends 0x87 00 unless a PWM generator is
  enabled (`api.c:567-606`, `protocol.c:759-791`).
- PWM period is round(200 MHz / f) and high time round(period x duty / 100),
  applied immediately while the device is open and at open otherwise
  (`protocol.c:364-426`, `api.c:245-255`, `390-424`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| USB ids, endpoints, opcodes, framing | `src/hardware/atk-dl16/protocol.h` | bench scan and capture |
| Sample rate or threshold tables | tables at the top of `protocol.c` | bench capture of a known square |
| Config keys, ranges, defaults, groups | `api.c` options, `config_get/set/list`, `scan` | `sigrok-cli -d atk-dl16 --show` |
| Command encoding (0x11, 0x12, 0x17, 0x87) | `atk_dl16_send_param`, `parse_trigger`, `send_trigger`, `pwm`, `set_reset` | debug log and bench trigger test |
| Arming, read loop, completion | `atk_dl16_receive_data`, `handle_block`, `atk_dl16_drain` | repeated buffered captures |
| Unpacking or RLE | `flush_samples`, `chan_append[_rle]` | single-channel square test |
| Teardown and PWM keep-awake | `dev_acquisition_stop` in `api.c` | stop, then capture again |
| Registration | `configure.ac:345`, `Makefile.am:446-450` | `02_Tools/build/verify_linux_stage.sh` |

## Key behaviors

- `REQ-PLAT-b9d74ed5` — driver registered as `atk-dl16`.
- `REQ-FUNC-4a87bdfa` — devices found by USB 1A86:FFCC.
- `REQ-FUNC-c517e6ad` — 16 logic channels plus PWM0/PWM1 groups.
- `REQ-FUNC-492a5cdf` — only the 13-entry sample rate table is accepted.
- `REQ-FUNC-936096fa` — sample limit range 1024 to 256000000.
- `REQ-DATA-f6ea6d41` — exact sample count in buffered mode.
- `REQ-FUNC-47828854` — hardware trigger at the configured capture ratio.
- `REQ-DATA-dc104bf8` — threshold encoded in tenths of a volt.
- `REQ-FUNC-179cc7f1` — captures armed by waking the resident FPGA.
- `REQ-DATA-3ba8c454` — channel bitstreams transposed into logic samples.
- `REQ-REL-c9816d3e` — short captures reported against announced counts.
- `REQ-REL-ff7453f7` — clean stop and FPGA parking.
- `REQ-FUNC-d3dc4e70` — PWM generators programmed from frequency and duty.
- RLE transfer and continuous streaming (no req).

## Files

- `src/hardware/atk-dl16/api.c` — options, scan, configuration, acquisition start/stop, PWM groups.
- `src/hardware/atk-dl16/protocol.c` — framing, CRC, command encoding, receive loop, unpacking.
- `src/hardware/atk-dl16/protocol.h` — USB ids, endpoints, opcodes, sizes, device context.
- `04_HardwareDocu/ATK_DL16/Protocol_Extraction.md` — recovered protocol and bench results (evidence).
