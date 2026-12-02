<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-sensors

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: thermometer, hygrometer, CO logger and sound level meter drivers:
  `appa-55ii`, `center-309`, `voltcraft-k204`, `mic-98581`, `mic-98583`,
  `mastech-ms6514`, `uni-t-ut32x`, `lascar-el-usb`, `testo`, `cem-dt-885x`,
  `colead-slm`, `kecheng-kc-330b`, `pce-322a`, `tondaj-sl-814`; temperature,
  humidity, sound pressure level, A/C weighting, fast/slow, memory download.
- First entry point: the driver's `protocol.c` (frame parser), then `api.c`
  (scan, keys).
- Focused tests: none.
- Look-alikes elsewhere: table-driven meter parsers ->
  `libsigrok-meter-parsers`; multimeters -> `libsigrok-drivers-dmm`; power and
  energy meters -> `libsigrok-drivers-energy-relay-misc`.

## Purpose and boundaries

Twelve upstream driver directories (14 driver ids) that turn vendor frames
from slow environmental meters into analog packets. Each keeps its own wire
decoding; none uses the shared meter-parser tables.

## Public interface

- Serial drivers take `conn` (required) and usually `serialcomm`, open the
  port at scan, and stop through `std_serial_dev_acquisition_stop`. USB
  drivers (lascar-el-usb, testo, kecheng-kc-330b) use a USB source and end in
  the event handler.
- Output: analog packets with temperature (C/F/K), relative humidity, carbon
  monoxide or sound pressure level in dB SPL with frequency (A, C, flat) and
  time (fast, slow) weighting flags, plus hold, max, min, average and relative
  flags where the device reports them.
- Streaming devices: appa-55ii, mastech-ms6514, uni-t-ut32x, mic-985xx,
  cem-dt-885x, pce-322a. Polled devices: center-3xx, colead-slm,
  tondaj-sl-814, testo, kecheng-kc-330b.
- Memory download (`data_source=Memory`): appa-55ii, mastech-ms6514,
  uni-t-ut32x, cem-dt-885x, kecheng-kc-330b, pce-322a; lascar-el-usb always
  downloads its stored log.

| Driver | Models | Transport | Quantities | Channels |
|---|---|---|---|---|
| `appa-55ii` | APPA 55II | serial 9600/8n1 | temperature | T1, T2 |
| `center-3xx` | Center 309, Voltcraft K204 | serial 9600/8n1, polled | temperature | T1-T4 |
| `mic-985xx` | MIC 98581/98583 | serial 38400/8n2 | temperature, humidity | 1 or 2 |
| `mastech-ms6514` | MS6514 | serial 9600/8n1 | temperature | T1, T2, T1-T2 |
| `uni-t-ut32x` | UT32x | serial 2400/8n1 | temperature | T1, T2, T1-T2 |
| `lascar-el-usb` | EL-USB-2/-CO models | libusb | temperature, humidity, CO | logger channels |
| `testo` | testo 435/635/735 | libusb (FTDI) | temperature, humidity, wind, pressure | one per probe |
| `cem-dt-885x` | DT-885x | serial 9600/8n1 | SPL | SPL |
| `colead-slm` | SL-5868P | serial 2400/8n1 | SPL | P1 |
| `kecheng-kc-330b` | KC-330B | libusb 1041:8101 | SPL | SPL |
| `pce-322a` | PCE-322A | serial 115200/8n1 | SPL | SPL |
| `tondaj-sl-814` | SL-814 | serial 9600/8e1 | SPL | P1 |

## Invariants

- A frame is decoded only after its driver-specific framing check passes
  (checksum, CRC, start/end bytes or ASCII pattern).
- The temperature unit comes from the device, not from configuration;
  appa-55ii, mic-985xx and testo always report Celsius.
- SPL weighting flags reflect the device state per frame; kecheng-kc-330b uses
  the host configuration in live mode and the log information in memory mode.
- cem-dt-885x and pce-322a have toggle commands only and toggle until the
  reported state matches the request.
- kecheng-kc-330b clears logger memory when it sends a configuration, so in
  memory mode it configures only at stop.
- Logger downloads announce the sample interval as metadata.
- uni-t-ut32x has no default `conn`, because any UT-D04 cable would match.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add a Center/Voltcraft or MIC model | device tables in `center-3xx/api.c` or `mic-985xx/api.c` | bench capture |
| Add a Lascar or Testo model | `lascar-el-usb/protocol.c` profiles; `testo/api.c` models | bench download or capture |
| SPL command codes or ranges | `cem-dt-885x/protocol.h`, `pce-322a/protocol.h`, `kecheng-kc-330b/protocol.h` | calibrator capture |
| Memory download flow | the download code in each logger driver | compare with the meter's recall |
| Default serial parameters | each driver's `scan()` | bench scan |

## Key behaviors

- `REQ-DATA-55ea1284` — frames failing their framing check are discarded.
- `REQ-DATA-42d555c7` — temperature tagged with the device-reported unit.
- `REQ-DATA-84b1a93b` — SPL readings carry frequency and time weighting.
- `REQ-FUNC-b23a1c63` — SPL settings pushed by toggling.
- `REQ-DATA-ee7d3ab0` — hold, extreme and relative modes reflected in flags.
- `REQ-FUNC-c78f23be` — stored readings downloaded from data loggers.
- `REQ-DATA-d8bf2f6b` — each thermometer probe on its own channel.
- `REQ-FUNC-f331bbd7` — acquisitions stop at the configured limits.
- testo, mastech-ms6514 and kecheng-kc-330b memory download behaviors (no
  req; see the adoption journal).

## Files

- `src/hardware/appa-55ii/api.c`, `protocol.c`, `protocol.h` — stream-detect
  scan, data source, frame parser, live and log decoding.
- `src/hardware/center-3xx/api.c`, `protocol.c`, `protocol.h` — device table,
  45-byte parser, polling.
- `src/hardware/mic-985xx/api.c`, `protocol.c`, `protocol.h` — device table,
  ASCII parser.
- `src/hardware/mastech-ms6514/api.c`, `protocol.c`, `protocol.h` — scan,
  18-byte parser, channel map.
- `src/hardware/uni-t-ut32x/api.c`, `protocol.c`, `protocol.h` — start and
  stop commands, 19-byte parser.
- `src/hardware/lascar-el-usb/api.c`, `protocol.c`, `protocol.h` — USB scan,
  configuration block, profiles, log decoding.
- `src/hardware/testo/api.c`, `protocol.c`, `protocol.h` — USB scan, FTDI
  setup, channel probe, CRC, decoding.
- `src/hardware/cem-dt-885x/api.c`, `protocol.c`, `protocol.h` — token state
  machine, toggles, log download.
- `src/hardware/colead-slm/api.c`, `protocol.c`, `protocol.h` — handshake and
  decoding.
- `src/hardware/kecheng-kc-330b/api.c`, `protocol.c`, `protocol.h` — identify,
  configuration, USB polling, log information.
- `src/hardware/pce-322a/api.c`, `protocol.c`, `protocol.h` — connect, live
  and memory parsers, toggles.
- `src/hardware/tondaj-sl-814/api.c`, `protocol.c`, `protocol.h` — init and
  request state machine, decoding.
