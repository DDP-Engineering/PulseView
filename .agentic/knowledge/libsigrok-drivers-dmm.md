<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-dmm

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `agilent-dmm`, `fluke-dmm`, `gmc-mh-1x-2x-rs232`,
  `gmc-mh-2x-bd232`, `norma-dmm`, `siemens-b102x`, `uni-t-ut181a`,
  `mooshimeter-dmm`; Agilent/Keysight U12xx, Fluke 87/89/187/189/199B/287/289,
  GMC METRAHit, Norma DM9xx, Siemens B102x, UNI-T UT181A, Mooshimeter over BLE.
- First entry point: the driver's `api.c` (scan, config), then `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: table-driven serial meters (`serial-dmm`,
  `uni-t-dmm`) and chip parsers -> `libsigrok-meter-parsers`; SCPI meters
  (`scpi-dmm`, `fluke-45`, `hp-3457a`) -> `libsigrok-drivers-scpi-instruments`;
  serial and BLE transport -> `libsigrok-transport-comm`.

## Purpose and boundaries

Six driver directories (eight driver ids) that turn dedicated multimeter
protocols into analog packets with value, quantity, unit, flags and digits.
They do not use the shared meter-parser tables or SCPI. All need serial
support except `mooshimeter-dmm`, which needs BlueZ and GIO.

## Public interface

- Scan requires `conn`; `serialcomm` falls back to a per-driver default.
  Each driver identifies the meter its own way, then creates one device with
  its analog channels.
- Acquisition sends the header and adds a serial or timer source; the driver
  polls (request/response) or listens to a stream; software limits end it.

| Driver | Devices | Transport | Protocol | Channels | Notable keys |
|---|---|---|---|---|---|
| `agilent-dmm` | 21 U12xx models | serial 9600/8n1 | SCPI-like ASCII (`*IDN?`, `FETC?`, `CONF?`) | P1, plus P2/P3 per model | sample rate, data source (live or log) |
| `fluke-dmm` | 7 Fluke models | serial, baud search | ASCII `ID`/`QM` | P1 | limits |
| `gmc-mh-1x-2x-rs232` | METRAHit send mode | serial 9600/6n1 | binary nibble stream | P1 | limits |
| `gmc-mh-2x-bd232` | METRAHit 2x bidirectional | serial 9600/8n1 | binary 14-byte messages | P1 | power off |
| `norma-dmm` / `siemens-b102x` | DM910-950, B1024-1028 | serial 4800/8n1 | ASCII `IDN?`, `STATUS?` | P1 | limits |
| `uni-t-ut181a` | UT181A | serial 9600/8n1 | binary frames with sum16 | P1-P4, bar | measured quantity, range, data source (live, saved, recordings) |
| `mooshimeter-dmm` | Mooshimeter | BLE GATT | sequenced frames, compressed config tree | CH1, CH2, P | channel configuration, sample rate, averaging |

## Invariants

- Without `conn` every scan returns no device.
- agilent-dmm runs one job at a time (fetch at the sample rate, configuration
  and status at 1 s) with a 300 ms job timeout; log data needs a model with
  log support and channel P1.
- fluke-dmm resends `QM` after its poll period or timeout.
- gmc-mh-2x-bd232 frames are 14 six-bit bytes with checksum
  `(64 - sum) & 0x3f` and a matching address; every tenth poll is a status
  request.
- norma-dmm accepts exactly 20 hex digits per status line.
- uni-t-ut181a frames carry a length and a sum16 checksum; reception resyncs
  on the magic; stop is deferred until monitor mode is switched off.
- mooshimeter-dmm accesses its configuration tree only after echoing the
  tree's CRC; CH1 and CH2 cannot both use the shared input.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add an Agilent/Keysight model | profile table in `agilent-dmm/api.c`, regex tables in `protocol.c` | bench scan and capture |
| Agilent unit or flag mapping | configuration and log decoders in `agilent-dmm/protocol.c` | calibrator readings |
| Add a Fluke model or family | `fluke-dmm/api.c` table, new `fluke-*.c` parser | bench capture |
| GMC or Norma decoding | `gmc-mh-1x-2x/protocol.c`, `norma-dmm/protocol.c` | calibrator readings |
| UT181A modes, ranges, packets, downloads | `uni-t-ut181a/protocol.h`, `protocol.c`, `api.c` | meter recall comparison |
| Mooshimeter channel modes or BLE layer | `mooshimeter-dmm/api.c`, `protocol.c`, `src/bt/bt_bluez.c` | BLE capture on Linux |

## Key behaviors

- `REQ-FUNC-744b9265` — meters identified by their identification reply.
- `REQ-DATA-161d77ce` — Agilent and UT181A readings mapped to quantity, unit, flags, digits.
- `REQ-DATA-487d21f4` — overload reported as a non-finite value.
- `REQ-FUNC-4154eb5f` — one channel per meter display.
- `REQ-FUNC-916c6f4a` — meter commands sent when settings change.
- `REQ-DATA-56a27084` — UT181A saved measurements and recordings downloaded.
- `REQ-PLAT-4d65fdd2` — Mooshimeter BLE connection and startup configuration.
- `REQ-FUNC-beab6aff` — acquisitions stop at the software limits.
- Fluke, Norma and GMC quantity mapping and Mooshimeter buffer mode (no req;
  see the adoption journal).

## Files

- `src/hardware/agilent-dmm/api.c`, `protocol.c`, `protocol.h` — profile
  table, IDN scan, job scheduler, receive tables, decoders.
- `src/hardware/fluke-dmm/api.c`, `protocol.c`, `protocol.h`, `fluke-18x.c`,
  `fluke-190.c`, `fluke-28x.c` — baud sweep, ID parsing, QM polling,
  per-family parsers.
- `src/hardware/gmc-mh-1x-2x/api.c`, `protocol.c`, `protocol.h` — send-mode
  and bidirectional drivers, decoders, message codec.
- `src/hardware/norma-dmm/api.c`, `protocol.c`, `protocol.h` — Norma and
  Siemens drivers, status polling, hex decoder.
- `src/hardware/uni-t-ut181a/api.c`, `protocol.c`, `protocol.h` — scan by
  state query, framing, commands, packet parser, downloads.
- `src/hardware/mooshimeter-dmm/api.c`, `protocol.c`, `protocol.h` — BLE scan,
  channel configuration, sequencing, configuration tree, sample feed.
