<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-psu-load

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `maynuo-m97`, `rdtech-dps`, `rdtech-rd`,
  `korad-kaxxxxp`, `manson-hcs-3xxx`, `atten-pps3203`, `conrad-digi-35-cpu`,
  `gwinstek-gpd`, `gwinstek-psp`, `motech-lps-301`, `arachnid-labs-re-load-pro`,
  `itech-it8500`, `zketech-ebd-usb`; serial and Modbus power supplies and
  electronic loads, OVP/OCP/OTP, CV/CC regulation, load modes.
- First entry point: the driver's `api.c` (scan, model table, config), then
  the receive path in `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: SCPI power supplies and loads (`scpi-pps`,
  `siglent-sdl10x0`) -> `libsigrok-drivers-scpi-instruments`; serial and
  Modbus transport -> `libsigrok-transport-comm`; USB power meters ->
  `libsigrok-drivers-energy-relay-misc`.

## Purpose and boundaries

Twelve upstream driver directories (15 registered drivers) for bench power
supplies and electronic loads over serial or Modbus RTU. Each finds one
instrument on an explicit `conn`, exposes setpoints and status as
configuration keys and, during acquisition, polls the instrument and emits
voltage, current and sometimes power readings. The core does not check set
values against the listed ranges, so each driver does its own range checking.

## Public interface

- Scan options: `conn` (required), `serialcomm`; Modbus drivers add
  `modbusaddr` (default 1); korad and gwinstek-psp add `force_detect`.
- Device class: power supply, or electronic load (maynuo, arachnid, itech,
  zketech).
- Identification: model query plus model table (maynuo, rdtech, korad, manson,
  gwinstek-gpd, motech), device-reported model (itech, arachnid), or assumed
  (atten, conrad, gwinstek-psp with `force_detect`).
- Keys across the group: measured voltage, current and power; voltage target,
  current limit, power and resistance targets with min/max/step lists;
  enabled; regulation (CC/CV, load modes CC/CV/CW/CR); OVP/OCP/OTP enable,
  threshold and active state; under-voltage condition; channel configuration
  (independent, series, parallel, track); range (RD6012P); sample rate
  (itech); sample and time limits.
- Multi-output supplies expose one channel group per output (atten,
  gwinstek-gpd, motech).
- Acquisition: serial or Modbus source polling; analog packets for voltage
  (DC), current and power; state changes sent as meta packets.

| Driver | Devices | Transport | Class |
|---|---|---|---|
| `maynuo-m97` | M9710, M9812 | Modbus RTU 9600/8n1 | load |
| `rdtech-dps` / `rdtech-rd` | DPS3005-8005, DPH5005; RD6006-RD6024 | Modbus RTU 9600 or 115200 | PSU |
| `korad-kaxxxxp` | 14 Korad and rebranded models | serial ASCII 9600/8n1 | PSU |
| `manson-hcs-3xxx` | 16 HCS models | serial ASCII 9600/8n1 | PSU |
| `atten-pps3xxx` | PPS3203T-3S | serial binary 9600/8n2 | PSU, 3 outputs |
| `conrad-digi-35-cpu` | DIGI 35 CPU | serial ASCII, write-only | PSU, no acquisition |
| `gwinstek-gpd` | GPD-2303S, GPD-3303S | serial ASCII, baud search | PSU, 2 outputs |
| `gwinstek-psp` | PSP-603/405/2010 | serial ASCII 2400/8n1 | PSU |
| `motech-lps-30x` | LPS-301 | serial ASCII 2400/8n1 | PSU |
| `arachnid-labs-re-load-pro` | Re:load Pro | serial ASCII 115200/8n1 | load (CC) |
| `itech-it8500` | IT85xx | serial binary, baud search | load |
| `zketech-ebd-usb` | EBD-USB | serial binary 9600/8e1 | load |

## Invariants

- Out-of-range set values are rejected with `SR_ERR_ARG` before anything is
  sent by korad, manson (upper bound from the device), atten, conrad,
  gwinstek-gpd, gwinstek-psp, motech, arachnid and zketech; maynuo, rdtech and
  itech only advertise ranges.
- Reads query the device for maynuo, rdtech, korad, gwinstek-psp (rate-limited
  status), itech and arachnid; manson, atten, gwinstek-gpd, motech and zketech
  return cached values.
- Modbus register maps: maynuo coils and big-endian float register pairs with
  commands written to the command register (`src/hardware/maynuo-m97/protocol.h:43-109`);
  rdtech DPS and RD maps with values scaled by 10^digits of the active range
  and reads retried three times (`src/hardware/rdtech-dps/protocol.c:30-128`,
  `225-234`).
- Binary framing: atten 24-byte packets with a byte-sum checksum; itech
  26-byte packets with a sum checksum and status check; zketech
  0xFA...0xF8 frames with an XOR checksum.
- Command pacing: korad 80 ms (plus 450 ms for slow models), gwinstek-psp 50
  ms, conrad 50 ms after each write, zketech 10 ms per byte.
- Bus access is serialized by a per-device mutex in most drivers.
- One sample is counted per poll cycle for the software limits.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add or enable a model | model table in the driver's `api.c` (and quirks in korad `protocol.h`) | bench scan |
| Modbus register or scaling | maynuo `protocol.h`; rdtech `protocol.c` maps and scaling | Modbus sniffer |
| Serial defaults or probe | `scan()` in each `api.c` | bench scan |
| Poll rate | source timeout in each `api.c` or `protocol.h` | continuous capture |
| Emitted channels or quantities | receive path in each `protocol.c` | capture against a reference DMM |
| New configuration key | options and `config_get/set/list` in `api.c` | get and set on the bench |

## Key behaviors

- `REQ-FUNC-8db9bd81` — identification by model query and model table.
- `REQ-REL-bab5268e` — out-of-range setpoints rejected before sending.
- `REQ-FUNC-d269448c` — output enable sent to the instrument.
- `REQ-DATA-777666b9` — voltage and current readings per output.
- `REQ-FUNC-f35c0216` — regulation and protection changes reported.
- `REQ-FUNC-cd1324ad` — ITECH load mode selection.
- `REQ-FUNC-4c4929ab` — acquisitions stop at the sample or time limit.
- `REQ-PLAT-7be9a66e` — Modbus slave address and register maps.
- Channel configuration modes, OVP/OCP thresholds, under-voltage conditions,
  maynuo acquisition (no req).

## Files

- `src/hardware/maynuo-m97/api.c`, `protocol.c`, `protocol.h` — scan, model
  table, config, coil and float accessors, Modbus polling.
- `src/hardware/rdtech-dps/api.c`, `protocol.c`, `protocol.h` — DPS and RD
  drivers, register maps, scaling, polling with meta packets.
- `src/hardware/korad-kaxxxxp/api.c`, `protocol.c`, `protocol.h` — model
  table, IDN matching, ASCII I/O with pacing, status decoding.
- `src/hardware/manson-hcs-3xxx/api.c`, `protocol.c`, `protocol.h` — model
  table, GMOD/GETD/GMAX, polling.
- `src/hardware/atten-pps3xxx/api.c`, `protocol.c`, `protocol.h` — probe,
  24-byte packet encode and decode.
- `src/hardware/conrad-digi-35-cpu/api.c`, `protocol.c`, `protocol.h` —
  set-only configuration and command writer.
- `src/hardware/gwinstek-gpd/api.c`, `protocol.c`, `protocol.h` — baud
  search, IDN regex, polling.
- `src/hardware/gwinstek-psp/api.c`, `protocol.c`, `protocol.h` — forced
  model, status query, polling with meta packets.
- `src/hardware/motech-lps-30x/api.c`, `protocol.c`, `protocol.h` — line I/O,
  model and version scan, state machine.
- `src/hardware/arachnid-labs-re-load-pro/api.c`, `protocol.c`, `protocol.h`
  — version probe, monitor streaming, events.
- `src/hardware/itech-it8500/api.c`, `protocol.c`, `protocol.h` — baud
  search, packet and checksum, status decoding, emission.
- `src/hardware/zketech-ebd-usb/api.c`, `protocol.c`, `protocol.h` — frame
  read, value encoding, load control.
