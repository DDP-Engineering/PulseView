<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-energy-relay-misc

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `atorch`, `rdtech-tc`, `rdtech-um`, `teleinfo`,
  `baylibre-acme`, `bkprecision-1856d`, `dcttech-usbrelay`,
  `icstation-usbrelay`, `devantech-eth008`, `juntek-jds6600`; USB and DC power
  meters (TC66C, UM24C/25C/34C, Atorch), EDF Teleinfo, ACME cape probes,
  B&K 1856D counter, USB/serial/TCP relay boards, JDS6600 generator.
- First entry point: the driver's `api.c` (options, scan, config), then
  `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: power supplies and loads ->
  `libsigrok-drivers-psu-load`; thermometers and sound meters ->
  `libsigrok-drivers-sensors`; serial, raw TCP and HID transport ->
  `libsigrok-transport-comm`.

## Purpose and boundaries

Ten upstream drivers with little in common: power and energy meters polled or
streamed over serial, Bluetooth serial or Linux sysfs; a frequency counter;
three relay or I/O boards over HID, serial or raw TCP; and a DDS signal
generator. The relay boards and the generator have no acquisition and work
only through configuration get and set. `baylibre-acme` is Linux-only
(timerfd), `dcttech-usbrelay` uses hidapi directly, and `rdtech-tc` needs
nettle for AES.

## Public interface

- Power meters (`atorch`, `rdtech-tc`, `rdtech-um`): per-profile channel
  tables (name, value spec, scale, digits, quantity, unit); each valid report
  becomes one frame through analog feed queues. `rdtech-tc` decrypts each
  192-byte response with AES-256 using a fixed vendor key.
- `teleinfo`: French EDF historic-mode text groups at 1200/7e1.
- `baylibre-acme`: hwmon sysfs files read on every timerfd tick; one channel
  group per I2C probe with probe factor (shunt) and power-off (GPIO).
- `bkprecision-1856d`: input A or C, gate time 10 ms-10 s, frequency in Hz.
- Relay boards: one channel group per relay (`R1..Rn`, or `DOn` on
  devantech-eth008) with enabled get and set; a device-level set switches all
  relays; devantech-eth008 also exposes digital inputs, analog inputs and the
  supply voltage.
- `juntek-jds6600`: groups `CH1` and `CH2` with enabled, waveform (17
  built-in plus 60 arbitrary), frequency, amplitude, offset and duty cycle;
  phase and all-channel enable at device level; every read re-queries the
  device.

| Driver | Devices | Transport | Class |
|---|---|---|---|
| `atorch` | DC and USB meters | serial 9600/8n1 | energy meter |
| `rdtech-tc` | TC66C | serial or BT 115200/8n1, AES | energy meter |
| `rdtech-um` | UM24C, UM25C, UM34C | serial 115200/8n1 | energy meter |
| `teleinfo` | EDF tele-information | serial 1200/7e1 | energy meter |
| `baylibre-acme` | ACME cape probes | sysfs, timerfd | power meter, thermometer |
| `bkprecision-1856d` | B&K 1856D | serial 9600/8n1 | frequency counter |
| `dcttech-usbrelay` | V-USB HID relay 16c0:05df | hidapi | relay board |
| `icstation-usbrelay` | ICSE012A/013A/014A | serial 9600/8n1 | relay board |
| `devantech-eth008` | ETH/WIFI relay boards | raw TCP or serial | relay and I/O board |
| `juntek-jds6600` | JDS6600 | serial 115200/8n1 | signal generator |

## Invariants

- atorch messages start `ff 55` with a type byte; only report messages are
  decoded, selected by profile byte (`src/hardware/atorch/protocol.c:35-132`).
- rdtech-tc responses are three 64-byte blocks, each with a `pac1`/`pac2`/`pac3`
  magic and a CRC16; the next poll waits until the previous response is
  consumed and at least 100 ms have passed (`src/hardware/rdtech-tc/protocol.c:44-241`).
- rdtech-um answers are 130 bytes with a model id and a trailer or XOR
  checksum (`src/hardware/rdtech-um/protocol.c:37-151`).
- teleinfo groups carry a control character computed over label and data.
- baylibre-acme probes exist when the I2C `name` file starts with `ina226` or
  `tmp435` and a hwmon directory exists; the rate is at most 500 Hz.
- bkprecision-1856d answers are 15 bytes ending in CR with `Hz ` at offset 11;
  gate time and request are re-sent after every reading.
- dcttech-usbrelay matches VID:PID, vendor string and a `USBRelay<n>` product;
  icstation-usbrelay returns the last commanded state; devantech-eth008
  re-reads the state on every read.
- juntek-jds6600 requests use `:<insn><NN>=<v>.` and writes must answer `:ok`;
  values are clamped before sending.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Atorch device type or channel | profiles and channel tables in `atorch/protocol.c` | meter against a reference DMM |
| TC66C channels or framing | channel table and poll processing in `rdtech-tc/protocol.c` | TC66C over serial and BT |
| UM model or checksum | profiles and checksums in `rdtech-um/protocol.c` | bench UMxx |
| Teleinfo labels or tariffs | `teleinfo/protocol.c`, channel creation in `api.c` | recorded frame replay |
| ACME probe paths, GPIOs, scaling | `baylibre-acme/protocol.c`, `gpio.c` | ACME cape on a BeagleBone |
| 1856D parsing or gate time | `bkprecision-1856d/protocol.c` | generator into the counter |
| Relay protocol or model | each relay driver's `protocol.c` and model table | relay click and continuity |
| JDS6600 parameter encoding | text codecs in `juntek-jds6600/protocol.c` | scope on the outputs |

## Key behaviors

- `REQ-DATA-ef4b5db4` — power meter reports emitted as frames of labelled readings.
- `REQ-REL-41c29f91` — invalid power meter packets produce no values.
- `REQ-FUNC-adb55604` — relays switched through per-relay channel groups.
- `REQ-FUNC-a60addea` — Devantech inputs and supply voltage readable.
- `REQ-FUNC-706a5c90` — JDS6600 programmed per channel and read back.
- `REQ-FUNC-1ab491d9` — BK 1856D frequency with selectable input and gate.
- `REQ-FUNC-872247c2` — ACME probes discovered and sampled at the set rate.
- `REQ-FUNC-4b280f74` — acquisitions stop at the configured limits.
- Teleinfo decoding (no req; the scan cannot currently succeed, see the
  adoption journal).

## Files

- `src/hardware/atorch/api.c`, `protocol.c`, `protocol.h` — framing,
  profiles, report parsing, feed queues.
- `src/hardware/rdtech-tc/api.c`, `protocol.c`, `protocol.h` — AES
  decryption, magic and CRC check, polling.
- `src/hardware/rdtech-um/api.c`, `protocol.c`, `protocol.h` — profiles,
  checksums, polling.
- `src/hardware/teleinfo/api.c`, `protocol.c`, `protocol.h` — tariff
  channels, group parsing, control check.
- `src/hardware/baylibre-acme/api.c`, `protocol.c`, `protocol.h`, `gpio.c`,
  `gpio.h` — probe scan, sysfs paths, EEPROM, shunt, power switch, sampling.
- `src/hardware/bkprecision-1856d/api.c`, `protocol.c`, `protocol.h` —
  commands, answer parsing.
- `src/hardware/dcttech-usbrelay/api.c`, `protocol.c`, `protocol.h` — HID
  enumeration, feature reports, switching.
- `src/hardware/icstation-usbrelay/api.c`, `protocol.c`, `protocol.h` —
  identify scan, command mode, switching.
- `src/hardware/devantech-eth008/api.c`, `protocol.c`, `protocol.h` — model
  table, binary commands, digital and analog I/O.
- `src/hardware/juntek-jds6600/api.c`, `protocol.c`, `protocol.h` — text
  protocol, value codecs, getters and setters.
