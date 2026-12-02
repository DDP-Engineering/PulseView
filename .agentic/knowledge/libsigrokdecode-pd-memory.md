<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-memory

## Routing

Pick this page for memory-device decoders: `eeprom24xx`, `eeprom93xx`,
`spiflash`, `sdcard_sd`, `sdcard_spi`, `sle44xx`, `sda2506`, `x2444m`,
`ds243x`, `atsha204a`, and the `common.sdcard` command tables. Signals: chip
option, page write, RDID, SD CMD/ACMD names, CID/CSD, smart card ATR,
DS2432/DS2433, ATSHA204A opcodes.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`; part tables in
  `eeprom24xx/lists.py` and `spiflash/lists.py`.
- Focused tests: none exist.
- Nearby: the buses these stack on (`i2c`, `spi`, `microwire`,
  `onewire_network`) are in `libsigrokdecode-pd-serial-buses`; the
  `common.srdhelper` package in `libsigrokdecode-python-api`.

## Purpose and boundaries

Leaf decoders that interpret memory and secure-memory devices: they annotate
commands, addresses and data, and four of them export the transferred bytes
as binary. None publishes OUTPUT_PYTHON. All are upstream sigrok files
(commit `71f45144`), unmodified here.

## Public interface

Shared decoder pattern: stacked decoders implement `decode(ss, es, data)`
and dispatch through a string state machine (often
`getattr(self, 'handle_' + state)`); logic decoders loop on `wait()`. Bytes
are collected per transaction and field spans come from the per-bit
`ss`/`es` the bus decoder supplies. Input length is rarely validated.

| Decoder | Input | Options | Binary classes |
|---|---|---|---|
| `eeprom24xx` | `i2c` (`ADDRESS*`, `DATA*`, `BITS`) | `chip` (17 parts, default `generic`), `addr_counter` | `binary` |
| `eeprom93xx` | `microwire` packets | `addresssize` 8, `wordsize` 16, `format` hex/ascii | `address`, `data` |
| `spiflash` | `spi` (`DATA`, `CS-CHANGE`) | `chip` (9 parts), `format` | - |
| `sdcard_sd` | logic `cmd`,`clk` (+ `dat0..3` unused) | - | - |
| `sdcard_spi` | `spi` (`DATA`, `BITS`) | - | - |
| `sle44xx` | logic `rst`,`clk`,`io` | - | `bytes` |
| `sda2506` | logic `clk`,`d`,`ce` | - | - |
| `x2444m` | `spi` | - | - |
| `ds243x` | `onewire_network` | - | `mem_read` |
| `atsha204a` | `i2c` | - | - |

- `common/sdcard/mod.py`: `cmd_names`, `acmd_names` (index 0-63),
  `accepted_voltages`, `sd_status` (empty); imported by `sdcard_sd`
  (all) and `sdcard_spi` (names only).
- `spiflash/lists.py`: `cmds` (OrderedDict building annotation classes and
  `handle_<name>` dispatch), `chips`, `device_name[vendor][device_id]`.
- `eeprom24xx/lists.py`: `chips` with `addr_bytes`, `addr_pins`,
  `page_size` used by the decoder (`size`, `page_wraparound`, `max_speed`
  are carried but unused).

## Invariants

- The chip option, not the traffic, decides EEPROM address width and page
  size; `spiflash` never checks RDID against the selected chip.
- `ds243x` picks DS2432 or DS2433 command layouts from the ROM family code
  (0x33, 0x23).
- `sdcard_spi` names commands from `common.sdcard`; renaming or reindexing
  those tables changes both SD decoders.

## Key behaviors

- `REQ-FUNC-e2581f60` — 24xx EEPROM transfer classification, page warnings, binary.
- `REQ-FUNC-4d26911c` — 93xx Microwire EEPROM instructions.
- `REQ-FUNC-a090485a` — SPI flash commands and device names per chip.
- `REQ-FUNC-d6c26aa2` — SD card commands and responses, SD and SPI modes.
- `REQ-FUNC-51906bf5` — smart-card, serial EEPROM and secure-memory devices.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/eeprom24xx/` (+ `lists.py` part table) — I2C EEPROMs.
- `decoders/eeprom93xx/` — Microwire EEPROMs.
- `decoders/spiflash/` (+ `lists.py` command, chip and device tables) — SPI NOR flash.
- `decoders/sdcard_sd/`, `decoders/sdcard_spi/` — SD card native and SPI modes.
- `decoders/common/sdcard/__init__.py`, `mod.py` — shared SD command tables.
- `decoders/sle44xx/` — SLE4432/4442 memory cards. `decoders/sda2506/` — Siemens SDA2506 EEPROM.
- `decoders/x2444m/` — Xicor X2444M NOVRAM. `decoders/ds243x/` — Maxim DS2432/DS2433 1-Wire EEPROM.
- `decoders/atsha204a/` — Microchip ATSHA204A crypto memory.
