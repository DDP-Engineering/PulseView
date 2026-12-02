<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-input-formats

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: importing Saleae Logic 1/2 binary exports, Intronix LogicPort
  `.lpf` projects, Asix Sigma Test Files (`.stf`), Tektronix ISF waveforms,
  Lauterbach TRACE32 `.ad` files, or generating waveforms from protocol values
  (`protocoldata`, UART/SPI/I2C).
- Module ids: `protocoldata`, `saleae`, `logicport`, `stf`, `isf`, `trace32_ad`.
- First entry point: the module's `format_match` and `receive` in
  `src/input/<module>.c`.
- Focused tests: none exercise these modules (`tests/input_all.c` checks only
  that the module list exists).
- Look-alikes elsewhere: framework, detection ranking, option merging, CSV/VCD/
  WAV -> `libsigrok-input-core`; LZO decompression internals ->
  `libsigrok-vendored-minilzo`; packet semantics -> `libsigrok-session-data`.

## Purpose and boundaries

Six vendor-tool and synthetic file-format importers. Each turns a byte stream
into datafeed packets (header, samplerate meta, logic or analog data, optional
trigger, end) on a device instance it creates, through the input-core module
contract (`format_match`, `init`, `receive`, `end`, `reset`, `cleanup`). They
own no session, output or decoder logic.

## Public interface

Detection: a lower confidence value wins (`src/input/input.c:426-429`).

| Module | Extension | Detection | Options (default) | Emits |
|---|---|---|---|---|
| `protocoldata` | `sr-protocol`, `protocol`, `bin` | first line `# -- sigrok protocol data values file --`, confidence 1 | `samplerate`, `bitrate` (0 = protocol default), `protocol` (uart), `frameformat`, `textinput` (from-file) | logic, unit size 1 |
| `saleae` | `bin` | `<SALEAE>` magic with version 0 and type 0/1, confidence 1; `.bin` name alone 50 | `format` auto-detect, `changed` FALSE, `wordsize` 8, `logic_channels` 0, `samplerate` 0 | logic or analog volts |
| `logicport` | `lpf` | LogicPort version banner line, confidence 1 | none | logic, unit size ceil(wires/8) |
| `stf` | `stf` | `.stf` name 100, `Sigma Test File` / `Omega Test File` magic 10; needs a file name | `samplerate` (0 = from header) | logic through a feed queue, trigger |
| `isf` | `isf` | `NR_PT` in the header, confidence 50 | none | one analog channel |
| `trace32_ad` | `ad` | `trace32 power integrator data` or `trace32 iprobe data` banner, confidence 10 | `podA` TRUE, `podB`..`podO` FALSE, `samplerate` 200 (MHz) | logic, trigger |

- `protocoldata` takes values from user options, then the file's header
  section, then protocol defaults: uart 1 MHz / 115200 bit/s / `8n1` on `rxtx`;
  spi 10 MHz / 1 MHz on `sck`, `miso`, `mosi`, `cs`; i2c 10 MHz / 400 kHz on
  `scl`, `sda`.
- `saleae` auto-detects only Logic 2 files; Logic 2 digital requires the
  samplerate option; Logic 2 has one channel per file; channels are named `0`,
  `1`, ...
- `logicport` names channels from `Signals`, else wire names, and builds
  channel groups from `Group` lines plus a group for the remaining wires.
- `stf` is built only when zlib is available; it decompresses records with
  miniLZO and derives the samplerate from the header's clock scheme
  (50 MHz / Period, 100 MHz or 200 MHz).
- `isf` names the channel from `WFID` or `CH`; samplerate meta is 1/XINCR.
- `trace32_ad` creates channels `<pod>0..<pod>15` and `CLK<pod>` per enabled pod
  and sends a trigger packet at the header's trigger timestamp.

## Invariants

- Each module completes its device instance (channels) in one `receive` call
  before it emits samples, sends the header before the first sample and sends
  the end packet only after a header.
- `reset()` keeps the existing channel objects, because frontends hold
  references to them.
- STF records are at most 1 MiB, their CRC32 is checked before decompression,
  and emitted samples are capped at the header's sample span
  (`src/input/stf.c:1083-1100`, `601-605`).
- The ISF header up to `CURVE #<digit>` must arrive within 1024 bytes; only
  binary encoding is accepted.
- `protocoldata` requires bitrate <= samplerate.
- `logicport` accepts at most 34 wires; `trace32_ad` rejects compressed `.ad`
  files; `saleae` accepts word sizes up to 32 bits.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New protocol in `protocoldata` | `protocols[]` table and its check/config/value handlers | decode with `sigrok-cli -I protocoldata:protocol=<p> -P <p>` (no unit test) |
| UART/SPI/I2C waveform shape | `uart_proc_value`, `spi_write_frame_patterns`, `i2c_write_*` | `sigrok-cli -O ascii` dump plus decoder round trip |
| Saleae format variants | `check_format`, `parse_header`, `parse_next_item` | Logic 1 and Logic 2 sample exports |
| LogicPort parsing or channel enable | `process_keyvalue_line`, `prepare_session_feed` | vendor example `.lpf` files |
| STF clock or decompression | `eval_header`, `parse_file_data`, `stf_parse_data_chunk` | Asix example files at 50, 100, 200 MHz |
| ISF numeric formats | `process_header_item`, `read_*_sample` | RI, RP, FP files, both byte orders |
| TRACE32 records or naming | `process_header`, `process_record_*`, `process_practice_token` | PowerIntegrator and IProbe `.ad` files |

## Key behaviors

- `REQ-FUNC-c3294045` — `protocoldata` detects its magic first line.
- `REQ-FUNC-7af9a86b` — `protocoldata` UART frames: start, data LSB first, stop.
- `REQ-FUNC-68e95994` — `protocoldata` I2C start and stop conditions.
- `REQ-DATA-39e2782e` — Saleae Logic 2 digital transitions become sampled logic.
- `REQ-DATA-182bd600` — LogicPort repeat counts and inverted channels.
- `REQ-DATA-9c5e41ff` — LogicPort samplerate rounded to whole kHz.
- `REQ-REL-3b51b804` — STF records with a CRC mismatch are rejected.
- `REQ-DATA-e770a0e4` — STF output is limited to the recorded span.
- `REQ-DATA-bcff9946` — ISF samples scaled with YOFF, YMULT, YZERO.
- `REQ-DATA-7fb33d7b` — TRACE32 records expanded to the configured samplerate.
- `protocoldata` SPI generation; Saleae Logic 1 and Logic 2 analog import
  (no req).

## Files

- `src/input/protocoldata.c` — synthetic UART/SPI/I2C waveforms from text or byte values.
- `src/input/saleae.c` — Saleae Logic 1 and Logic 2 binary exports, digital and analog.
- `src/input/logicport.c` — Intronix LA1034 LogicPort `.lpf` projects.
- `src/input/stf.c` — Asix Sigma Test Files (LZO-compressed records).
- `src/input/isf.c` — Tektronix ISF binary waveforms to one analog channel.
- `src/input/trace32_ad.c` — Lauterbach TRACE32 PowerIntegrator and IProbe `.ad` files.
