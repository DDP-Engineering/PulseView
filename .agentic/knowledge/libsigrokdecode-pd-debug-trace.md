<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-debug-trace

## Routing

Pick this page for debug, trace and MCU-programming decoders: `jtag`,
`cjtag`, `jtag_ejtag`, `jtag_stm32`, `swd`, `swim`, `arm_tpiu`, `arm_itm`,
`arm_etmv3`, `aud`, `avr_isp`, `avr_pdi`, `signature`. Signals: TAP state,
IR/DR scan, IEEE 1149.7, SWD ACK, SWO/ITM stimulus, ETM branch, objdump ELF
mapping, AVR ISP fuses, PDI, STM8 SWIM, signature analysis.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: `uart` and `spi`, which `arm_tpiu`/`arm_itm`/`arm_etmv3` and
  `avr_isp` stack on, are in `libsigrokdecode-pd-serial-buses`.

## Purpose and boundaries

These decoders reconstruct on-chip debug and trace traffic. Three stacks:
`jtag`/`cjtag` -> `jtag_ejtag`, `jtag_stm32`; `uart` -> `arm_tpiu` ->
`arm_itm`, `arm_etmv3`; `spi` -> `avr_isp`. `swd`, `swim`, `aud`,
`avr_pdi` and `signature` read logic directly. All are upstream sigrok files
(commit `71f45144`), unmodified here.

## Public interface

Shared pattern: logic decoders wait on clock edges and run hand-written state
machines over bit lists or `'0'/'1'` strings (`swd` matches with regexes);
the byte-stream trace decoders keep a buffer cleared after a gap and a sync
buffer that forces resync, and dispatch to `handle_<ptype>` where `None`
means "incomplete". Malformed input is rarely validated.

| Decoder | Input | OUTPUT_PYTHON / binary | External dependency |
|---|---|---|---|
| `jtag` | logic `tdi`,`tdo`,`tck`,`tms` (+`trst`,`srst`,`rtck` unused) | `['NEW STATE', s]`, `['IR TDI'/'IR TDO'/'DR TDI'/'DR TDO', [bitstr, [[ss,es],...]]]` MSB first | - |
| `cjtag` | logic `tckc`,`tmsc` | same packets as `jtag` | - |
| `jtag_ejtag`, `jtag_stm32` | `jtag` | - | - |
| `swd` | logic `swclk`,`swdio`; option `strict_start` | `[AP/DP_READ/WRITE, (addr, data, ack)]`, `['LINE_RESET', None]` | - |
| `swim` | logic `swim`; option `debug` | binary `tx`, `rx` | - |
| `arm_tpiu` | `uart`; options `stream`, `sync_offset` | `['DATA', 0, (byte, [])]` (uart-style) | - |
| `arm_itm`, `arm_etmv3` | `uart` (usually via `arm_tpiu`) | - | `objdump` binary + `elffile` option |
| `avr_isp` | `spi` | - | `parts.py` table |
| `avr_pdi` | logic `reset`,`data` | binary `bytes` | - |
| `aud`, `signature` | logic | - | - |

## Invariants

- `jtag` assumes the TAP starts in RUN-TEST/IDLE and emits `NEW STATE
  UPDATE-*` before that scan's bitstrings; consumers depend on this order.
- `swd` publishes `(addr, data, ack)` in that order (its docstring says
  `(address, ack, data)`).
- `arm_itm`/`arm_etmv3` run `objdump` with `subprocess` from `start()` only
  when `elffile` is set; without it they decode packets without source
  mapping.
- `swim` raises `SamplerateError` from `start()` without a samplerate.
- `arm_tpiu` re-publishes trace bytes in `uart`'s packet shape so ITM/ETM
  decoders can stack on either.

## Key behaviors

- `REQ-FUNC-1477f1de` — TAP state tracking and bitstring packets (jtag, cjtag).
- `REQ-FUNC-c61ac674` — EJTAG and STM32 register views.
- `REQ-FUNC-1c7cea8e` — SWD transactions and packets.
- `REQ-FUNC-6fb449e2` — TPIU deframing, ITM and ETMv3 trace, objdump mapping.
- `REQ-FUNC-d4dc397f` — AVR ISP/PDI, SWIM, AUD and signature analysis.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/jtag/`, `decoders/cjtag/` — 4-wire and 2-wire JTAG.
- `decoders/jtag_ejtag/`, `decoders/jtag_stm32/` — MIPS EJTAG and STM32 JTAG register views.
- `decoders/swd/` — ARM Serial Wire Debug. `decoders/swim/` — STM8 SWIM.
- `decoders/arm_tpiu/`, `decoders/arm_itm/`, `decoders/arm_etmv3/` — ARM trace stack.
- `decoders/avr_isp/` (+ `parts.py` part IDs) — AVR SPI programming. `decoders/avr_pdi/` — AVR XMEGA PDI.
- `decoders/aud/` — Renesas AUD. `decoders/signature/` — HP signature analysis.
