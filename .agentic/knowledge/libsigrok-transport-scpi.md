<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-transport-scpi

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: SCPI, `*IDN?`, `*OPC?`, SCPI over TCP/USBTMC/VXI-11/VISA/GPIB/serial,
  connection strings `tcp-raw/`, `tcp-rigol/`, `usbtmc/`, `vxi/`, `visa/`,
  `libgpib/`, IEEE 488.2 block data, SCPI command tables, read timeouts.
- Public names (all `SR_PRIV`, declared in `src/scpi.h`): `sr_scpi_scan`,
  `sr_scpi_open/close/free`, `sr_scpi_send`, `sr_scpi_read_*`,
  `sr_scpi_get_string/bool/int/float/double/floatv/uint8v/data/block/opc/hw_id`,
  `sr_scpi_cmd`, `sr_scpi_cmd_resp`, `sr_scpi_cmd_get`, `sr_scpi_connection_id`,
  `sr_vendor_alias`.
- First entry point: `src/scpi/scpi.c`.
- Focused tests: none (`tests/` has no SCPI reference).
- Look-alikes elsewhere: socket, serial-port and USB primitives ->
  `libsigrok-transport-comm`; instrument semantics -> `libsigrok-drivers-scope-scpi`
  and `libsigrok-drivers-scpi-instruments`; backend list in build info ->
  `libsigrok-core-api` (`sr_buildinfo_scpi_backends_get`).

## Purpose and boundaries

Gives SCPI instrument drivers one transport-neutral API for text commands and
text, numeric and binary responses, over seven backends: raw TCP, Rigol TCP,
USBTMC over libusb, VXI-11 over Sun RPC, VISA, linux-gpib and serial. It owns
connection-string dispatch, `*IDN?` parsing, command-table lookup and IEEE
488.2 definite-length block reads; sockets, serial ports and USB enumeration
come from `libsigrok-transport-comm`.

## Public interface

- Discovery: `sr_scpi_scan(drvc, options, probe_device)` takes `conn` and
  `serialcomm`, runs each transport's scan when no conn or a bare prefix is
  given, opens, probes and closes each resource, and finally probes the conn
  string directly (`src/scpi/scpi.c:314-364`).
- Instances: the first transport whose prefix starts the resource wins;
  parameters come from splitting the resource on `/`; the read timeout
  defaults to 1 s (`src/scpi/scpi.c:366-394`).

| Prefix | Form | Backend |
|---|---|---|
| `tcp-raw` | `tcp-raw/<host>/<port>` | `src/scpi/scpi_tcp.c` |
| `tcp-rigol` | `tcp-rigol/<host>/<port>` (4-byte length per chunk) | `src/scpi/scpi_tcp.c` |
| `usbtmc` | `usbtmc/<usb conn>`; scan yields `usbtmc/<bus>.<addr>` | `src/scpi/scpi_usbtmc_libusb.c` |
| `vxi` | `vxi/<host>[/<instr>]` | `src/scpi/scpi_vxi.c` |
| `visa` | `visa/<VISA resource>` | `src/scpi/scpi_visa.c` |
| `libgpib` | `libgpib/<ibfind name>` | `src/scpi/scpi_libgpib.c` |
| (none) | any other string is a serial port, optional serialcomm | `src/scpi/scpi_serial.c` |

- Raw I/O: `sr_scpi_send(fmt, ...)` formats locale-independently and appends a
  newline if missing; `sr_scpi_read_begin/data/complete`, `sr_scpi_write_data`.
- Typed queries (command may be NULL to only read): string (one trailing LF
  then CR removed), bool (`1/0`, `y/n`, `t/f`, `yes/no`, `true/false`,
  `on/off`), int (via `sr_parse_rational`, must be integral), float/double
  (`g_ascii_strtod`), comma-separated float and uint8 vectors, raw data,
  IEEE 488.2 blocks, `*OPC?` polling, `*IDN?` identity.
- Command tables: `struct scpi_command { int command; const char *string; }`
  terminated by a NULL string; ids in `src/scpi.h:31-66`; `sr_scpi_cmd_get`,
  `sr_scpi_cmd`, `sr_scpi_cmd_resp` (bool, double or string GVariant).
- Constants: `SCPI_READ_RETRIES` 100 and `SCPI_READ_RETRY_TIMEOUT_US` 10 ms
  for `*OPC?`; USBTMC transfer buffer 2048 bytes, libusb timeout 1000 ms; VXI
  io/lock timeout 2000 ms.

## Invariants

- Transport order is fixed; serial comes last because its empty prefix matches
  every resource (`src/scpi/scpi.c:89-107`).
- Only compiled-in transports are dispatchable; the `#ifdef` gates match
  `Makefile.am` conditionals and `sr_buildinfo_scpi_backends_get`.
- Transport private state is allocated by the SCPI core and freed by
  `sr_scpi_free` (`src/scpi/scpi.c:380`, `604-607`).
- Every outgoing command ends with a newline (`src/scpi/scpi.c:159-162`).
- Public locked wrappers serialize on the instance's `scpi_mutex`; unlocked
  internal helpers run inside the lock.
- `sr_scpi_get_hw_id` returns four non-NULL, whitespace-stripped strings on
  success (`src/scpi/scpi.c:1180-1195`).
- USBTMC tags are never 0 and advance per bulk-OUT message; bulk-OUT messages
  are padded to 4 bytes.
- `vxi.h`, `vxi_clnt.c` and `vxi_xdr.c` are rpcgen output of `vxi.x` with hand
  edits (`#undef _POSIX_C_SOURCE`, `#include <config.h>`,
  `SR_XDRPROC_CALLBACK`); the build does not regenerate them, and `vxi.x` is
  not listed in `Makefile.am`.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New transport | new `src/scpi/scpi_<x>.c`, transport list in `src/scpi/scpi.c`, `src/scpi.h`, `Makefile.am`, `configure.ac`, `src/backend.c` | build; serial stays last; no unit test |
| Response parsing | typed getters in `src/scpi/scpi.c` | SCPI drivers in `src/hardware/*` (no unit test) |
| Block reads | `sr_scpi_get_block` | hameg-hmo, lecroy-xstream, rigol-ds waveform reads |
| Command-table ids | `src/scpi.h:31-66` | SCPI driver tables |
| USBTMC framing or quirk lists | `src/scpi/scpi_usbtmc_libusb.c` | USB capture against an instrument |
| VXI-11 protocol | `src/scpi/vxi.x`, then regenerate and re-apply hand edits | VXI-11 instrument or simulator |
| RPC/VISA/GPIB detection | `configure.ac` checks | build-info backend list |

## Key behaviors

- `REQ-FUNC-41d1ed29` — transport selected from the connection string prefix.
- `REQ-DATA-32f418f0` — `*IDN?` parsed into vendor, model, serial, firmware.
- `REQ-DATA-c9ce663b` — locale-independent scalar response parsing.
- `REQ-DATA-69ffa822` — IEEE 488.2 definite-length block reads.
- `REQ-FUNC-61cde776` — table commands with cached channel selection.
- `REQ-REL-af545e19` — bounded `*OPC?` polling.
- `REQ-REL-51c97fb0` — read timeout after inactivity.
- `REQ-PLAT-3842755a` — USBTMC message framing and tag matching.
- `REQ-PLAT-0493b64a` — VXI-11 link open and close.
- `REQ-FUNC-cdd3c453` — serial line termination detection.
- Float/uint8 vector parsing, `sr_vendor_alias`, GPIB serial poll (no req).

## Files

- `src/scpi.h` — SCPI API, transport vtable `struct sr_scpi_dev_inst`, command ids.
- `src/scpi/scpi.c` — dispatch, locking, typed queries, IDN, blocks, command tables.
- `src/scpi/scpi_tcp.c` — `tcp-raw` and `tcp-rigol` transports.
- `src/scpi/scpi_serial.c` — serial transport and known USB-serial defaults.
- `src/scpi/scpi_usbtmc_libusb.c` — USBTMC/USB488 over libusb.
- `src/scpi/scpi_vxi.c` — VXI-11 client transport.
- `src/scpi/scpi_visa.c` — VISA transport (librevisa).
- `src/scpi/scpi_libgpib.c` — linux-gpib transport.
- `src/scpi/vxi.x` — rpcgen IDL of the VXI-11 core channel.
- `src/scpi/vxi.h`, `src/scpi/vxi_clnt.c`, `src/scpi/vxi_xdr.c` — generated
  RPC header, client stubs and XDR routines (checked in, hand-edited).
