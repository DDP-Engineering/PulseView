<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-drivers-la-ftdi-serial-net

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: driver ids `asix-sigma`, `chronovu-la`, `ftdi-la`,
  `ikalogic-scanaplus`, `p-ols` (directory `pipistrello-ols`), `ols`
  (directory `openbench-logic-sniffer`), `beaglelogic`, `ipdbg-la`,
  `asix-omega-rtm-cli`; libftdi, SUMP protocol, `/dev/beaglelogic`,
  `tcp/<host>/<port>`, `OMEGARTMCLI`, `asix-sigma-*.fw`.
- First entry point: the driver's `api.c` (options, scan, acquisition start),
  then `protocol.c`.
- Focused tests: none.
- Look-alikes elsewhere: USB analyzers -> `libsigrok-drivers-la-usb-fx2` and
  `libsigrok-drivers-la-usb-vendor`; serial and TCP helpers ->
  `libsigrok-transport-comm`; Asix `.stf` file import ->
  `libsigrok-input-formats`; the `ols` file output (unrelated to the `ols`
  driver) -> `libsigrok-output-transform`.

## Purpose and boundaries

Upstream logic-analyzer drivers whose transport is libftdi, a serial port, a
local character device with mmap, a TCP socket, or a spawned vendor process.
asix-sigma, chronovu-la, the SUMP drivers and ipdbg-la use hardware triggers;
beaglelogic uses the software trigger. Omega devices are reached only through
the vendor CLI; asix-sigma skips them.

## Public interface

- FTDI (libftdi1 >= 1.0): scan checks USB ids plus product string or serial;
  open uses libftdi by VID:PID plus description or serial; buffers are flushed
  with `PURGE_FTDI_BOTH`; polling uses a timer source.
- Serial SUMP (`ols`): `conn` required, `serialcomm` default `115200/8n1`;
  `p-ols` speaks the same command set over FTDI interface B. Both send RESET
  five times and ID, expect `1SLO` or `1ALS`, parse tagged METADATA, then
  program divider, flags, read/delay counts and up to four trigger stages.
- BeagleLogic: without `conn`, `/dev/beaglelogic` with ioctl and mmap; with
  `conn` `tcp/<host>/<port>`, a text command protocol acknowledged by `ok`.
- IPDBG: `conn` `tcp/<host>/<port>` to a JTAG hub server; one-byte opcodes,
  identification `IDBG`, reported data and address widths, escaped payloads.
- `asix-omega-rtm-cli`: runs `$OMEGARTMCLI` or `omegartmcli` from PATH through
  GLib spawn with an argument vector and no shell; scan runs `-version`,
  acquisition runs `-bin [-serial <SN>]` and decodes its stdout.

| Driver | Devices / connection | Firmware | Channels | Rates / depth | Trigger |
|---|---|---|---|---|---|
| `asix-sigma` | SIGMA/SIGMA2, USB A600:A000 | `asix-sigma-50/100/200.fw` | up to 16 (16/8/4 at 50/100/200 MHz) | 200 kHz-50 MHz as 50 MHz/n, or 100/200 MHz | hardware |
| `chronovu-la` | LA8/LA16, FTDI 0403 + product string | none | 8 or 16 | 100 or 200 MHz divided by 1..255; always 8 MiB | hardware |
| `ftdi-la` | FT2232H, FT4232H, FT232R, FT232H, TUMPA | none | 8 | 3600 Hz-10 MHz, streaming | none |
| `ikalogic-scanaplus` | 0403:6014 `SCANAPLUS` | none | 9 | fixed 100 MHz, streaming RLE | none |
| `p-ols` | Pipistrello LX45, FTDI 0403:6010 | none | from metadata | 10 Hz-200 MHz divider | hardware SUMP |
| `ols` | OLS/SUMP boards over serial | none | from metadata, up to 32 | 10 Hz to reported maximum | hardware SUMP |
| `beaglelogic` | `/dev/beaglelogic` or TCP server | kernel module / server | 8 or 14 | 10 Hz-100 MHz | software |
| `ipdbg-la` | IPDBG JTAG hub over TCP | user FPGA design | reported data width | depth 2^address width | hardware |
| `asix-omega-rtm-cli` | ASIX OMEGA via vendor tool | vendor tool | up to 16 | fixed 200 MHz, streaming | none |

## Invariants

- `PURGE_FTDI_BOTH` maps to `ftdi_tcioflush` when configure finds it, else to
  `ftdi_usb_purge_buffers` (`src/libsigrok-internal.h:1107-1119`).
- asix-sigma uploads a bitstream only when the needed image differs from the
  loaded one, and accepts the FPGA only after its identification and scratch
  read-back (`src/hardware/asix-sigma/protocol.c:733-744`, `840-844`).
- chronovu-la always captures the full 8 MiB memory.
- ikalogic-scanaplus discards the first 64 KiB of every acquisition.
- SUMP: divider = 100 MHz / rate - 1, above 100 MHz demux with
  200 MHz / rate - 1; samples arrive last-first and are stored reversed;
  ols crops samples to the unit size derived from the reported channel count.
- beaglelogic uses a 2-byte unit when any channel above 7 is enabled.
- ipdbg-la sends multi-byte values most significant byte first and escapes
  0x55 and 0xEE payload bytes with 0x55.
- asix-omega-rtm-cli decodes little-endian {stamp, sample1, sample2} chunks
  and closes the child's pipes on stop, relying on the tool to exit.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| USB ids or device detection (FTDI) | `scan` in each FTDI `api.c`; chip table in `ftdi-la/api.c` | bench scan |
| Sigma firmware, rates, channels | `src/hardware/asix-sigma/protocol.c` | bench capture per firmware |
| SUMP commands, metadata, divider | `ols` and `p-ols` `protocol.c` (shared logic, copied) | bench identification and metadata log |
| BeagleLogic local or TCP | `beaglelogic/api.c`, `beaglelogic_native.c`, `beaglelogic_tcp.c` | BeagleBone capture in both modes |
| IPDBG wire protocol | `ipdbg-la/protocol.c` | IPDBG hub with an FPGA design |
| Omega CLI spawn or stream | `asix-omega-rtm-cli/api.c`, `protocol.c` | vendor tool with an OMEGA |

## Key behaviors

- `REQ-FUNC-8fbc6cae` — FTDI analyzers identified by USB identity.
- `REQ-FUNC-26e178c5` — Asix Sigma bitstream loaded for the selected rate.
- `REQ-FUNC-df3bacf5` — SUMP probing, divider and trigger stages.
- `REQ-FUNC-650e49d4` — BeagleLogic local or TCP transport from the connection.
- `REQ-FUNC-ad2b0cf4` — IPDBG capture over TCP.
- `REQ-SEC-9d9888b4` — Omega RTM CLI run without a shell; stream decoded.
- `REQ-FUNC-c32b7521` — sample rates restricted to the hardware set.
- `REQ-FUNC-91190638` — configured limits end the acquisition.
- ChronoVu full-memory capture and ScanaPLUS 64 KiB discard (no req).

## Files

- `src/hardware/asix-sigma/api.c`, `protocol.c`, `protocol.h` — scan, config,
  trigger and clock setup, FTDI I/O, bitstream upload, DRAM download, RLE.
- `src/hardware/chronovu-la/api.c`, `protocol.c`, `protocol.h` — scan by
  product string, divider, trigger, block read and de-mangling.
- `src/hardware/ftdi-la/api.c`, `protocol.c`, `protocol.h` — chip table,
  bitbang open, baud rate, streaming receive.
- `src/hardware/ikalogic-scanaplus/api.c`, `protocol.c`, `protocol.h` —
  sync-FIFO open, device id from EEPROM, RLE decoding.
- `src/hardware/pipistrello-ols/api.c`, `protocol.c`, `protocol.h` — SUMP over
  FTDI interface B.
- `src/hardware/openbench-logic-sniffer/api.c`, `protocol.c`, `protocol.h` —
  SUMP over serial, metadata, quirks, receive.
- `src/hardware/beaglelogic/api.c`, `beaglelogic.h`, `beaglelogic_native.c`,
  `beaglelogic_tcp.c`, `protocol.c`, `protocol.h` — local and TCP transports,
  soft trigger, receive callbacks.
- `src/hardware/ipdbg-la/api.c`, `protocol.c`, `protocol.h` — connection
  parsing, TCP I/O, escaping, trigger and delay commands.
- `src/hardware/asix-omega-rtm-cli/api.c`, `protocol.c`, `protocol.h` —
  executable probe, process spawn and close, stream decoding.
