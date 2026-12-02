<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-serial-buses

## Routing

Pick this page for the wire-level bus decoders other decoders stack on:
`uart`, `spi`, `i2c`, `i2cdemux`, `i2cfilter`, `onewire_link`,
`onewire_network`, `microwire`, `parallel`, and the leaf bus decoders
`ssi32`, `sdq`, `lfast`, `sipi`, `ps2`, `lpc`. Signals: baudrate, parity,
CPOL/CPHA, chip select, I2C address format, 1-Wire overdrive, ROM code,
LFAST/SIPI, PS/2 keyboard, LPC cycles.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: only `uart` is loaded by a test
  (`02_Tools/test/appimage_runtime_smoke.sh`, `arm64_appimage_runtime_smoke.sh`:
  `-P uart --show`); no bus is decoded by any test.
- Nearby: chips on these buses belong to `libsigrokdecode-pd-memory`,
  `-pd-sensors-ics`, `-pd-rf-ir-rfid`, `-pd-debug-trace`,
  `-pd-industrial-automotive`; the `wait()`/`put()` contract to
  `libsigrokdecode-python-api`.

## Purpose and boundaries

These decoders turn logic samples into bytes and bus events, and publish them
on OUTPUT_PYTHON so protocol and chip decoders can stack on top. All are
upstream sigrok files (commit `71f45144`), unmodified here.

## Public interface

Shared decoder pattern: `__init__` calls `reset()`; `start()` registers
outputs and reads options; `metadata()` stores the samplerate. Timing-driven
decoders (`uart`, `onewire_link`, `sdq`) raise a module-local
`SamplerateError` without one; `spi` and `i2c` use it only for an optional
OUTPUT_META bitrate; `lfast` measures bit time from the signal. Missing
optional channels are checked with `has_channel()` and raise a local
`ChannelError`. Stacked decoders switch on `data[0]` and ignore unknown
packet types.

| Decoder | Stacks on | OUTPUT_PYTHON published (stacking contract) |
|---|---|---|
| `uart` | logic `rx`,`tx` (optional) | `[ptype, rxtx, pdata]`: STARTBIT, DATA `(value, [[bit, ss, es], ...])`, PARITYBIT, PARITY ERROR, STOPBIT, INVALID STARTBIT/STOPBIT, FRAME `(value, valid)`, BREAK, IDLE |
| `spi` | logic `clk` + `miso`,`mosi`,`cs` | `['CS-CHANGE', old, new]`, `['BITS', mosi_bits, miso_bits]` (last bit first), `['DATA', mosi, miso]`, `['TRANSFER', [Data(ss, es, val)], [...]]` |
| `i2c` | logic `scl`,`sda` | `[ptype, pdata]`: START, START REPEAT, STOP, ACK, NACK (None); ADDRESS READ/WRITE, DATA READ/WRITE (int); BITS `[[bit, ss, es], ...]` LSB first |
| `i2cfilter` | `i2c` | i2c packets of matching address/direction, unchanged |
| `i2cdemux` | `i2c` | i2c packets per address on streams `i2c-0x..` |
| `onewire_link` | logic `owr` | `['RESET/PRESENCE', bool]`, `['BIT', bit]` |
| `onewire_network` | `onewire_link` | `['RESET/PRESENCE', bool]`, `['ROM', int64]`, `['DATA', byte]` |
| `microwire` | logic `cs`,`sk`,`si`,`so` | list of `PyPacket(ss, es, si, so)` per CS period |
| `parallel` | logic `clk`,`reset`,`d0`..`d15` (optional) | `['ITEM', (item, bus_width)]`, `['WORD', (word, bus_width, wordsize)]` |
| `lfast` | logic `data` | data channels 4..11: list of `(ss, es, byte)` |
| `ssi32`, `sdq`, `sipi`, `ps2`, `lpc` | `spi`, logic, `lfast`, logic, logic | none (annotations only; `sipi` also binary) |

## Invariants

- The OUTPUT_PYTHON packet shapes above are a cross-decoder API: dozens of
  decoders index into them by position (`data[0]`, `pdata[0]`).
- `uart` samples each bit at `sample_point` percent of
  `samplerate / baudrate`; RX and TX are independent state machines.
- `spi` samples only while CS# is asserted (or always with no CS channel).
  With no CS channel it publishes one `['CS-CHANGE', None, None]`; `cc1101`,
  `nrf24l01`, `nrf905` and `st25r39xx_spi` raise "CS# pin required" on it.
- `i2c` annotates addresses without the R/W bit when `address_format` is
  `shifted` (the default) and with it when `unshifted`; OUTPUT_PYTHON always
  carries the 7-bit address.
- `onewire_link` switches to overdrive after ROM command 0x3C or 0x69.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| UART framing, parity, inversion, packet delimiters | `uart/pd.py` `get_*_bits`, `handle_packet` | none yet |
| SPI mode or word size | `spi/pd.py` `handle_bit`, `find_clk_edge` | none yet |
| I2C address/data handling | `i2c/pd.py` `handle_address_or_data` | none yet |
| Packet shape consumed by a chip decoder | the table above, then the consumer's `decode()` | none yet |

## Key behaviors

- `REQ-FUNC-a7e8c8bb` — UART frames, conditions and OUTPUT_PYTHON packets.
- `REQ-FUNC-1d864abd` — SPI words per mode and chip select.
- `REQ-FUNC-d323b7b9` — I2C transactions, 7/10-bit addresses, packets.
- `REQ-FUNC-bb2705d6` — I2C filtering and demultiplexing by address.
- `REQ-FUNC-a73f1653` — 1-Wire link timing and network layer.
- `REQ-FUNC-98a45831` — Microwire and parallel bus packets.
- `REQ-FUNC-cb3b984d` — leaf decoders annotate their frame fields.
- `REQ-FUNC-59d182c9` — `SamplerateError` for timing-based decoders.

## Files

For each decoder directory below, `__init__.py` holds the module docstring
(shown as decoder help) and `pd.py` the `Decoder` class.

- `decoders/uart/` — asynchronous serial, RX/TX, BREAK/IDLE, binary per direction.
- `decoders/spi/` — SPI with CS, modes 0-3, word size, binary per line, bitrate META.
- `decoders/i2c/` — I2C with 7/10-bit addressing, binary per transfer type, bitrate META.
- `decoders/i2cdemux/`, `decoders/i2cfilter/` — per-address split and filter of i2c packets.
- `decoders/onewire_link/`, `decoders/onewire_network/` — 1-Wire timing and ROM/transport layers.
- `decoders/microwire/` — Microwire bit packets. `decoders/parallel/` — generic parallel bus.
- `decoders/ssi32/` — SSI32 frames over SPI. `decoders/sdq/` — Apple/TI SDQ single-wire.
- `decoders/lfast/`, `decoders/sipi/` — LFAST physical layer and SIPI over it.
- `decoders/ps2/` — PS/2 device-to-host frames. `decoders/lpc/` — Low Pin Count bus.
