<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-rf-ir-rfid

## Routing

Pick this page for radio transceiver chips (`cc1101`, `mrf24j40`,
`nrf24l01`, `nrf905`, `rfm12`, `adf435x`, `st25r39xx_spi`, `pan1321`),
125 kHz RFID and access control (`em4100`, `em4305`, `t55xx`, `wiegand`),
pure-Python infrared remotes (`ir_nec`, `ir_rc5`, `ir_rc6`, `ir_sirc`,
`rc_encode`), on-off keying (`ook`, `ook_oregon`, `ook_vis`) and Qi wireless
power (`qi`). Signals: transceiver registers, XN297, NFC reader, EM4100 tag
ID, T5577, Wiegand 26-bit, NEC/RC5/RC6/SIRC, 433 MHz, Oregon Scientific.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: `ir_irmp` and `libirmp` are in `libsigrokdecode-irmp`; `spi` and
  `uart` in `libsigrokdecode-pd-serial-buses`.

## Purpose and boundaries

Decoders for wireless links seen from the wire side: the SPI configuration of
radio chips, the demodulated baseband of RFID, IR and OOK links, and Qi
power-transfer packets. Only `ook` and `ook_vis` publish OUTPUT_PYTHON. All
are upstream sigrok files (commit `71f45144`), unmodified here.

## Public interface

Shared patterns:

- SPI radio decoders take the first MOSI byte as the command and collect the
  rest until chip select rises; `cc1101`, `nrf24l01` and `st25r39xx_spi`
  ignore traffic until chip select has been released once.
- Logic-input decoders wait on edges, measure widths and compare them with
  protocol constants scaled by the samplerate, with fixed tolerances; most,
  `ir_nec` and `ir_sirc` included, raise a module-local `SamplerateError`.

| Decoder | Input | Options / outputs |
|---|---|---|
| `cc1101`, `mrf24j40`, `nrf905`, `rfm12`, `adf435x`, `st25r39xx_spi` | `spi` | - |
| `nrf24l01` | `spi` | `chip` nrf24l01/xn297 |
| `pan1321` | `uart` | - |
| `em4100` | logic `data` | `polarity`, `datarate` 64, `coilfreq` 125000 |
| `em4305`, `t55xx` | logic `data` | field-clock thresholds, `em4100_decode` |
| `wiegand` | logic `d0`,`d1` | `active`, `bitwidth_ms` |
| `ir_nec` | logic `ir` | `polarity`, `cd_freq`, `extended` |
| `ir_rc5`, `ir_rc6`, `ir_sirc` | logic `ir` | `polarity`, `protocol` (rc5) |
| `rc_encode` | logic `data` | `linecoding`, `remote` |
| `ook` | logic `data` | `invert`, `decodeas`, `preamble`, `preamlen`, `diffmanvar`; binary `pulse-lengths`; OUTPUT_PYTHON `[[ss, es, '0'/'1'/'E'], ...]` |
| `ook_oregon` | `ook` | `unknown`; binary `data-hex` |
| `ook_vis` | `ook` | `displayas`, `synclen`, `syncoffset`, `refsample`; republishes the `ook` list |
| `qi` | logic `qi` | - |

## Invariants

- `ook` publishes a frame only when it has fewer than 5 decode errors.
- `ook_vis` passes `ook`'s list object on unchanged, so a decoder stacked on
  `ook_vis` sees the same payload shape as one stacked on `ook`.
- `nrf24l01` with `chip=xn297` adds the XN297 registers to a module-level
  table shared by every instance in the process.

## Key behaviors

- `REQ-FUNC-d3824bbb` — SPI radio transceiver and synthesizer register decoding.
- `REQ-FUNC-8db207fe` — PAN1321 AT command exchanges.
- `REQ-FUNC-7a9e0fac` — EM4100, EM4305, T55xx and Wiegand; SamplerateError.
- `REQ-FUNC-102c6d84` — NEC, RC5, RC6, SIRC and rc_encode remotes.
- `REQ-FUNC-9d4f3911` — OOK decoding, Oregon Scientific sensors and OOK visualisation.
- `REQ-FUNC-41ba5ee9` — Qi wireless power packets.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/cc1101/`, `decoders/mrf24j40/`, `decoders/st25r39xx_spi/` (each + `lists.py` register tables) — radio and NFC chips.
- `decoders/nrf24l01/`, `decoders/nrf905/`, `decoders/rfm12/`, `decoders/adf435x/` — radio chips and PLL synthesizer.
- `decoders/pan1321/` — Panasonic Bluetooth module AT commands.
- `decoders/em4100/`, `decoders/em4305/`, `decoders/t55xx/`, `decoders/wiegand/` — RFID and access control.
- `decoders/ir_nec/`, `decoders/ir_rc5/`, `decoders/ir_sirc/` (each + `lists.py` device and command names), `decoders/ir_rc6/`, `decoders/rc_encode/` — IR and RF remotes.
- `decoders/ook/`, `decoders/ook_oregon/` (+ `lists.py` sensor IDs), `decoders/ook_vis/` — on-off keying.
- `decoders/qi/` — Qi wireless power.
