<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-display-encoding-util

## Routing

Pick this page for display drivers (`max72xx`, `rgb_led_spi`,
`rgb_led_ws281x`, `seven_segment`, `st7735`, `amulet_ascii`), measurement
utilities (`counter`, `graycode`, `guess_bitrate`, `jitter`, `pwm`,
`timing`, `numbers_and_state`), line and time codes (`miller`, `morse`,
`dcf77`) and retro-computing buses (`z80`, `mcs48`, `maple_bus`,
`nes_gamepad`). Signals: duty cycle, period, bitrate guess, encoder count,
WS2812, seven-segment, enum mapping JSON, Z80 disassembly, Dreamcast Maple
Bus.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: `spi`, `uart` and `parallel` are in
  `libsigrokdecode-pd-serial-buses`; the `nrzi` line code in
  `libsigrokdecode-pd-networking-stack`; `ook` and IR line codes in
  `libsigrokdecode-pd-rf-ir-rfid`.

## Purpose and boundaries

Decoders that show what a display is told, measure generic signal
properties, decode simple line and time codes, and analyse retro CPU and
console buses. Only `numbers_and_state` publishes OUTPUT_PYTHON. All are
upstream sigrok files (commit `71f45144`), unmodified here.

## Public interface

Shared pattern: logic decoders loop on `self.wait()` and act on
`self.matched`; `miller` and `morse` layer generators (edges -> symbols ->
letters); timing decoders keep a local `SamplerateError`; stacked decoders
(`max72xx`, `rgb_led_spi`, `nes_gamepad`, `amulet_ascii`) unpack the lower
decoder's packet by position.

| Decoder | Input | Outputs beyond annotations | Needs samplerate |
|---|---|---|---|
| `max72xx`, `rgb_led_spi`, `nes_gamepad` | `spi` | - | no |
| `amulet_ascii` | `uart` (`lists.py` commands) | - | no |
| `rgb_led_ws281x` | logic `din`; `wireorder`, `textorder` | - | yes (SamplerateError) |
| `seven_segment`, `st7735`, `counter`, `z80` | logic | - | no |
| `graycode` | logic (up to 8 contiguous) | - | optional (rpm, period) |
| `guess_bitrate` | logic `data` | - | yes (SamplerateError) |
| `jitter` | logic `clk`,`sig` | binary `ascii-float`; META counts | yes (SamplerateError) |
| `pwm` | logic `data` | binary `raw`; META average duty | yes (SamplerateError) |
| `timing`, `dcf77` | logic `data` | - | yes (SamplerateError) |
| `miller` | logic `data`; `baudrate`, `edge` | binary `raw` | yes (SamplerateError) |
| `morse` | logic `data`; `timeunit` | binary registered, unused | optional |
| `numbers_and_state` | logic `clk` + `bit0`..`bit15` | OUTPUT_PYTHON `('RAW', (bitcount, pattern))`, `('NUMBER', value)`, `('ENUM', (value, [formatted]))` | no |
| `mcs48` | logic MCS-48 bus | binary `romdata` | no |
| `maple_bus` | logic `sdcka`,`sdckb` | binary per field | no |

## Invariants

- `numbers_and_state` with `interp=enum` opens the file named by the
  `mapping` option relative to the process working directory; `.json`/`.js`
  files are parsed, `.py` files are executed with `exec()`. The mapping
  option is therefore trusted input, like any other decoder option.
- `z80` disassembles from `tables.py`; instruction decoding depends on
  seeing every bus cycle (`wait()` on every sample).
- `nes_gamepad` reads the controller byte from MISO.

## Key behaviors

- `REQ-FUNC-62c554be` — LED, seven-segment and TFT display decoding.
- `REQ-FUNC-6831d9b8` — timing, PWM, jitter and bitrate measurement; SamplerateError set.
- `REQ-FUNC-8169e601` — edge counting and Gray-code decoding.
- `REQ-FUNC-e82e49b6` — Miller, Morse and DCF77 decoding.
- `REQ-FUNC-91e1a3c6` — `numbers_and_state` interpretation and packets.
- `REQ-FUNC-2ba96b83` — Z80, MCS-48, Maple Bus and NES controller decoding.
- `amulet_ascii` annotates Amulet LCD ASCII commands (no req: most command
  handlers fail at runtime; see the adoption journal).

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/max72xx/`, `decoders/rgb_led_spi/`, `decoders/rgb_led_ws281x/`, `decoders/seven_segment/`, `decoders/st7735/` — display drivers.
- `decoders/amulet_ascii/` (+ `lists.py` command table) — Amulet LCD ASCII protocol.
- `decoders/counter/`, `decoders/graycode/`, `decoders/guess_bitrate/`, `decoders/jitter/`, `decoders/pwm/`, `decoders/timing/` — measurement utilities.
- `decoders/numbers_and_state/` — bits to numbers or enum names.
- `decoders/miller/`, `decoders/morse/`, `decoders/dcf77/` — line and time codes.
- `decoders/z80/` (+ `tables.py` instruction tables), `decoders/mcs48/`, `decoders/maple_bus/`, `decoders/nes_gamepad/` — retro computing.
