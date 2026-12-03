<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-industrial-automotive

## Routing

Pick this page for automotive buses (`can`, `flexray`, `lin`,
`sae_j1850_vpw`), industrial and RC fieldbuses (`modbus`, `dmx512`,
`sbus_futaba`, `pjdl`, `pjon`), lighting (`dali`, `dsi`), motion
(`stepper_motor`, `xy2-100`) and network management (`mdio`, `cfp`, `xfp`,
`enc28j60`, `common.plugtrx`). Signals: CAN FD, BRS, FlexRay CRC, LIN
checksum, OBD VPW, Modbus RTU CRC, DMX512 slots, S.BUS channels, PJON, DALI
DAPC, MDIO Clause 22/45, SFP/XFP serial ID, ENC28J60 banks.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: `uart`, `spi`, `i2c` are in `libsigrokdecode-pd-serial-buses`; the
  imported Ethernet chain (`nrzi`..`udp`) is in
  `libsigrokdecode-pd-networking-stack`.

## Purpose and boundaries

Decoders for vehicle, factory, lighting and network-management buses. `can`,
`flexray`, `sae_j1850_vpw`, `dali`, `dsi`, `pjdl`, `mdio`, `stepper_motor`
and `xy2-100` read logic; `lin`, `modbus`, `dmx512`, `sbus_futaba` stack on
`uart`, `pjon` on `pjdl`, `cfp` on `mdio`, `xfp` on `i2c`, `enc28j60` on
`spi`. All are upstream sigrok files (commit `71f45144`), unmodified here.

## Public interface

Shared patterns: `can` and `flexray` share one bit-timing scheme that
re-synchronises on falling edges and skips to the computed sample point;
`dali` and `dsi` share a Manchester state machine that processes every
sample; timing decoders raise a local `SamplerateError`.

| Decoder | OUTPUT_PYTHON (stacking contract) | Integrity check |
|---|---|---|
| `can` | `(frame_type, full_id, rtr_type, dlc, data_bytes)` | CRC field annotated, not verified |
| `flexray` | - | header CRC-11, frame CRC-24 |
| `lin` | - | PID parity; classic/enhanced checksum |
| `sae_j1850_vpw` | - | checksum not verified |
| `modbus` | declares `modbus` output, publishes nothing | CRC-16 (0xA001) |
| `dmx512` | `['PACKET', [(ss, es, value, valid), ...]]` | timing warnings |
| `sbus_futaba` | `['HEADER'/'PROPORTIONAL'/'DIGITAL'/'FLAG'/'FOOTER', ...]` | - |
| `pjdl` | `[ptype, value]`: PAD_BIT, SHORT_BIT, DATA_BIT, SYNC_PAD, FRAME_INIT, SYNC_RESP_WAIT, DATA_BYTE, FRAME_DATA | - |
| `pjon` | - | CRC8 (reflected 0x97), CRC32 |
| `mdio` | `[(clause45, c45_addr, is_read, portad, devad, data)]` | - |
| `xy2-100` | - | parity |
| `dali`, `dsi`, `stepper_motor`, `cfp`, `xfp`, `enc28j60` | - | - |

- `common/plugtrx/mod.py`: lookup tables for pluggable transceivers
  (module IDs, alarm thresholds, connectors, transceiver codes, encodings,
  device technologies); imported only by `xfp`.
- Table files: `dali/lists.py` (commands, device types),
  `enc28j60/lists.py` (register banks).

## Invariants

- `can` switches to `fast_bitrate` after BRS in FD frames; destuffing is
  dynamic.
- `dmx512` flushes a packet only when the next break arrives.
- `modbus` shows each address with its Modicon reference number from
  `reference()`: coils 0xxxx, discrete inputs 1xxxx, input registers 3xxxx,
  holding registers 4xxxx, address + 1, six digits above address 9998.
- `pjdl` requires at least 1 MHz sampling and raises `SamplerateError` below it.
- `xfp` decodes by a running byte counter from the first read, not from the
  I2C address pointer.

## Key behaviors

- `REQ-FUNC-2a2919ad` — CAN and CAN FD frames and published tuples.
- `REQ-FUNC-36e61fb2` — FlexRay frames and CRC verdicts.
- `REQ-FUNC-76a33068` — LIN and SAE J1850 VPW.
- `REQ-FUNC-f41459c2` — Modbus RTU, DMX512 and S.BUS over UART.
- `REQ-FUNC-b14cfc86` — DALI and DSI lighting.
- `REQ-FUNC-5df3eb4a` — PJDL link and PJON packets.
- `REQ-FUNC-db3cd3da` — stepper motor and XY2-100.
- `REQ-FUNC-d42a30ac` — MDIO, CFP, XFP and ENC28J60.
- `REQ-FUNC-e9c90f1b` — `SamplerateError` for can, flexray, sae_j1850_vpw, dali, dsi.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/can/`, `decoders/flexray/`, `decoders/lin/`, `decoders/sae_j1850_vpw/` — vehicle buses.
- `decoders/modbus/`, `decoders/dmx512/`, `decoders/sbus_futaba/` — UART-based fieldbus and RC.
- `decoders/pjdl/`, `decoders/pjon/` — PJON stack.
- `decoders/dali/` (+ `lists.py`), `decoders/dsi/` — lighting.
- `decoders/stepper_motor/`, `decoders/xy2-100/` — motion.
- `decoders/mdio/`, `decoders/cfp/`, `decoders/xfp/`, `decoders/enc28j60/` (+ `lists.py`) — network management.
- `decoders/common/plugtrx/__init__.py`, `mod.py` — transceiver lookup tables.
