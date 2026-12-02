<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-la-usb-fx2

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `fx2lafw`, `dreamsourcelab-dslogic`, `saleae-logic16`,
  `saleae-logic-pro`, `greatfet`, `microchip-pickit2`, `lecroy-logicstudio`;
  USBee AX/DX/SX/ZX, Saleae Logic and clones, Cypress FX2 boards, sigrok FX2
  LA, DSLogic/DSCope, Logic16, Logic Pro 16, GreatFET One, PICkit2,
  LogicStudio16; `fx2lafw-*.fw`, `dreamsourcelab-*`, `saleae-*`,
  `lecroy-logicstudio16-*` firmware; renumeration after firmware upload.
- First entry point: `src/hardware/fx2lafw/api.c` `scan()`, then
  `fx2lafw_start_acquisition()` in `protocol.c`; the same shape repeats in each
  driver directory.
- Focused tests: none (`tests/driver_all.c` only initializes every driver).
- Look-alikes elsewhere: vendor-protocol USB analyzers ->
  `libsigrok-drivers-la-usb-vendor`; FTDI, serial and network analyzers ->
  `libsigrok-drivers-la-ftdi-serial-net`; first-party ATK DL16 ->
  `libsigrok-driver-atk-dl16`; `usb.c`/`ezusb.c` -> `libsigrok-transport-comm`;
  soft trigger -> `libsigrok-session-data`.

## Purpose and boundaries

Seven upstream USB logic-analyzer drivers, each turning one device family into
an `sr_dev_driver`: scan by USB id, optional FX2/FX3 firmware and FPGA
bitstream upload, configuration through `SR_CONF_*`, and streaming of logic
packets (plus one analog channel on the USBee AX). USB plumbing, firmware
lookup, the soft trigger and the `std_*` helpers belong to neighbouring
components.

## Public interface

- Shared pattern:
  - Registration through `SR_REGISTER_DEV_DRIVER`; each driver depends on
    libusb in `configure.ac`.
  - Scan walks the libusb device list and filters by the driver's VID:PID
    table; greatfet and microchip-pickit2 use a default `conn` VID.PID instead.
    An optional `conn` (bus.address or VID.PID) narrows the result.
  - Missing FX2 firmware is uploaded with `ezusb_upload_firmware`; the address
    becomes the 0xff sentinel and open waits up to 3000 ms for the device to
    reappear on the same port path (saleae-logic-pro has its own FX3 loader).
  - FPGA images load from the firmware resource directory through
    `sr_resource_*`, which logs the missing file name.
  - Acquisition uses libusb asynchronous bulk transfers pumped from a session
    USB source (pickit2 polls synchronously every 20 ms).

| Driver | Devices / USB ids | Firmware / bitstream | Channels | Sample rates | Notable options | Trigger |
|---|---|---|---|---|---|---|
| `fx2lafw` | USBee AX/DX/SX/ZX (08a9), Saleae Logic 0925:3881, Cypress 04b4:8613, USB-LPS 16d0:0498, sigrok FX2 LA 1d50:608c/608d, usb-c-grok 1d50:608f | `fx2lafw-<profile>.fw` | 8 or 16 logic; analog A0 on USBee AX | 20 kHz-48 MHz; 16-bit capture up to 12 MHz | limit samples and frames, capture ratio, probe names | software |
| `dreamsourcelab-dslogic` | 2a0e:0001/0002/0003/0020/0021 | FX2 firmware plus model and threshold FPGA images | 16 logic | 10 kHz-400 MHz | voltage threshold, external clock and edge, continuous, automatic RLE | hardware |
| `saleae-logic16` | 21a9:1001 (incl. clone) | `saleae-logic16-fx2.fw` plus 1.8/3.3 V FPGA bitstreams | 16 logic | 500 kHz-100 MHz; rate x channels up to 300 MHz | voltage threshold, capture ratio | software |
| `saleae-logic-pro` | 21a9:1006 | `saleae-logicpro16-fx3.fw` plus FPGA bitstream | 16 logic | 1, 2, 2.5, 10, 25, 50 MHz | continuous only | none |
| `greatfet` | 1d50:60e6 by default (`conn`, `sn=`) | resident | 16 logic (0-7 enabled) | 1-204 MHz (firmware rounds) | limit samples and time, bandwidth guard | none |
| `microchip-pickit2` | 04d8:0033 by default | resident | 3 logic | 5 kHz-1 MHz | up to 1024 samples, capture ratio index | hardware, one stage |
| `lecroy-logicstudio` | 05ff:a001 then 05ff:a002 | FX2 firmware plus 8/16-channel bitstreams | 16 logic | 1 kHz-500 MHz | capture ratio; fixed depth 20k/40k samples | hardware, up to two stages |

## Invariants

- After a firmware upload the device is re-found by physical port path, not by
  address; `SR_CONF_CONN` fails while the address is the 0xff sentinel
  (`src/hardware/fx2lafw/protocol.c:172-191`, `api.c:523-526`).
- A freed transfer is cleared from the transfer table, and the end packet plus
  source removal happen only when no transfer remains submitted
  (`src/hardware/fx2lafw/protocol.c:308-331`; same in dslogic and logic16).
- After an abort, transfer callbacks free their transfer without processing data.
- fx2lafw captures 16-bit samples when any channel above 7 or the analog
  channel is enabled and refuses rates above 12 MHz in that mode
  (`src/hardware/fx2lafw/protocol.c:92-96`, `564-568`).
- logic16 needs a rate dividing 100 or 160 MHz with divisor up to 256 and rate
  x channels up to 300 MHz (`src/hardware/saleae-logic16/protocol.c:574-598`).
- The session rejects a start without enabled channels and commits the
  configuration first; lecroy-logicstudio loads its bitstream and trigger in
  that commit (`src/hardware/lecroy-logicstudio/api.c:427-430`).
- pickit2 cannot be stopped by software while it waits for its trigger.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add an FX2 clone | `supported_fx2[]` in `src/hardware/fx2lafw/api.c` | bench scan and capture |
| Sample rate list | each driver's `samplerates[]` and divider code | bench capture of a known clock |
| Firmware or bitstream names | defines in each `api.c`/`protocol.h` | rename the file and expect the named error |
| Transfer sizing or timeouts | transfer setup in each `protocol.c` | long capture without overrun |
| Trigger | soft trigger in fx2lafw/logic16 receive paths; hardware setup in dslogic, lecroy, pickit2 | trigger marker position |

## Key behaviors

- `REQ-FUNC-215d9650` — devices identified by each driver's USB id table.
- `REQ-PLAT-db423054` — FX2 firmware uploaded; open waits for re-enumeration.
- `REQ-REL-96249e88` — a missing FPGA bitstream is reported by name.
- `REQ-FUNC-35373c2f` — sample rates restricted to the driver's table.
- `REQ-FUNC-d185d650` — the sample limit ends the acquisition.
- `REQ-DATA-94261253` — pre-trigger data, trigger packet, post-trigger data.
- `REQ-DATA-440cf7c6` — logic channel N is bit N of each sample.
- `REQ-DATA-ec98f9e7` — USBee AX analog channel in volts.
- `REQ-REL-422e2473` — disconnect or failing transfers end the acquisition.
- greatfet and saleae-logic-pro continuous streaming, dslogic RLE and
  external clock (no req).

## Files

- `src/hardware/fx2lafw/api.c`, `protocol.c`, `protocol.h` — profiles, scan and
  firmware upload, renumeration wait, commands, transfers, soft trigger, USBee AX analog.
- `src/hardware/dreamsourcelab-dslogic/api.c`, `protocol.c`, `protocol.h` —
  profiles, FPGA load, threshold and clock options, hardware trigger, de-interleave.
- `src/hardware/saleae-logic16/api.c`, `protocol.c`, `protocol.h` — scan,
  firmware upload, encrypted commands, bitstream, FPGA registers, conversion.
- `src/hardware/saleae-logic-pro/api.c`, `protocol.c`, `protocol.h` — FX3
  loader, authentication, bitstream, ADC init, conversion.
- `src/hardware/greatfet/api.c`, `protocol.c`, `protocol.h` — connection scan,
  limits, libgreat control requests, transfer pool, unpacking.
- `src/hardware/microchip-pickit2/api.c`, `protocol.c`, `protocol.h` — scan,
  trigger translation, 64-byte interrupt protocol, readout.
- `src/hardware/lecroy-logicstudio/api.c`, `protocol.c`, `protocol.h` — scan,
  firmware upload, registers, bitstream, hardware trigger, readout.
