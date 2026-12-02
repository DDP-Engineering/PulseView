<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-transport-comm

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: `conn=` values such as `/dev/ttyUSB0`, `COM3`, `hid/ch9325/...`,
  `bt/rfcomm/...`, `tcp-raw/host/port`, `1a86.e008`, `2.14`; `serialcomm=`
  strings such as `9600/8n1/rts=1/dtr=0`; UART over HID, BLE notify, RFCOMM,
  Modbus RTU, FX2 firmware upload, libusb event source, serial port listing.
- Public names: `sr_serial_list`, `sr_serial_free` (`SR_API`); private
  `serial_*`, `sr_ser_*`, `ser_lib_funcs_*`, `ser_hid_*`, `sr_bt_*`, `sr_tcp_*`,
  `sr_usb_split_conn/find/open/close`, `usb_source_add/remove`,
  `usb_get_port_path`, `usb_match_manuf_prod`, `ezusb_*`, `sr_modbus_*`.
- First entry points: `serial_open` (`src/serial.c:82`), `sr_usb_find`
  (`src/usb.c:393`), `sr_modbus_scan` (`src/modbus/modbus.c:75`).
- Focused tests: none in `tests/`; verification uses real hardware, loopback
  ports or stubbed backends.
- Look-alikes elsewhere: SCPI over serial, TCP or USBTMC ->
  `libsigrok-transport-scpi`; `std_serial_dev_open/close` and the
  `sr_serial_list` fallback stubs -> `libsigrok-core-api`
  (`src/std.c`, `src/fallback.c`); device-instance allocation in `src/device.c`
  -> `libsigrok-core-api`; `sr_crc16` -> `libsigrok-session-data`.

## Purpose and boundaries

Gives drivers byte-stream "serial" ports over libserialport, UART-over-HID
chips, Bluetooth (RFCOMM and BLE notify) and raw TCP, plus libusb helpers
(device lookup, open, GLib event source, port path), Cypress EZ-USB firmware
upload, and a Modbus RTU client on top of the serial layer. Driver protocols,
SCPI framing and session internals live elsewhere.

## Public interface

- Serial lifecycle: `serial_open(serial, SERIAL_RDWR|SERIAL_RDONLY)` selects a
  backend, opens it, applies `serial->serialcomm` and flushes;
  `serial_close`, `serial_flush`, `serial_drain`.
- Serial I/O: `serial_write_blocking/nonblocking`, `serial_read_blocking/
  nonblocking` (byte count or `SR_ERR*`; timeout 0 means none),
  `serial_has_receive_data`, `serial_set_read_chunk_cb`, `serial_readline`,
  `serial_stream_detect`, `serial_timeout(port, n)`.
- Parameters: `serial_set_params`, `serial_set_handshake` (-1 leaves a line
  unchanged), `serial_set_paramstr`. Syntax
  `<baud>[/<5-8><n|e|o><1|2>]{/rts=0|1|/dtr=0|1|/flow=0|1|2}`; defaults 8 data
  bits, no parity, 1 stop bit, no flow control, RTS/DTR unchanged.
- Event sources: `serial_source_add/remove`.
- Discovery: `sr_serial_list(driver)` (libserialport, then HID, then a BT/BLE
  scan), `sr_serial_free`, `sr_serial_find_usb(vid, pid)`,
  `sr_serial_extract_options`.
- Backends: each fills `struct ser_lib_functions`
  (`src/libsigrok-internal.h:2095`); the port-name prefix selects HID (`hid`),
  Bluetooth (`bt`), raw TCP (`tcp-raw/`) or libserialport (anything else).
- HID: `hid[/<chip>][/usb=<bus.dev.if>|/raw=<path>|/iokit=<path>|/sn=<serno>]`.

| Chip | Device | VID:PID | Bytes per report |
|---|---|---|---|
| `bu86x` | Brymen BU-86X | 0820:0001 | 8 |
| `ch9325` | WCH CH9325 / Hoitek HE2325U | 1a86:e008, 04fa:2490 | 7 |
| `cp2110` | SiLabs CP2110 | 10c4:ea80 | 63 |
| `victor` | Victor DMM cable (descrambles 14-byte packets, read-only) | 1244:d237 | 14 |

- Bluetooth: `bt/<rfcomm|ble122|nrf51|cc254x|ac6328|dialog|notify>/<MAC>`
  with optional `channel=`, `handle_rx=`, `handle_tx=`, `handle_cccd=`,
  `value_cccd=`, `mtu=`; implemented over BlueZ in `src/bt/bt_bluez.c`.
- TCP: `sr_tcp_dev_inst_new/free`, `sr_tcp_connect/disconnect`,
  `sr_tcp_write_bytes`, `sr_tcp_read_bytes`, `sr_tcp_source_add/remove`,
  `sr_tcp_get_port_path`, `sr_fd_is_readable`.
- USB: `sr_usb_split_conn`, `sr_usb_find(ctx, "vvvv.pppp"|"bus.addr")`,
  `sr_usb_open/close`, `usb_source_add/remove` (GLib source keyed by the
  libusb context), `usb_get_port_path` (`usb/<bus>-<port>[.<port>]`),
  `usb_match_manuf_prod`.
- EZ-USB: `ezusb_upload_firmware(ctx, dev, cfg, name)`, `ezusb_reset`,
  `ezusb_install_firmware` (binary image from `sr_resource_load`, at most
  64 KiB, 4 KiB chunks).
- Modbus: `sr_modbus_scan` (conn, serialcomm, modbusaddr default 1),
  `sr_modbus_open/close/free`, `sr_modbus_request/reply/request_reply`,
  `sr_modbus_read_coils` (0x01), `sr_modbus_read_holding_registers` (0x03),
  `sr_modbus_write_coil` (0x05), `sr_modbus_write_multiple_registers` (0x10);
  RTU frame `[slave][PDU][CRC16]`.

## Invariants

- Backend selection order is HID, Bluetooth, raw TCP, then libserialport; a
  backend that is not compiled in yields `SR_ERR_NA` (`src/serial.c:98-107`).
- Open runs transport open, then serialcomm, then flush
  (`src/serial.c:121-142`).
- `serial_set_paramstr` rejects a missing speed, trailing text not starting
  with `/`, and invalid rts/dtr/flow values with `SR_ERR_ARG` before calling
  `set_params` (`src/serial.c:624`, `663-717`).
- The last applied parameters are cached only after `set_params` succeeds and
  feed `serial_timeout` and the HID/BT data-bit masking.
- A registered chunk callback receives incoming data instead of the receive
  buffer (`src/serial.c:327-330`).
- `serial_readline` stops on CR or LF, strips it and always NUL-terminates;
  `serial_stream_detect` needs a buffer of at least twice the packet size and
  advances one byte past invalid data (`src/serial.c:758-786`, `833-927`).
- `serial_timeout` is 10 ms plus the transfer time of n bytes, or 1000 ms when
  the frame format is unknown.
- HID and Bluetooth sources are periodic timers registered with fd -1.
- USB connection strings are tried as `vvvv.pppp` (four hex digits each) first,
  then as decimal `bus.addr` with bus up to 255 and address up to 127
  (`src/usb.c:31-32`, `331-379`).
- Firmware images are capped at 64 KiB and uploaded in 4 KiB chunks with the
  offset as wValue, between CPUCS reset assert and release (`src/ezusb.c`).
- Modbus RTU sends slave address, PDU and a CRC16 seeded with 0xFFFF, and
  accepts a reply only with matching slave address and CRC; the RTU backend
  has an empty prefix and must stay last (`src/modbus/modbus_serial_rtu.c`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New serial transport or prefix | `serial_open` dispatch in `src/serial.c`; `struct ser_lib_functions`; `Makefile.am` | build with the backend disabled and enabled; open a port with the new prefix |
| serialcomm syntax or defaults | `serial_set_paramstr` in `src/serial.c` | parse table with a stubbed `set_params` (no unit test) |
| New UART-over-HID chip | new `src/serial_hid_<chip>.c`, chip table in `src/serial_hid.c`, enum in `src/libsigrok-internal.h` | port listing shows `hid/<chip>/...`; loopback |
| Bluetooth types or defaults | `src/serial_bt.c` conn parsing and type table | parse specs; connect a real device |
| BLE/RFCOMM socket behaviour | `src/bt/bt_bluez.c` | Linux with BlueZ and hardware |
| Raw TCP or socket helpers | `src/serial_tcpraw.c`, `src/tcp.c` | local echo server; MinGW build |
| USB conn syntax or matching | `sr_usb_split_conn`, `sr_usb_find` | conn string table; attached devices |
| USB event loop | `usb_source_*` in `src/usb.c` | acquisition with fx2lafw |
| FX2 firmware upload | `src/ezusb.c` | scan with an unprogrammed FX2 device |
| Modbus framing | `src/modbus/*.c` | rdtech-dps or maynuo-m97 against hardware or a simulator |

## Key behaviors

- `REQ-FUNC-d1fc0abd` — the port-name prefix selects the serial backend.
- `REQ-FUNC-70cc47c7` — serialcomm strings configure the port.
- `REQ-REL-3c97d1c1` — malformed serialcomm strings are rejected first.
- `REQ-FUNC-5e154025` — `serial_readline` returns one stripped line.
- `REQ-FUNC-574cd868` — `serial_stream_detect` finds a valid packet.
- `REQ-FUNC-20ea9f4a` — UART-over-HID chips resolved by name or VID:PID.
- `REQ-FUNC-cfdfde3e` — Bluetooth specs parsed with per-type defaults.
- `REQ-FUNC-7f5d7011` — raw TCP connections from `tcp-raw/<host>/<port>`.
- `REQ-DATA-96fded0e` — USB devices found by VID.PID or bus.address.
- `REQ-PLAT-2ba4bd26` — EZ-USB firmware upload with the CPU held in reset.
- `REQ-DATA-8216f23e` — Modbus RTU framing with CRC and reply validation.
- Parity mapping of serialcomm, blocking-read timeouts, port listing, TCP
  helpers and USB port paths (no req).

## Files

- `src/serial.c` — common serial API, backend dispatch, serialcomm parsing,
  readline, stream detection, port listing.
- `src/serial_libsp.c` — libserialport backend.
- `src/serial_hid.c` — HID backend: hidapi wrapper, conn parsing, chip search, listing.
- `src/serial_hid.h` — HID prefixes, chunk size, report helper declarations.
- `src/serial_hid_bu86x.c` — Brymen BU-86X chip support.
- `src/serial_hid_ch9325.c` — WCH CH9325 / Hoitek HE2325U chip support.
- `src/serial_hid_cp2110.c` — SiLabs CP2110 chip support.
- `src/serial_hid_victor.c` — Victor DMM cable descrambler.
- `src/serial_bt.c` — Bluetooth/BLE serial backend, conn parsing, scan listing.
- `src/bt/bt_bluez.c` — BlueZ implementation of the `sr_bt_*` API.
- `src/serial_tcpraw.c` — raw TCP serial backend.
- `src/tcp.c` — TCP socket helpers.
- `src/usb.c` — libusb lookup, open/close, GLib event source, port path.
- `src/ezusb.c` — Cypress EZ-USB/FX2 firmware upload.
- `src/modbus/modbus.c` — Modbus client API and function helpers.
- `src/modbus/modbus_serial_rtu.c` — Modbus RTU over the serial layer.
