<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-scope-scpi

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `rigol-ds`, `hameg-hmo`, `siglent-sds`, `yokogawa-dlm`,
  `lecroy-xstream`, `gwinstek-gds-800`; Rigol DS/MSO, Hameg/R&S HMO/RTB,
  Siglent SDS, Yokogawa DL/DLM, LeCroy X-Stream, GW Instek GDS-800; SCPI scope
  model tables, waveform blocks, frames, MSO logic pods.
- First entry point: the driver's `api.c` (`probe_device`, config, start),
  then the receive function in `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: SCPI transport, `*IDN?` parsing, block reads ->
  `libsigrok-transport-scpi`; non-scope SCPI instruments ->
  `libsigrok-drivers-scpi-instruments`; non-SCPI scopes ->
  `libsigrok-drivers-scope-direct`; first-party Hantek scope ->
  `libsigrok-driver-hantek-dso3062l`.

## Purpose and boundaries

Six upstream oscilloscope drivers that turn SCPI bench scopes into sigrok
devices: they probe the instrument, mirror its vertical, horizontal and trigger
settings, and stream waveform frames as analog packets (and logic packets on
MSO models). Each driver owns its model tables and command strings; transport,
resource scanning, `*IDN?` parsing and block decoding belong to the SCPI layer.

## Public interface

- Scan: `sr_scpi_scan` with `probe_device`, which reads `*IDN?` and matches
  manufacturer and model against the driver's model table.
- Per-model tables: analog and logic channel counts, trigger sources and
  slopes, couplings, timebase window, volts-per-division list.
- Config keys (driver-dependent): TIMEBASE, VDIV and COUPLING per analog
  channel group, TRIGGER_SOURCE, TRIGGER_SLOPE, TRIGGER_LEVEL,
  HORIZ_TRIGGERPOS, NUM_HDIV, NUM_VDIV, SAMPLERATE (get), LIMIT_FRAMES,
  DATA_SOURCE, AVERAGING, PEAK_DETECTION, PROBE_FACTOR; `config_set` checks the
  value against the model list and sends the model's SCPI command.
- Acquisition: a SCPI source callback reads one enabled channel at a time;
  waveforms are IEEE 488.2 blocks (hameg-hmo and lecroy-xstream through
  `sr_scpi_get_block`, the others parse the header themselves) converted to
  volts; each frame is enclosed in frame begin and end packets.

| Driver | Vendor / models | Channels | Notable features |
|---|---|---|---|
| `rigol-ds` | Rigol and Agilent, 61 models in 10 series | 2 or 4 analog; 16 logic on MSO models | five protocol versions; data source Live, Memory, Segmented |
| `hameg-hmo` | Hameg, Rohde & Schwarz, 12 configurations | 2 or 4 analog; 8 or 16 logic in pods | per-model SCPI dialect; high resolution and peak detection; logic thresholds; float waveform format |
| `siglent-sds` | Siglent, 26 models in 7 series | 2 or 4 analog; 16 logic on two models | data source Display or History; averaging |
| `yokogawa-dlm` | Yokogawa, 5 configurations | 2 or 4 analog; up to 32 logic | per-command wrapper functions |
| `lecroy-xstream` | LeCroy, one default configuration | 4 analog | WAVEDESC header parsing |
| `gwinstek-gds-800` | GW Instek GDS-8xx | 2 analog | single-shot mode; frame limit and sample rate only |

## Invariants

- A device is created only after `*IDN?` matches the model table
  (`src/hardware/rigol-ds/api.c:339-351`, `hameg-hmo/protocol.c:1309-1323`,
  `siglent-sds/api.c:271-281`, `yokogawa-dlm/protocol.c:743-759`,
  `gwinstek-gds-800/api.c:51-55`); lecroy-xstream checks only the
  manufacturer and falls back to its default configuration.
- Frame begin and end packets enclose each frame's channel data.
- Analog values use the vertical scale and offset reported by the instrument;
  hameg-hmo receives floats directly.
- At open, the drivers copy the instrument's channel on/off state into the
  channel enable flags (lecroy-xstream at probe time).
- hameg-hmo and yokogawa-dlm refuse to start when a logic pod and the analog
  channel sharing its hardware are both enabled
  (`src/hardware/hameg-hmo/api.c:703-706`, `yokogawa-dlm/api.c:483-484`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add a Rigol model | `supported_models[]` and `supported_series[]` in `rigol-ds/api.c` | scan and `--show` against the instrument |
| Add a Hameg/R&S model | `scope_models[]` and dialect arrays in `hameg-hmo/protocol.c` | scan and capture |
| Add a Siglent model | `supported_models[]` in `siglent-sds/api.c` | scan and capture |
| Add a Yokogawa model | model table in `yokogawa-dlm/protocol.c`; pod sharing rule in `api.c` | scan and capture |
| Change a SCPI command | format strings in each `api.c`/`protocol.c`; `yokogawa-dlm/protocol_wrappers.c` | `-l 5` log of sent commands |
| Waveform-to-volts conversion | receive functions in each `protocol.c` | DC reference capture |
| Frame and stop logic | frame handling in each `protocol.c` | `--frames N` capture |

## Key behaviors

- `REQ-FUNC-6a89c344` — devices created only for instruments in the model table.
- `REQ-FUNC-047eaf85` — channels and trigger sources follow the matched model.
- `REQ-DATA-1b04ca44` — timebase and volts/div reflect the instrument at open.
- `REQ-FUNC-8adceb94` — listed settings sent as the model's SCPI commands.
- `REQ-DATA-13b08e5c` — waveform codes scaled with instrument scale and offset.
- `REQ-DATA-7ffd0d23` — each frame enclosed in frame markers.
- `REQ-FUNC-4d185dbe` — acquisitions end after the frame limit.
- `REQ-DATA-6ffe7f0d` — MSO logic channels delivered as logic packets.
- `REQ-REL-24c346b6` — a logic pod and its shared analog channel are not enabled together.
- Averaging, peak detection, data source selection, probe factor (no req).

## Files

- `src/hardware/rigol-ds/api.c`, `protocol.c`, `protocol.h` — model and series
  tables, config, acquisition, block header parsing, conversion, open-time state.
- `src/hardware/hameg-hmo/api.c`, `protocol.c`, `protocol.h` — IDN check,
  config, channel conflict check, dialects, model configurations, block
  receive, logic pod merge.
- `src/hardware/siglent-sds/api.c`, `protocol.c`, `protocol.h` — model
  tables, config, waits, WAVEDESC header, analog and digital receive.
- `src/hardware/yokogawa-dlm/api.c`, `protocol.c`, `protocol.h`,
  `protocol_wrappers.c`, `protocol_wrappers.h` — IDN check, config, model
  configurations, block receive, one wrapper per SCPI command.
- `src/hardware/lecroy-xstream/api.c`, `protocol.c`, `protocol.h` — IDN check,
  config, WAVEDESC structure, default configuration, receive.
- `src/hardware/gwinstek-gds-800/api.c`, `protocol.c`, `protocol.h` — IDN
  check, frame limit and sample rate, memory block state machine.
