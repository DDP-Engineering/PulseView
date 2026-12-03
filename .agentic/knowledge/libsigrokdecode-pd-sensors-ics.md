<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-sensors-ics

## Routing

Pick this page for chip decoders of sensors, ADC/DAC, RTC and I/O expanders:
`ad5626`, `ad79x0`, `ade77xx`, `adns5020`, `adxl345`, `am230x`, `caliper`,
`ds1307`, `rtc8564`, `ds2408`, `ds28ea00`, `lm75`, `ltc242x`, `ltc26x7`,
`mcp230xx`, `mlx90614`, `mxc6225xu`, `nunchuk`, `pca9571`, `tca6408a`,
`tlc5620`. Signals: register pointer, vref, temperature, humidity, date/time,
GPIO port state, accelerometer, Wii Nunchuk, digital caliper.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: the `i2c`, `spi` and `onewire_network` decoders these stack on are
  in `libsigrokdecode-pd-serial-buses`; RF transceiver chips in
  `libsigrokdecode-pd-rf-ir-rfid`; memory chips in `libsigrokdecode-pd-memory`.

## Purpose and boundaries

Leaf decoders that turn bus transfers into chip register meanings and
physical values. None publishes OUTPUT_PYTHON, META or binary; `pca9571` and
`tca6408a` publish OUTPUT_LOGIC port states. All are upstream sigrok files
(commit `71f45144`), unmodified here.

## Public interface

Shared patterns:

- I2C register decoders (`ds1307`, `rtc8564`, `ltc26x7`,
  `mxc6225xu`, `nunchuk`, `tca6408a`, `mcp230xx`) use one copied string
  state machine: IDLE -> GET SLAVE ADDR -> GET REG ADDR (first DATA WRITE is
  the pointer) -> WRITE REGS, or START REPEAT -> READ REGS; each byte goes to
  `handle_reg_0x%02x` and the pointer auto-increments without wrap or bounds
  check. Most have no slave-address filter (`ds1307` filters 0x68,
  `pca9571` 0x25, `tca6408a` 0x20/0x21; `mcp230xx` only warns).
- `lm75` keeps the chip's pointer register instead: the first byte of a
  write sets it, it starts at 0 and persists across transactions, and it
  never auto-increments; temperatures are 9-bit two's complement. It has
  no slave-address filter and only warns outside 0x48-0x4F.
- SPI decoders either rebuild a word from `BITS` (`ad5626`, `ad79x0`,
  `ltc242x`) or gather `DATA` bytes into command plus payload (`ade77xx`,
  `adns5020`, `adxl345`), keyed on CS-CHANGE; only `ad79x0` copes with a
  missing MOSI or MISO channel.
- Values are converted with fixed formulas (code / full scale x vref, BCD,
  mg/LSB) and annotated as `[class, [long, short, ...]]`.

| Decoder | Input | Options |
|---|---|---|
| `ad5626`, `ade77xx`, `adns5020`, `adxl345` | `spi` | - |
| `ad79x0`, `ltc242x` | `spi` | `vref` 1.5 |
| `ds1307`, `rtc8564`, `mlx90614`, `mxc6225xu`, `nunchuk`, `pca9571`, `tca6408a` | `i2c` | - |
| `lm75` | `i2c` | `sensor` lm75, `resolution` 9 |
| `ltc26x7` | `i2c` | `chip` ltc2607, `vref` 1.5 |
| `mcp230xx` | `i2c` | `type` MCP23017 |
| `ds2408`, `ds28ea00` | `onewire_network` | - |
| `am230x` | logic `sda` | `device` |
| `caliper` | logic `clk`,`data` | `timeout_ms` 10, `unit` keep, `changes` no |
| `tlc5620` | logic `clk`,`data` (+`load`,`ldac`) | `vref_a`..`vref_d` 3.3 |

## Invariants

- `caliper` needs a samplerate only for its packet timeout: without one it
  raises `SamplerateError` unless `timeout_ms` is 0.
- Register decoding depends on the pointer written first in the same
  transfer or an earlier one; a capture that starts mid-transfer decodes
  bytes against the wrong register.
- `mcp230xx` tracks IOCON.BANK from the traffic to pick BANK0 or BANK1
  register names.
- `pca9571` and `tca6408a` are the only decoders in this group that draw
  logic traces (OUTPUT_LOGIC).

## Key behaviors

- `REQ-FUNC-a0a8887b` — I2C register pointer, auto-increment and value annotations.
- `REQ-FUNC-b81699fa` — RTC date/time summaries.
- `REQ-FUNC-c823f2cf` — GPIO expander OUTPUT_LOGIC port states.
- `REQ-FUNC-478cb81c` — SPI ADC, DAC and sensor register decoding.
- `REQ-FUNC-0f6105ca` — AM230x/DHT, caliper and TLC5620 from logic.
- `REQ-FUNC-bd0adfa4` — DS2408 and DS28EA00 function commands.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/ad5626/`, `decoders/ad79x0/`, `decoders/ltc242x/`, `decoders/ltc26x7/`, `decoders/tlc5620/` — ADCs and DACs.
- `decoders/ade77xx/` (+ `lists.py` registers) — ADE7758 energy meter. `decoders/adns5020/` — optical mouse sensor.
- `decoders/adxl345/` (+ `lists.py` registers) — accelerometer. `decoders/mxc6225xu/` — accelerometer.
- `decoders/am230x/` — AM230x/DHT humidity sensors. `decoders/lm75/`, `decoders/mlx90614/` — temperature sensors.
- `decoders/ds1307/`, `decoders/rtc8564/` — real-time clocks.
- `decoders/ds2408/`, `decoders/ds28ea00/` — 1-Wire switch and thermometer.
- `decoders/mcp230xx/`, `decoders/pca9571/`, `decoders/tca6408a/` — I/O expanders.
- `decoders/nunchuk/` — Wii Nunchuk. `decoders/caliper/` — digital caliper.
