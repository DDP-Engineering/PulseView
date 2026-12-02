<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-scpi-instruments

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `scpi-pps` (and `hpib-pps`), `scpi-dmm`, `rigol-dg`,
  `siglent-sdl10x0`, `fluke-45`, `hp-3457a`, `hp-3478a`, `hp-59306a`,
  `rohde-schwarz-sme-0x`; SCPI power supplies, SCPI multimeters, Rigol
  function generators, Siglent electronic loads, GPIB meters, the HP 59306A
  relay actuator, the R&S SME RF generator; PSU profiles in `profiles.c`.
- First entry point: the driver's `api.c` (probe, config), then `protocol.c`;
  for power supplies `src/hardware/scpi-pps/profiles.c`.
- Focused tests: none.
- Look-alikes elsewhere: SCPI transport and `*IDN?` parsing ->
  `libsigrok-transport-scpi`; SCPI oscilloscopes ->
  `libsigrok-drivers-scope-scpi`; serial or Modbus PSUs and loads ->
  `libsigrok-drivers-psu-load`; dedicated serial or BLE multimeters ->
  `libsigrok-drivers-dmm`.

## Purpose and boundaries

Nine upstream drivers for bench instruments other than oscilloscopes that
libsigrok drives as SCPI or SCPI-like devices. Each turns configuration keys
into model-specific command strings and, where it acquires, polls the
instrument and emits one analog packet per reading. All I/O goes through the
SCPI layer, so every compiled-in transport can be used.

## Public interface

- Scan: `*IDN?` through `sr_scpi_get_hw_id`, vendor aliases, then a match
  against the driver's profile table; pre-SCPI HP instruments are scanned only
  with an explicit `conn`.
- Command tables addressed by enum: scpi-pps per-profile tables in
  `profiles.c`, scpi-dmm command sets and quantity tables, rigol-dg command
  sets; `sr_scpi_cmd` and `sr_scpi_cmd_resp` select the channel, then send.
- Keys by instrument class:
  - PSU (scpi-pps): settable voltage target, current limit, frequency target,
    enabled, OVP/OCP enable, threshold and delay, OTP; read-only measured
    values, protection states and regulation; per-output channel groups with
    min/max/step lists.
  - DMM: scpi-dmm measured quantity and range; hp-3478a quantity, range and
    digits; hp-3457a quantity and power-line cycles; fluke-45 limits only.
  - Generators: rigol-dg per output enabled, waveform, frequency, amplitude,
    offset, phase, duty cycle (gated by the waveform's options); SME frequency
    and power in dBm.
  - Load (siglent-sdl10x0): regulation CC/CV/CP/CR, input enable, targets and
    measured values, OPP/OCP.
  - Relay (hp-59306a): enabled per relay group `R1`..`R6` or for all relays.

| Driver | Models | Transport | Class |
|---|---|---|---|
| `scpi-pps` | 44 profiles (Agilent, BK, Chroma, EA, EEZ, HP, Keysight, Rigol, OWON, Philips, R&S/Hameg) | any SCPI connection; `hpib-pps` with `conn` | PSU / AC source |
| `scpi-dmm` | 12 models (Agilent, GW Instek, HP, Keysight, OWON, Siglent) | any SCPI connection | DMM |
| `rigol-dg` | 18 models (DG800/900, DG1000Z, MSO5000) | any SCPI connection | function generator with counter |
| `siglent-sdl10x0` | 4 models (SDL1020X/1030X and -E) | any SCPI connection | electronic load |
| `fluke-45` | Fluke 45 | SCPI over serial or other | DMM, two displays |
| `hp-3457a` | HP 3457A | GPIB, `conn` only | DMM with rear cards |
| `hp-3478a` | HP 3478A | GPIB via libgpib, `conn` only | DMM |
| `hp-59306a` | HP 59306A | `conn` only | relay actuator, no acquisition |
| `rohde-schwarz-sme-0x` | 5 SME models | SCPI with serial support | RF signal generator |

## Invariants

- A device is created only after a positive identity match; otherwise the
  probe returns NULL (`src/hardware/scpi-pps/api.c:75-90`,
  `scpi-dmm/api.c:316-333`, `rigol-dg/api.c:459-471`,
  `siglent-sdl10x0/api.c:94-98`, `fluke-45/api.c:80-91`,
  `hp-3457a/api.c:143`).
- Command arguments and replies are formatted and parsed independently of the
  locale through the SCPI layer (`src/scpi/scpi.c:155-160`, `779`, `811`).
- A key without a table entry is a silent no-op on set (`sr_scpi_cmd` returns
  `SR_OK`) and `SR_ERR_NA` on get.
- The channel-select command is sent only when the channel changes.
- One channel group per output: scpi-pps from the profile's channel mask,
  rigol-dg `1`/`2`, siglent `1`, hp-3457a front plus rear card, hp-59306a
  `R1`-`R6`.
- Each analog packet carries one sample on one channel, with the unit derived
  from the measured quantity.
- scpi-pps sends LOCAL after probe and on close and REMOTE on open, and mutes
  the beeper while open; scpi-dmm and rigol-dg send LOCAL after probe and on close.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add a PSU model | channel, group and command tables plus a `pps_profiles[]` entry in `scpi-pps/profiles.c`; vendor alias in `src/scpi/scpi.c` | scan and `--show` against the PSU |
| PSU dialect or status decoding | `scpi-pps/protocol.h`, status code in `scpi-pps/api.c` | regulation and protection readback |
| DMM model or quantity | `models[]`, quantity and command tables in `scpi-dmm/api.c` | function switch on the meter |
| DMM reply format | measurement parsers in `scpi-dmm/protocol.c` | captured readings |
| Generator model or waveform | `device_models[]` and waveform tables in `rigol-dg/api.c` | scope on the output |
| Load model | model list in `siglent-sdl10x0/api.c` | mode and target readback |
| HP 3457A plug-in card | card table in `hp-3457a/protocol.c` | rear-card scan |

## Key behaviors

- `REQ-FUNC-eee67ca9` — devices created only on a profile identity match.
- `REQ-FUNC-6186fc60` — channels and groups follow the matched profile.
- `REQ-FUNC-c0c01b2d` — settings applied and read through the profile's commands.
- `REQ-DATA-2ac12b11` — polled readings emitted with quantity, unit and channel.
- `REQ-FUNC-c7de8e4f` — acquisitions end at the software limits.
- `REQ-FUNC-4bab452e` — scpi-dmm function set from the model's quantity table.
- `REQ-FUNC-662cdc3f` — rigol-dg waveform settings applied per output.
- `REQ-PLAT-f25b8f09` — HP 3457A and 3478A work over an explicit GPIB connection.
- fluke-45 dual-display readings, hp-59306a relays, SME frequency and power
  (no req).

## Files

- `src/hardware/scpi-pps/api.c`, `profiles.c`, `protocol.c`, `protocol.h` —
  probe (SCPI and HP-IB), 44 profiles and command tables, config, polling.
- `src/hardware/scpi-dmm/api.c`, `protocol.c`, `protocol.h` — model table,
  command sets, quantity tables, measurement parsers.
- `src/hardware/rigol-dg/api.c`, `protocol.c`, `protocol.h` — waveform specs,
  command sets, models, counter acquisition.
- `src/hardware/siglent-sdl10x0/api.c`, `protocol.c`, `protocol.h` — model
  list, config, voltage/current state machine.
- `src/hardware/fluke-45/api.c`, `protocol.c`, `protocol.h` — probe, function
  and modifier decoding, prompt handling.
- `src/hardware/hp-3457a/api.c`, `protocol.c`, `protocol.h` — ID probe, rear
  card, quantity commands, reading state machine.
- `src/hardware/hp-3478a/api.c`, `protocol.c`, `protocol.h` — status-byte
  probe and parsing, serial-poll receive.
- `src/hardware/hp-59306a/api.c`, `protocol.c`, `protocol.h` — relay groups
  and command.
- `src/hardware/rohde-schwarz-sme-0x/api.c`, `protocol.c`, `protocol.h` —
  model table, range-checked setters.
