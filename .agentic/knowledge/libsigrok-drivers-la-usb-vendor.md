<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-la-usb-vendor

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `kingst-la2016`, `hantek-4032l`, `sysclk-lwla`,
  `sysclk-sla5032`, `zeroplus-logic-cube`, `ikalogic-scanalogic2`; Kingst
  LA1010/LA1016/LA2016/LA5016/LA5032, Hantek 4032L, Sysclk LWLA1016/LWLA1034
  and SLA5032, ZEROPLUS LAP-C/Logian, IKALOGIC Scanalogic-2; vendor USB
  protocols, FPGA or MCU image upload, hardware RLE, Kingst PWM outputs.
- First entry point: the driver's `protocol.h` (USB ids, endpoints, device
  context), then `api.c` scan and config, then the receive path in
  `protocol.c` (`lwla1016.c`/`lwla1034.c` for sysclk-lwla; `analyzer.c` for
  zeroplus).
- Focused tests: none.
- Look-alikes elsewhere: FX2 sigrok-firmware analyzers ->
  `libsigrok-drivers-la-usb-fx2`; FTDI, serial and network analyzers ->
  `libsigrok-drivers-la-ftdi-serial-net`; the first-party ATK DL16, which
  copies the Kingst PWM channel-group pattern -> `libsigrok-driver-atk-dl16`.

## Purpose and boundaries

Six upstream libusb logic-analyzer drivers speaking vendor protocols (vendor
control requests, HID feature reports or bulk command streams). kingst-la2016,
sysclk-lwla and sysclk-sla5032 load MCU or FPGA images from the firmware
resource directory; the others use resident firmware. kingst-la2016 also
exposes two PWM generator outputs.

## Public interface

- Shared pattern: scan filters the libusb device list by USB id (`conn`
  bus.address honoured except by zeroplus and scanalogic2); open claims
  interface 0 and loads images where needed; acquisition is driven by a
  session USB or timer source, except zeroplus, which reads synchronously
  inside acquisition start; triggers come from the session trigger; bit n of a
  sample is channel n.

| Driver | Devices / USB ids | Firmware / bitstream | Channels | Rates / depth | Notable options | Trigger |
|---|---|---|---|---|---|---|
| `kingst-la2016` | 77A1:01A2, model from EEPROM | `kingst-la-<pid>.fw`, `kingst-<model>-fpga.bitstream` | 16 or 32 logic; PWM1/PWM2 | 20 kHz to model maximum; up to 10e9 samples | threshold presets, continuous, capture ratio, PWM enable/frequency/duty | hardware (buffered mode) |
| `hantek-4032l` | 04B5:4032 | resident (FPGA version read) | 32 logic in groups A and B | 1 kHz-400 MHz; 2 k-64 M samples | per-group threshold, external clock, capture ratio | hardware |
| `sysclk-lwla` | 2961:6688 (1016), 2961:6689 (1034) | `sysclk-lwla1016-100[-ts].rbf`, `sysclk-lwla1034-{off,int,extpos,extneg}.rbf` | 16 or 34 logic | 100 Hz-100/125 MHz range | RLE (1016), external clock and trigger input (1034) | hardware, no pre-trigger |
| `sysclk-sla5032` | 2961:66B0 | `sysclk-sla5032.bit` | 32 logic | 2 kHz-500 MHz list; 512-64 M samples | capture ratio steps | hardware masks plus soft trigger |
| `zeroplus-logic-cube` | 13 models, vendor 0C12 | resident | 16 or 32 logic | 100 Hz-100/200 MHz; 32 k-2 M samples | threshold, external clock, capture ratio | hardware |
| `ikalogic-scanalogic2` | 20A0:4123 | resident | 4 logic | 1.25 kHz-20 MHz list; up to 262120 samples | capture ratio with trigger | hardware, edges only |

## Invariants

- A device is created only after a USB id match; kingst-la2016 also needs a
  recognized EEPROM magic and scanalogic2 a successful info query.
- Images are opened with `sr_resource_open(..., SR_RESOURCE_FIRMWARE, ...)`,
  which logs a missing file; LWLA images are capped at 256 KiB and SLA5032
  images need the Xilinx sync word.
- Only one trigger stage is accepted, except zeroplus, which merges stages.
- Sample unit size: 2 or 4 bytes for kingst, 4 for hantek, sla5032 and
  zeroplus, (channels + 7) / 8 for lwla, 1 for scanalogic2.
- The session commits the configuration before every start; LWLA and SLA5032
  derive their trigger masks in that commit.
- Kingst PWM generators are disabled while their parameters change and are
  re-sent on open (`src/hardware/kingst-la2016/protocol.c:523-553`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| USB id or model | model tables in each `api.c`/`protocol.h` | bench scan |
| Firmware or bitstream names | kingst `protocol.c`, `sysclk-lwla/lwla.c`, sla5032 `protocol.c` | rename file, expect error; restore and capture |
| Sample rate or depth tables | each `api.c`; divider or PLL code in `protocol.c` | measure a known clock |
| Trigger encoding | kingst `set_trigger_config`, lwla/sla5032 `prepare_trigger_masks`, zeroplus `analyzer_add_triggers`, scanalogic2 `sl2_convert_trigger` | edge and level triggers on a square |
| Decoding or RLE | kingst `send_chunk`/`stream_data`, lwla `read_response*`, sla5032 `la_prepare_data`, scanalogic2 `process_sample_data` | binary counter on all channels |
| Kingst PWM or threshold | `set_pwm_config`, `set_threshold_voltage` | scope on PWM pins |

## Key behaviors

- `REQ-FUNC-dc001386` — devices identified by USB id (Kingst model from EEPROM).
- `REQ-FUNC-e20ca167` — firmware and bitstreams loaded from resource files.
- `REQ-FUNC-d73321c6` — only published sample rates accepted.
- `REQ-FUNC-6064693b` — sample and time limits end the acquisition.
- `REQ-FUNC-9dffd52c` — hardware trigger programmed with the capture ratio.
- `REQ-DATA-95ccc0a0` — device data decoded into logic samples in channel order.
- `REQ-FUNC-d5ad03ad` — Kingst PWM generators from frequency and duty.
- `REQ-REL-e62e958a` — a stopped acquisition ends with one end packet.
- Kingst streaming, external clocks, threshold presets (no req).

## Files

- `src/hardware/kingst-la2016/api.c`, `protocol.c`, `protocol.h` — scan with
  firmware renumeration, PWM and threshold config, FPGA upload, transfers, RLE
  and stream decoding.
- `src/hardware/hantek-4032l/api.c`, `protocol.c`, `protocol.h` — scan, rate
  tables, thresholds, external clock, trigger packing, command/status state
  machine, data transfers.
- `src/hardware/sysclk-lwla/api.c`, `lwla.c`, `lwla.h`, `lwla1016.c`,
  `lwla1034.c`, `protocol.c`, `protocol.h` — scan, bitstream load, register
  helpers, per-model setup and decoding, asynchronous USB state machine.
- `src/hardware/sysclk-sla5032/api.c`, `protocol.c`, `protocol.h` — scan,
  config, trigger masks, PLL table, bitstream upload, RLE download, soft trigger.
- `src/hardware/zeroplus-logic-cube/analyzer.c`, `analyzer.h`, `api.c`,
  `gl_usb.c`, `gl_usb.h`, `protocol.c`, `protocol.h` — register map, model
  table, synchronous acquisition, vendor control access, threshold and
  trigger helpers.
- `src/hardware/ikalogic-scanalogic2/api.c`, `protocol.c`, `protocol.h` — rate
  table, scan, HID transfer state machine, bit-plane decoding, trigger math.
