<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-scope-direct

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `hantek-dso`, `hantek-6xxx`, `hung-chang-dso-2100`,
  `link-mso19`, `raspberrypi-pico`; Hantek DSO-2090/2150/2250/5200/5200A,
  Hantek 6022BE/BL, DDS120, ISDS205B, FX2 firmware upload, parallel port and
  libieee1284, MSO-19, `SRPICO` identification, RLE stream.
- First entry point: the driver's `api.c` (option tables, scan, acquisition
  start), then `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: the first-party Hantek DSO-3062L (USB 04b5:3062,
  resident firmware, its own protocol) -> `libsigrok-driver-hantek-dso3062l`;
  SCPI scopes -> `libsigrok-drivers-scope-scpi`; USB, serial and EZ-USB
  helpers -> `libsigrok-transport-comm`.

## Purpose and boundaries

Five upstream oscilloscope and MSO drivers using vendor protocols rather than
SCPI, over libusb with FX2 firmware upload (`hantek-dso`, `hantek-6xxx`), a
raw parallel port (`hung-chang-dso-2100`), libserialport (`link-mso19`) and
USB CDC serial (`raspberrypi-pico`). The three Hantek drivers are distinct:
`hantek-dso` drives the DSO-2090/2150/2250/5200 family with Hantek's own
firmware and triggered frames; `hantek-6xxx` drives the 6022BE/BL and clones
with open fx2lafw firmware, streaming without a trigger; `hantek-dso3062l` is
not in this group.

## Public interface

- Shared pattern: `SR_REGISTER_DEV_DRIVER` with `std_*` helpers; each analog
  channel in its own group; settings stored in the device context and mostly
  sent at acquisition start; data as analog packets in volts (and logic
  packets where the device has logic channels).
- FX2 drivers: scan matches the cold-boot USB id, uploads the firmware with
  `ezusb_upload_firmware` and reopens the device on the same port path after
  renumeration (up to 3000 ms).

| Driver | Devices / connection | Firmware | Channels | Rates / timebase | Vdiv / coupling | Trigger |
|---|---|---|---|---|---|---|
| `hantek-dso` | cold 04b4:{2090,2150,2250,5200,520a} -> 04b5 | `hantek-dso-<model>.fw` | CH1, CH2 | timebase 10 us-400 ms; sample rate only on DSO-2250 | 10 mV-5 V; AC/DC/GND | CH1/CH2/EXT, slope, level, capture ratio |
| `hantek-6xxx` | 6022BE/BL, DSO2020, DDS120, MDSO, ISDS205B -> 1d50:608e | `fx2lafw-*.fw` per model | CH1, CH2 | 100 kHz-48 MHz list | 1 V-100 mV (model-specific); AC/DC on some models | none |
| `hung-chang-dso-2100` | libieee1284 port in `conn` | on-board MCU | A, B (one at a time) | 20 Hz-100 MHz; buffer 1000-10238 | 10 mV-5 V; DC/AC/GND; probe factor | A/B/EXT, slope |
| `link-mso19` | libserialport USB 3195:f190 | none | DSO analog + 8 logic | 100 Hz-200 MHz; exactly 1024 samples | DC/AC; probe factor; offset | DSO or LA source |
| `raspberrypi-pico` | USB CDC serial in `conn` | sigrok-pico firmware | up to 8 analog, up to 32 logic as reported | 5 kHz-240 MHz list | per-channel scale and offset from device | software on logic |

## Invariants

- After an FX2 firmware upload the device is found again by firmware USB id
  and port path (hantek-6xxx also by device release number); the connection id
  fails while the address is still unknown
  (`src/hardware/hantek-dso/protocol.c:124-138`, `hantek-6xxx/protocol.c:40-55`).
- hantek-dso sends a BEGINCOMMAND control transfer before every bulk command.
- Volts conversion: Hantek raw x R/255 - R/2 with R = vdiv x 8 (hantek-dso) or
  x 10 (hantek-6xxx); hung-chang (raw - 0x80) x factor; MSO-19
  (512 - raw) x volts-per-bit x probe - offset; Pico raw x scale + offset.
- hantek-dso and hung-chang enclose frames in frame begin and end packets;
  a frame limit of 0 means unlimited for hantek-dso and one frame for
  hung-chang.
- hung-chang allows only one enabled channel and applies settings through
  `config_commit`.
- link-mso19 accepts only a sample limit of 1024 and rates from its table.
- raspberrypi-pico needs a `*` acknowledgement for every configuration command
  and contiguous enabled digital channels.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add a Hantek FX2 model | `dev_profiles` in `hantek-dso/api.c` or `hantek-6xxx/api.c` | bench scan with firmware upload |
| hantek-dso vdiv, timebase or rate lists | tables in `hantek-dso/api.c`, enums in `protocol.h`, encoders in `protocol.c` | bench capture |
| hantek-6xxx rate or vdiv | `hantek-6xxx/protocol.h` tables, `protocol.c` | bench capture |
| Volts conversion | conversion lines in each driver's receive path | DC reference capture |
| hung-chang state machine | `hung-chang-dso-2100/protocol.c` | LPT bench capture |
| MSO-19 wire format | `link-mso19/protocol.c`, `protocol.h` | bench capture |
| Pico commands or stream parser | `raspberrypi-pico/api.c`, `protocol.c` | Pico bench capture |

## Key behaviors

- `REQ-FUNC-0ddbc76d` — cold Hantek FX2 scopes get firmware and are reopened.
- `REQ-FUNC-1fd174c4` — Hantek DSO and Hung-Chang accept only listed settings.
- `REQ-DATA-f212442b` — Hantek FX2 samples converted to volts from vdiv.
- `REQ-FUNC-f058128c` — frames and frame limit on Hantek DSO and Hung-Chang.
- `REQ-FUNC-2c97620e` — Hung-Chang found on a bidirectional parallel port.
- `REQ-DATA-fbd1de0d` — MSO-19 combined analog and logic capture.
- `REQ-FUNC-c9738ab0` — sigrok-pico identified and its channels created.
- `REQ-REL-bba1e81e` — Pico configured with acknowledged commands.
- hantek-6xxx streaming limits, Pico software trigger (no req).

## Files

- `src/hardware/hantek-dso/api.c`, `protocol.c`, `protocol.h` — profiles,
  options, scan and firmware upload, frame state machine, commands, transfers.
- `src/hardware/hantek-6xxx/api.c`, `protocol.c`, `protocol.h` — profiles,
  scan and upload, streaming, control registers, rate and vdiv tables.
- `src/hardware/hung-chang-dso-2100/api.c`, `protocol.c`, `protocol.h` —
  parallel-port scan, options, mailbox state machine, subframe readout.
- `src/hardware/link-mso19/api.c`, `protocol.c`, `protocol.h` — serial scan,
  calibration, register writes, framing, receive.
- `src/hardware/raspberrypi-pico/api.c`, `protocol.c`, `protocol.h` — identify
  scan, command sequence, stream parsers, soft trigger.
