<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-driver-hantek-dso3062l

Paths below are relative to `05_Software/libsigrok/` unless they start with
`02_Tools/`, `04_HardwareDocu/` or `05_Software/`.

## Routing

- Signals: Hantek DSO-3062L, driver id `hantek-dso3062l`, USB 04b5:3062,
  volts/div, coupling, DSO trigger source/slope/level, EXT trigger, roll mode,
  deep capture, logic pod D0-D15, logic threshold, factory offset calibration,
  pattern trigger, relay/enable-word/offset-DAC ordering.
- First entry point: `src/hardware/hantek-dso3062l/protocol.h` (opcodes and
  bit fields), then `hantek_dso3062l_configure` in `protocol.c`. Protocol
  facts: `04_HardwareDocu/Hantek_DSO3062L/Protocol_Reference.md`
  (authoritative); `Command_Catalogue.md` is the discovery record and is
  partly superseded.
- Focused tests: `05_Software/libsigrok/tests/hantek_dso3062l_*.c` against
  the fake USB bus (`tests/usb_fake.c`, run by
  `02_Tools/test/libsigrok_unit_test.sh`) check the bytes and the option
  handling; driver presence in `02_Tools/build/verify_linux_stage.sh` and the
  AppImage smokes; device behavior is bench-verified (commit subjects such as
  `ca1a7d1`, `96c16d7`, `8a680d5`).
- Look-alikes elsewhere: upstream `hantek-dso` and `hantek-6xxx` (different
  command sets) -> `libsigrok-drivers-scope-direct`; USB helpers ->
  `libsigrok-transport-comm`; the other first-party driver ->
  `libsigrok-driver-atk-dl16`.

## Purpose and boundaries

First-party libusb driver for the Hantek DSO-3062L, a two-channel 60 MHz
oscilloscope with a 16-channel logic pod sampled in one stream. The instrument
keeps its own firmware. The driver covers scan and open, sample rate, record
depth 10240 to 16000000, per-channel volts/div and coupling, analog edge
trigger on CH1/CH2/EXT, trigger HF reject, logic capture with threshold, a
software logic pattern trigger, continuous roll streaming, and read-only
factory offset calibration. The hardware logic trigger, pulse-width and video
trigger fields, the bandwidth limit, peak detect and the generator are not
used, and no calibration, flash or EEPROM write is ever sent.

## Public interface

- Driver `hantek-dso3062l`, long name `Hantek DSO-3062L`; registered by
  `configure.ac:344` (libusb) and `Makefile.am:439-444`; device types
  oscilloscope and logic analyzer.
- USB 04b5:3062, interface 0, bulk OUT 0x02, bulk IN 0x86, 512-byte packets;
  scan by VID:PID, optional `conn` (bus.address); open claims interface 0
  (with a WinUSB hint on failure), checks speed request 0xb2 and reads the
  factory calibration (non-fatal).
- Channels: analog CH1 and CH2 (each in its own group); logic D0-D15 whose
  index equals the bit position.

| Key | Access | Values | Default |
|---|---|---|---|
| SAMPLERATE | GET/SET/LIST | 100k, 200k, 500k, 1M, 2M, 5M, 10M, 20M, 50M; any other rate is SR_ERR_ARG | 200 kHz |
| LIMIT_SAMPLES (record depth) | GET/SET/LIST | 10240 .. 16000000 | 10240 |
| VOLTAGE_THRESHOLD | GET/SET/LIST | 0.4, 0.6, 0.9, 1.2, 1.4, 1.65, 2.0, 2.5, 3.0 V; a pair more than 1 mV from every preset is SR_ERR_ARG | 1.4 V |
| LOGIC_THRESHOLD_CUSTOM | GET/SET | volts, clamped to +/-6 V when sent | — |
| TRIGGER_SOURCE | GET/SET/LIST | CH1, CH2, EXT | CH1 |
| TRIGGER_SLOPE | GET/SET/LIST | r, f | r |
| TRIGGER_LEVEL | GET/SET | volts | 1.0 V |
| CAPTURE_RATIO | GET/SET | 0 .. 100 % pre-trigger | 50 |
| FILTER | GET/SET | 20 MHz trigger HF reject | off |
| CONTINUOUS | GET/SET | roll streaming | off |
| TRIGGER_MATCH | LIST | ZERO, ONE, RISING, FALLING, EDGE on D0-D15 (software) | — |
| CH1/CH2: VDIV | GET/SET/LIST | 10 mV .. 5 V per division, 1-2-5 | 500 mV |
| CH1/CH2: COUPLING | GET/SET/LIST | DC, AC, GND | DC |

- Modes: one-shot triggered record with auto-force after about 1 s; the same
  with host-side pattern-trigger alignment; continuous roll streaming until
  stop.
- Output: logic packets with unit size 2 (D0-D7 low byte), analog packets in
  volts per enabled channel, and a trigger packet for pattern triggers.

## Invariants

- Every bulk command follows the 0xb3 BEGINCOMMAND control transfer; bulk IN
  is read one 512-byte packet per request (`protocol.c:187-222`, `1357-1367`;
  reference sections 1 and 5).
- Sample rate is 100 MHz / (ticks + 1) (`protocol.c:307-352`; reference section 3).
- Relays are bit-serial: clear all 16 positions, then set the wanted ones, each
  with a 20 ms settle; they are re-applied only when the word changes
  (`protocol.c:474-537`, `773-780`; reference section 6).
- The enable word must be written after the relay bits (`protocol.c:752-758`,
  `819`; commit `0364357`).
- The logic threshold (0x41) must precede the offset-DAC writes (0x16), which
  every channel needs before capture (`protocol.c:759-762`, `828-855`; commit
  `ebb53b9`).
- Front-end gain is attenuator relays times the PGA field of the enable word;
  PGA code 11 disconnects the input (GND); AC coupling is its own relay
  (`protocol.h:170-229`; reference section 7).
- The dual-channel field is set when CH2 is enabled or is the trigger source;
  trigger source bits: CH1 0x00c000, CH2 0, EXT 0x002000 (`protocol.h:163-168`).
- Stream: 4-byte groups, two analog slots then D0-D7 and D8-D15; analog emits
  core A only (`protocol.c:860-983`; reference section 5).
- Read geometry: the record ends at trigger + post, which must stay within the
  readable ring; a miss re-arms up to three times; infeasible depth/rate pairs
  are refused at start; the arm is steered into a window computed from the
  monotonic clock (`protocol.c:1310-1324`, `1561-1609`, `1669-1715`,
  `1769-1787`; `api.c:694-707`).
- Roll sequence: roll on, configure, start, 0x04, then cursor reads behind the
  live pointer; stop sends roll off (`protocol.c:1415-1550`; `api.c:724-756`,
  `784-786`).
- Calibration is read-only: DC offset DAC = word0 + 128 x (word1 - word0) / 255
  and 0 V = count 128; without calibration a per-range table is used
  (`protocol.c:111-180`, `832-855`; commit `8a680d5`).
- Logic threshold DAC = 95.2 + 12.47 x V, same value to both DACs
  (`protocol.c:421-467`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Config key | `api.c` options and `config_get/set/list`; `hantek_dso3062l_configure` | bench capture |
| Command order | `hantek_dso3062l_configure` in `protocol.c` | bench: relay, enable word and offset sequence |
| Volts/div, scaling, calibration | range tables, `send_analog`, offset DAC loop in `protocol.c` | grounded-input capture on every range |
| Trigger source, slope, level | `protocol.h` trigger bits; `set_trigger_level`; `api.c` source list | repeated triggered captures |
| Depth or rate limits | `protocol.h` limits; `api.c` rate list; `arm_window` | feasibility refusal; deep capture |
| One-shot read path | `read_samples`, `read_samples_triggered`, `forward_chunk` | `.sr` deep capture checked from the payload |
| Roll mode | `roll_read` and roll states; `api.c` start/stop | 10 s continuous capture |
| Logic pattern trigger | `parse_trigger`, `sw_trigger_match` | trigger marker on a known edge |
| Registration | `configure.ac:344`, `Makefile.am:439-444` | `02_Tools/build/verify_linux_stage.sh` |

## Key behaviors

- `REQ-PLAT-af988abb` — driver registered as `hantek-dso3062l`.
- `REQ-FUNC-89ee1d64` — scan by 04b5:3062 with CH1/CH2 and D0-D15.
- `REQ-REL-4406c8a6` — open fails when the instrument does not answer.
- `REQ-FUNC-7dc7e00c` — nine sample rates as a 100 MHz divider.
- `REQ-FUNC-8b9f730a` — any other sample rate refused.
- `REQ-DATA-c80b016d` — record depth 10240 to 16000000.
- `REQ-REL-496a6fbf` — infeasible depth/rate pairs refused before arming.
- `REQ-DATA-13a6df9b` — deep records captured contiguously.
- `REQ-FUNC-d05167b7` — nine volts/div ranges and three couplings per channel.
- `REQ-DATA-3f4722c2` — analog in volts with factory offset calibration.
- `REQ-FUNC-cd9b6208` — edge trigger on CH1, CH2 or EXT.
- `REQ-REL-7ebab736` — forced trigger when none occurs.
- `REQ-FUNC-a27b129e` — continuous roll streaming.
- `REQ-FUNC-8d29b60d` — logic capture against the threshold.
- `REQ-FUNC-12f1fe0d` — threshold presets selected only by an exact pair (shared with atk-dl16).
- `REQ-FUNC-bd1d63df` — software logic pattern trigger marker.
- `REQ-REL-dbdc159f` — roll mode left on stop.
- Trigger HF reject filter (no req; not bench-measured).

## Files

- `src/hardware/hantek-dso3062l/api.c` — options, scan, open, configuration, acquisition start/stop.
- `src/hardware/hantek-dso3062l/protocol.c` — command encoders, configure sequence, read paths, roll, state machine.
- `src/hardware/hantek-dso3062l/protocol.h` — opcodes, bit fields, limits, device context.
- `04_HardwareDocu/Hantek_DSO3062L/Protocol_Reference.md` — authoritative protocol (evidence).
- `04_HardwareDocu/Hantek_DSO3062L/Command_Catalogue.md` — discovery record (evidence, partly superseded).
