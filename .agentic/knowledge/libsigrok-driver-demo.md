<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-driver-demo

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver id `demo`, "Demo driver and pattern generator", synthetic
  logic or analog data, demo patterns (sigrok, random, incremental,
  walking-one, walking-zero, all-low, all-high, squid, graycode; square, sine,
  triangle, sawtooth, random), testing without hardware.
- First entry point: `src/hardware/demo/api.c` (scan, configuration, start),
  then `demo_prepare_data` in `src/hardware/demo/protocol.c`.
- Focused tests: `tests/driver_all.c::test_driver_init_all` (initialization
  only); no project script runs the demo driver.
- Look-alikes elsewhere: config-key validation and `std_*` helpers ->
  `libsigrok-core-api`; datafeed and soft trigger -> `libsigrok-session-data`.

## Purpose and boundaries

The only libsigrok driver that runs without hardware; PulseView and sigrok-cli
use it for testing. It generates logic and analog data from a GLib timeout
source paced by the wall clock, with no I/O, and uses dummy open and close.
It does its own limit accounting and does not use `sr_sw_limits`.

## Public interface

- Driver `demo`; options demo device, logic analyzer, oscilloscope; model
  "Demo device"; registered by `configure.ac:328` and `Makefile.am:340-344`.
- Scan options: `logic_channels` (default 8), `analog_channels` (default 5),
  `limit_frames` (default 0).
- Channels: logic `D0..D<n-1>` at index i; analog `A0..A<m-1>` at index n+i; all
  enabled. Groups: `Logic`, `Analog`, and one per analog channel `A<i>`.
- Default analog patterns cycle square, sine, triangle, sawtooth, random by
  channel index; measured quantity voltage DC in volts; amplitude 10, offset 0.

| Key | Scope | Access | Values / default |
|---|---|---|---|
| samplerate | device | GET/SET/LIST | range 1 Hz to 1 GHz in 1 Hz steps; default 200 kHz |
| limit_samples | device | GET/SET | 0 = none; setting it clears limit_msec |
| limit_msec | device | GET/SET | 0 = none; setting it clears limit_samples |
| limit_frames | device | GET/SET | 0 = no frames |
| averaging, avg_samples | device | GET/SET | off, 0 |
| trigger_match | device | LIST | zero, one, rising, falling, edge |
| capture_ratio | device | GET/SET | percent, default 20 |
| pattern | Logic | GET/SET/LIST | logic patterns above, default sigrok |
| amplitude, offset | Analog | GET/SET | applies to every analog channel |
| measured_quantity, pattern, amplitude, offset | A<i> | GET/SET (pattern LIST) | per channel |

## Invariants

- Timing: a 100 ms timeout source computes the samples due from the elapsed
  wall-clock time and the sample rate, capped by the remaining sample limit
  and frame size (`protocol.c:604-638`).
- A sample rate of 0 or no channels ends the acquisition at once
  (`protocol.c:596-602`).
- Logic chunks are at most 4096 bytes; unit size is ceil(n / 8).
- Logic patterns restart from the first step at each acquisition start; bytes
  above the enabled-channel count are cleared before sending.
- Analog waveform tables are built at scan: square of +/-10 with a 10-sample
  period; sine, triangle and sawtooth of +/-10 with a 20-sample period
  (`protocol.c:176-253`).
- Trigger: the soft trigger buffers up to capture_ratio x limit_samples / 100
  pre-trigger samples, sends them and a trigger packet on a match, then the
  rest of the current chunk, and the acquisition ends; analog channels are
  disabled while a trigger is set (`api.c:505-523`, `protocol.c:654-694`).
- Limits: the acquisition stops at the sample limit or time limit; with a
  frame limit each frame is 1000 samples between frame begin and end packets
  (`protocol.c:716-742`).
- Stop removes the source, closes an open frame, sends end and frees the soft
  trigger (`api.c:580-598`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Scan options or channel naming | `scan` in `api.c` | `sigrok-cli -d demo:... --show` |
| New config key | options and `config_get/set/list` in `api.c` | `sigrok-cli -d demo --get/--set` |
| Sample rate range or default | rate table and `scan` in `api.c` | `sigrok-cli -d demo --show` |
| New logic pattern | pattern names in `api.c`, enum in `protocol.h`, generator in `protocol.c` (same order) | `-O bits` capture |
| New analog pattern | enum in `protocol.h`, table builder in `protocol.c` | `-O analog` capture |
| Timing, limits, frames | `demo_prepare_data`; start in `api.c` | timed `--samples` and `--frames` runs |
| Trigger | trigger setup in `api.c`; soft trigger use in `protocol.c` | `-t D3=r` capture |

## Key behaviors

- `REQ-FUNC-8f31cd8e` — scan creates the configured logic and analog channels.
- `REQ-FUNC-f6d22366` — Logic, Analog and per-channel groups.
- `REQ-DATA-f273b2c4` — default 200 kHz; 1 Hz to 1 GHz range.
- `REQ-DATA-113a9a37` — sigrok and squid logic images.
- `REQ-DATA-940d45bb` — counter logic patterns for up to eight channels.
- `REQ-DATA-80ad04bb` — default analog waveforms.
- `REQ-FUNC-98cc2786` — sample and time limits stop the acquisition.
- `REQ-FUNC-325199da` — frame limit wraps 1000-sample frames.
- `REQ-FUNC-061945ef` — software trigger with capture ratio.
- `REQ-NFR-4c17c2b4` — output paced at the sample rate in wall-clock time.
- `REQ-FUNC-e05b839f` — registered and initialized without hardware.
- Random and incremental patterns, analog amplitude/offset scaling, averaging,
  measured-quantity override (no req).

## Files

- `src/hardware/demo/api.c` — options, scan, configuration, acquisition start/stop, registration.
- `src/hardware/demo/protocol.c` — pattern tables, generators, `demo_prepare_data`.
- `src/hardware/demo/protocol.h` — pattern enums, device context, analog generator, constants.
