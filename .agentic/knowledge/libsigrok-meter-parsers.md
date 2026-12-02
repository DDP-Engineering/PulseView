<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-meter-parsers

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: multimeter models in the `serial-dmm` table (Fortune, Cyrustek,
  Metex, UNI-T, Voltcraft, Brymen, EEVblog 121GW, ...), the UT-D04 HID cable
  (`uni-t-dmm`), LCR meters (`serial-lcr`: DE-5000, UT612, Voltcraft 4080),
  the KERN scale, adding a meter that reuses a chip parser, packet sync,
  overload, digits, mode to quantity/unit mapping.
- First entry points: `src/hardware/serial-dmm/api.c` (model table, scan) and
  `src/hardware/serial-dmm/protocol.c` (receive loop); the chip parser in
  `src/dmm/<chip>.c`.
- Focused tests: none in `tests/` (`tests/driver_all.c` only initializes drivers).
- Look-alikes elsewhere: serial ports, HID cables, `serial_stream_detect` ->
  `libsigrok-transport-comm`; meters with their own driver directory ->
  `libsigrok-drivers-dmm`; thermometers and sound level meters ->
  `libsigrok-drivers-sensors`; `sr_analog_init`, `sr_sw_limits_*` ->
  `libsigrok-core-api` / `libsigrok-session-data`.

## Purpose and boundaries

Turns fixed- or variable-length packets from multimeters, LCR meters and a
KERN scale into analog datafeed packets with quantity, unit, flags and digits.
Each protocol family is one parser with a validity check and a parse routine;
four generic drivers declare devices as table entries that bind vendor, model,
default serial settings, packet size and parser callbacks. The parser
declarations sit in the dmm/lcr/scale block of `src/libsigrok-internal.h`
(lines 2368-2835, a `libsigrok-core-api` file).

## Public interface

- Fixed-length parser contract: `<FAMILY>_PACKET_SIZE`, a `struct <chip>_info`,
  `gboolean <x>_packet_valid(buf)` (sync check only) and
  `int <x>_parse(buf, &floatval, analog, info)` that sets value, quantity,
  unit, flags and digits; optional `details(analog, info)` post-processing and
  optional `packet_request(serial)` for polled meters.
- Multi-display parsers keep a `ch_idx` in their info struct and are called once
  per display (eev121gw, metex14 four-packet, ms2115b, bm52x, bm86x).
- Variable-length contract (bm85x): `valid_len(state, buf, len, &pkt_len)`
  returning `SR_PACKET_VALID/INVALID/NEED_RX`, `parse_len`, `after_open`.
- LCR contract: `struct lcr_parse_info { ch_idx; output_freq; circuit_model; }`;
  parse may be called with NULL value to collect frequency and model only.
- `serial-dmm`: `DMM()`, `DMM_CONN()` (default conn such as `hid/bu86x`,
  `hid/victor`) and `DMM_LEN()` entries; 69 models over the families qm1578,
  asycii, bm25x, bm52x, bm85x, bm86x, dtm0660, eev121gw, es519xx, fs9721,
  fs9922, m2110, mm38xr, metex14, ms2115b, ms8250d, rs9lcd, ut71x, vc870, vc96.
  Scan options CONN, SERIALCOMM; device options CONTINUOUS, LIMIT_SAMPLES,
  LIMIT_MSEC.
- `serial-lcr`: 6 models (ES51919-based DE-5000, MS5308, PeakTech 2170, UT612;
  VC4080-based PeakTech 2165, Voltcraft 4080); options LIMIT_FRAMES,
  LIMIT_MSEC, OUTPUT_FREQUENCY, EQUIV_CIRCUIT_MODEL.
- `uni-t-dmm`: 27 models over es519xx, fs9721, fs9922, ut372, ut71x, vc870,
  read through the UT-D04 USB/HID cable (CH9325 or HE2325U); conn is mandatory.
- `kern-scale`: 1 model, KERN EW 6200-2NM, "1200/8n2", 14- or 15-byte packets.

## Invariants

- `serial-dmm` scan uses the table conn/serialcomm unless options override
  them, runs `after_open` and `packet_request`, and accepts a device only when
  `serial_stream_detect` finds a valid packet within 3000 ms
  (`src/hardware/serial-dmm/api.c:62-118`).
- Receive validates before parsing: a packet is examined once `packet_size`
  bytes are buffered, an invalid position advances one byte, NEED_RX waits;
  leftover bytes move to the buffer front and a full unprocessed buffer is
  dropped (`src/hardware/serial-dmm/protocol.c:157-234`).
- The info struct is zeroed once per packet; each channel starts with no
  quantity, and a sample is sent only for a set quantity on an enabled channel
  (`src/hardware/serial-dmm/protocol.c:64-100`).
- Polled meters get a new request after each processed packet and after each
  request timeout.
- Parsers set encoding and spec digits to the negative decimal exponent; most
  families report overload as infinity; continuity is boolean, diode readings
  are voltage with the DIODE and DC flags.
- `uni-t-dmm` sets the cable baud rate with a HID feature report on first poll,
  reads 8-byte chunks whose low nibble of byte 0 counts data bytes, and clears
  bit 7 for 7-bit chipsets (`src/hardware/uni-t-dmm/protocol.c:98-259`).
- `serial-lcr` wraps each packet's values in a frame, preceded by meta packets
  when frequency or circuit model changed.
- Every receive loop stops the acquisition through `sr_sw_limits_check`.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Serial meter reusing an existing chip parser | new `DMM(...)` entry in `src/hardware/serial-dmm/api.c` | replay a captured stream through a virtual serial port |
| Same meter over the UT-D04 cable | new `DMM(...)` entry in `src/hardware/uni-t-dmm/api.c`; parity-mask list in its `protocol.c` | CH9325 cable |
| Polled meter | request, timeout and delay arguments of the table entry | mock serial recording writes |
| New fixed-length chip protocol | `src/dmm/<chip>.c`, declarations in the dmm block of `src/libsigrok-internal.h`, `Makefile.am`, table entry | packet replay |
| Variable-length or stateful protocol | `DMM_LEN` entry with `valid_len`, `parse_len`, `after_open` | packet replay |
| Multi-display meter | `ch_idx` in the info struct; channel setup in serial-dmm `api.c` | scan and channel names |
| Quantity/unit/flags or digits of a family | that parser's flag and range tables | one packet per mode and range |
| Resync or buffering | receive functions of the four drivers' `protocol.c` | garbage-injection replay |
| New ES51919-based LCR meter | `LCR_ES51919(...)` in `src/hardware/serial-lcr/api.c` | packet replay |
| New KERN scale model | `SCALE(...)` in `src/hardware/kern-scale/api.c` | packet replay |

## Key behaviors

- `REQ-FUNC-aae75cc8` — serial meters detected only on a valid packet.
- `REQ-REL-05644f1d` — invalid bytes are skipped to resynchronize.
- `REQ-DATA-bd944967` — samples only for recognized quantities on enabled channels.
- `REQ-DATA-fc8f9446` — overload reported as infinity.
- `REQ-DATA-9de0f439` — digits from the decoded decimal exponent.
- `REQ-DATA-bec44fb6` — continuity reported as a boolean reading.
- `REQ-FUNC-708a79f3` — one analog channel per meter display.
- `REQ-REL-7a777fbb` — polled meters are re-requested.
- `REQ-FUNC-1ad0588e` — UT-D04 cable initialized before reading.
- `REQ-FUNC-5ad59219` — LCR readings framed with their parameters.
- `REQ-DATA-5fba0122` — KERN readings as mass with stability flag.
- `REQ-FUNC-81ef59a1` — acquisitions stop at the software limits.
- Per-family mode tables, bm52x memory download, tachometer (ut372) (no req).

## Files

- `src/dmm/fs9721.c`, `src/dmm/fs9922.c` — Fortune Semiconductor 14-byte protocols.
- `src/dmm/es519xx.c` — Cyrustek ES519xx 11-byte (sent twice) and 14-byte variants.
- `src/dmm/metex14.c` — Metex 14-byte ASCII, single and four-packet.
- `src/dmm/ut71x.c`, `src/dmm/ut372.c` — UNI-T UT71x 11-byte ASCII; UT372 tachometer.
- `src/dmm/vc870.c`, `src/dmm/vc96.c` — Voltcraft VC-870 23-byte; VC-96 13-byte ASCII.
- `src/dmm/bm25x.c`, `src/dmm/bm52x.c`, `src/dmm/bm85x.c`, `src/dmm/bm86x.c` —
  Brymen families (bm52x with memory download; bm85x variable length).
- `src/dmm/dtm0660.c`, `src/dmm/ms8250d.c`, `src/dmm/ms2115b.c` — DTM0660;
  Mastech MS8250D; MS2115B dual display.
- `src/dmm/asycii.c`, `src/dmm/eev121gw.c`, `src/dmm/m2110.c`,
  `src/dmm/mm38xr.c`, `src/dmm/qm1578.c`, `src/dmm/rs9lcd.c` — Metrix ASYC-II;
  EEVblog 121GW; BBC M2110; Meterman 38XR; Digitech QM1578; RadioShack 22-812.
- `src/lcr/es51919.c`, `src/lcr/vc4080.c` — LCR chip parsers.
- `src/scale/kern.c` — KERN ASCII scale parser.
- `src/hardware/serial-dmm/api.c`, `protocol.c`, `protocol.h` — DMM table,
  scan, receive loop, polling.
- `src/hardware/serial-lcr/api.c`, `protocol.c`, `protocol.h` — LCR table driver.
- `src/hardware/uni-t-dmm/api.c`, `protocol.c`, `protocol.h` — UT-D04 HID driver.
- `src/hardware/kern-scale/api.c`, `protocol.c`, `protocol.h` — KERN scale driver.
