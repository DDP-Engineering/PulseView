<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-input-core

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: import a file, input module, auto-detect the file format, CSV, VCD,
  WAV, raw binary, raw analog or ChronoVu LA8 import, input option defaults,
  re-reading a file, feed queue, batching samples into packets.
- Public names: `sr_input_list`, `sr_input_find`, `sr_input_id_get`,
  `sr_input_name_get`, `sr_input_description_get`, `sr_input_extensions_get`,
  `sr_input_options_get/free`, `sr_input_new`, `sr_input_scan_buffer`,
  `sr_input_scan_file`, `sr_input_module_get`, `sr_input_dev_inst_get`,
  `sr_input_send`, `sr_input_end`, `sr_input_reset`, `sr_input_free`;
  `feed_queue_logic_*`, `feed_queue_analog_*`; module ids `binary`, `null`,
  `raw_analog`, `wav`, `csv`, `vcd`, `chronovu-la8`.
- First entry point: `src/input/input.c` (`sr_input_scan_file`, `sr_input_new`,
  `sr_input_send`).
- Focused tests: `tests/input_all.c`, `tests/input_binary.c`.
- Look-alikes elsewhere: Saleae, LogicPort, STF, ISF, TRACE32 and the
  `protocoldata` generator -> `libsigrok-input-formats` (same framework);
  datafeed delivery -> `libsigrok-session-data`; writing files ->
  `libsigrok-output-transform`.

## Purpose and boundaries

Owns the input-module framework — the static module registry, format
auto-detection, option resolution and the instance lifecycle — plus the
feed-queue batching helpers and seven generic modules. Modules turn byte
streams into datafeed packets on a virtual device instance they create. The
`struct sr_input` and `struct sr_input_module` declarations live in
`src/libsigrok-internal.h` (owned by `libsigrok-core-api`); feed queues are also
used by hardware drivers.

## Public interface

- Registry: `sr_input_list()` returns the NULL-terminated static array;
  `sr_input_find(id)` returns a module or NULL; getters return module fields.
- Options: `sr_input_options_get(imod)` returns a NULL-terminated option array
  (NULL when the module has none); `sr_input_options_free` releases it.
- Instances: `sr_input_new(imod, options)` merges caller options over module
  defaults and runs `init`; `sr_input_scan_buffer(buf, &in)` and
  `sr_input_scan_file(path, &in)` auto-detect and create an instance with
  default options; `sr_input_dev_inst_get(in)` returns the device instance only
  once the module marks it ready; `sr_input_send`, `sr_input_end`,
  `sr_input_reset`, `sr_input_free`.
- Feed queues (`src/input/feed_queue.c`, declared in
  `src/libsigrok-internal.h:2862-2888`): `feed_queue_logic_alloc(sdi, count,
  unitsize)`, `_submit_one`, `_submit_many`, `_flush`, `_send_trigger`, `_free`;
  `feed_queue_analog_alloc(sdi, count, digits, ch)`, `_mq_unit`,
  `_scale_offset`, `_submit_one`, `_flush`, `_free`.

| Module | Options (default) | Detection |
|---|---|---|
| `binary` | `numchannels` 8, `samplerate` 0 | none |
| `null` | none | none (discards input) |
| `raw_analog` | `numchannels` 1, `samplerate` 0, `format` `S8 (-1..1)` (24 formats) | none; extensions raw, bin |
| `wav` | none | RIFF/WAVE header, confidence 1 |
| `csv` | `column_formats` "", `single_column` 0, `first_column` 1, `logic_channels` 0, `single_format` bin, `start_line` 1, `header` TRUE, `samplerate` 0, `column_separator` ",", `comment_leader` ";" | 10 for a `.csv` name, 100 for a binary-digit content match |
| `vcd` | `numchannels` 0 (no limit), `samplerate_overwrite` 0, `downsample` 1, `skip` start at first timestamp, `compress` 0 | parseable first `$section ... $end`, confidence 1 |
| `chronovu-la8` | `numchannels` 8, `samplerate` 100 MHz | file size exactly 8 MiB + 5, confidence 100 |

## Invariants

- Detection picks the lowest confidence value; on a tie the module registered
  earlier wins (`src/input/input.c:426-429`, order at `input.c:81-98`).
- Only modules with detection metadata whose required metadata is available
  are tried; `sr_input_scan_buffer` offers only the header,
  `sr_input_scan_file` offers file name, size and up to 4 MiB of header
  (`src/input/input.c:33`, `382-383`, `481-503`).
- `sr_input_scan_buffer` pre-loads the scanned bytes into the new instance;
  `sr_input_scan_file` does not, so the caller sends the file from offset 0.
- The first `receive` that completes the device instance returns before any
  sample is processed; frontends then fetch the instance and attach it to a
  session.
- Modules send the header before any meta or sample packet and send the end
  packet only after a header; byte-oriented modules forward whole sample units
  and keep a trailing partial unit buffered.
- Logic unit size is `(channels + 7) / 8` bytes.
- Reset clears the buffer and the ready flag (`src/input/input.c:665-667`); csv,
  vcd and wav keep their channel objects across a re-read and fail with
  `SR_ERR_DATA` if the channel list changed.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add or reorder a generic module | module list in `src/input/input.c` | `tests/input_all.c` |
| Format detection or confidence | `sr_input_scan_*` and the module's `format_match` | `sr_input_scan_buffer` on sample headers (no unit test) |
| Option defaults or validation | `sr_input_new` and the module's `get_options` | `tests/input_binary.c` (instance creation) |
| Binary channels or samplerate | `src/input/binary.c` | `tests/input_binary.c` (creation only; see journal) |
| CSV columns, header, timestamps | `src/input/csv.c` | no unit test |
| VCD timescale, downsample, skip, compress | `src/input/vcd.c` | no unit test |
| WAV header or sample conversion | `src/input/wav.c` | no unit test |
| raw_analog formats | `src/input/raw_analog.c` | no unit test |
| Feed-queue batching | `src/input/feed_queue.c` | no unit test |
| Reset and re-read | `sr_input_reset` and each module's `reset` | no unit test |

## Key behaviors

- `REQ-FUNC-43d95c39` — module lookup by id; omitted options get defaults.
- `REQ-REL-fda7842c` — mistyped or undeclared options refuse the instance.
- `REQ-FUNC-9bc4ad87` — auto-detection by lowest confidence, earlier module wins ties.
- `REQ-DATA-ffc1f4da` — binary import with configured channels and samplerate.
- `REQ-REL-c911ce3e` — header first, end only after a header.
- `REQ-DATA-80248aac` — CSV columns follow `column_formats`; short lines fail.
- `REQ-DATA-9185ade7` — CSV samplerate derived from a timestamp column.
- `REQ-DATA-d6927c58` — VCD timescale, downsampling and timestamp ordering.
- `REQ-DATA-859af521` — WAV import as float analog channels.
- `REQ-DATA-f4058ab0` — raw analog import in the selected sample format.
- `REQ-REL-f627c17f` — feed queues send at capacity or on flush.
- `REQ-REL-98c712ee` — reset allows re-reading with stable channels.
- ChronoVu LA8 import of 8 MiB dumps; `null` discards input (no req).

## Files

- `src/input/input.c` — registry, detection, option merge, instance lifecycle.
- `src/input/feed_queue.c` — logic and analog sample batching for modules and drivers.
- `src/input/binary.c` — raw packed logic bytes (`binary`).
- `src/input/null.c` — discard-all module (`null`).
- `src/input/raw_analog.c` — headerless analog samples in 24 formats (`raw_analog`).
- `src/input/wav.c` — RIFF/WAVE PCM and float import (`wav`).
- `src/input/csv.c` — text column import with `column_formats` (`csv`).
- `src/input/vcd.c` — Value Change Dump import, logic and analog (`vcd`).
- `src/input/chronovu_la8.c` — ChronoVu LA8/LA16 dumps (`chronovu-la8`).
- `tests/input_all.c` — the module list is present.
- `tests/input_binary.c` — finds `binary` and creates instances with and
  without a samplerate; `sr_input_send` returns `SR_OK`.
