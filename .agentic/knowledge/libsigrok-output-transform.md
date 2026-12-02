<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-output-transform

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: export or save a capture, output module, `.sr` session file
  writing, VCD/CSV/WAV/OLS/WaveDrom/hex/bits/ascii/binary/analog text export,
  output options, transform module, invert or scale packets in flight.
- Public names: `sr_output_*` (list, find, id/name/description/extensions get,
  options get/free, test_flag, new, send, free), `sr_transform_*`;
  module ids `ascii`, `binary`, `bits`, `csv`, `hex`, `ols`, `vcd`,
  `chronovu-la8`, `analog`, `srzip`, `wav`, `wavedrom`, `null`; transforms
  `nop`, `scale`, `invert`.
- First entry point: `src/output/output.c` (`sr_output_new`, `sr_output_send`);
  `src/transform/transform.c` for transforms.
- Focused tests: `tests/output_all.c`, `tests/transform_all.c` (registry only).
- Look-alikes elsewhere: reading `.sr` files and running transforms inside
  `sr_session_send` -> `libsigrok-session-data`; importing files ->
  `libsigrok-input-core`.

## Purpose and boundaries

Turns a session datafeed (header, meta, logic, analog, trigger, frame and end
packets) into file formats. Every module except `srzip` returns a newly
allocated `GString` per packet that the frontend writes; `srzip` writes its own
ZIP file and returns nothing. Transforms modify packets in place before
datafeed callbacks run. The `struct sr_output`/`sr_transform` declarations are
in `src/libsigrok-internal.h` (owned by `libsigrok-core-api`).

## Public interface

- Registry: `sr_output_list()` (NULL-terminated), `sr_output_find(id)`, getters,
  `sr_output_test_flag(omod, flag)`, `sr_output_options_get/free`.
- Instances: `sr_output_new(omod, options, sdi, filename)`,
  `sr_output_send(o, packet, &out)`, `sr_output_free(o)`.
- `SR_OUTPUT_INTERNAL_IO_HANDLING`: set only by `srzip`; the caller writes
  nothing for that module.
- Transforms: `sr_transform_list/find/id_get/name_get/description_get/
  options_get/options_free/new/free`; `sr_transform_new(tmod, options, sdi)`
  appends the instance to the device's session transform list.

| Module | Options (default) | Output |
|---|---|---|
| `ascii` | `width` 74, `charset` | per-channel lines of characters, edge characters |
| `binary` | none | raw logic bytes |
| `bits` | `width` 64 | per-channel 0/1 lines grouped by eight, `T:` trigger marker |
| `csv` | separators `,` and newline, comment `;`, `header` TRUE, `label` units, `time` FALSE, `trigger` FALSE, `dedup` FALSE, `scale` TRUE, `gnuplot` "" | comment header, label row, one record per sample |
| `hex` | `width` 192 | per-channel hex lines |
| `ols` | none | `;Rate:` ... header, `<hex>@<n>` per sample |
| `vcd` | none | VCD text, logic and analog |
| `chronovu-la8` | none | divcount byte, trigger point, raw samples |
| `analog` | `digits` all | `ch: value unit` lines, frame and meta lines |
| `srzip` | none (filename required) | `.sr` ZIP session file |
| `wav` | `scale` 1.0 | RIFF/WAVE IEEE float32 interleaved |
| `wavedrom` | none | WaveDrom JSON at the end packet |
| `null` | none | nothing |

Transforms: `nop` passes packets through; `scale` multiplies the analog
encoding scale by its `factor`; `invert` complements logic bits.

## Invariants

- Options: omitted options get the module default; a mistyped value or an
  undeclared key makes `sr_output_new`/`sr_transform_new` return NULL
  (`src/output/output.c:279-315`, `src/transform/transform.c:219-251`).
- Module option defaults are lazily created statics shared by all instances;
  `sr_*_options_free` releases and resets them.
- `srzip` writes `version` "2" (readers accept 1 and 2) and a `metadata` key
  file; data members are `logic-1-<k>` and `analog-1-<n>-<k>`, k counting up
  from 1, flushed in 4 MiB chunks and at the end packet; a legacy `logic-1`
  member is renamed to `logic-1-1` (`src/output/srzip.c:31`, `103-105`,
  `332-365`).
- `srzip` creates the archive on the first data packet, replacing an existing
  file; analog channel numbering continues after the logic channels; logic
  samples are stored with a unit size of ceil(total logic channels / 8).
- `vcd` timescale: the smallest power of ten not below the samplerate, raised
  by up to two more decades until the samplerate divides it
  (`src/output/vcd.c:309-334`); variables are `wire 1` for logic and `real 64`
  for analog (`vcd.c:386-405`).
- `wav` writes format code 3 (IEEE float), 32 bits per sample and sizes of
  0xFFFFFFFF, for enabled analog channels only.
- Transforms run in list order on every packet in `sr_session_send`.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add or remove an output module | module list in `src/output/output.c`, `Makefile.am` | `tests/output_all.c`; `sr_init` module sanity check |
| Option plumbing or validation | `sr_output_new`, `sr_transform_new` | no unit test |
| `.sr` archive format | `src/output/srzip.c` | save with `-O srzip`, reload with `sr_session_load` |
| VCD header or timescale | `src/output/vcd.c` header generation | demo export with `-O vcd` |
| CSV options | `src/output/csv.c` | demo export with `-O csv:...` |
| WAV encoding | `src/output/wav.c` | demo analog export with `-O wav` |
| bits/hex/ascii layout | `src/output/bits.c`, `hex.c`, `ascii.c` | demo export with `width=8` |
| Transform semantics | `src/transform/*.c`, `sr_session_send` | `tests/transform_all.c` plus an analog demo run |

## Key behaviors

- `REQ-FUNC-6854b01d` — output modules are found by id and list their options.
- `REQ-REL-ecb66af1` — mistyped or undeclared output options refuse the instance.
- `REQ-DATA-820ab4f1` — `srzip` writes the session archive layout.
- `REQ-DATA-bb10358d` — VCD header, timescale and value changes.
- `REQ-FUNC-0c1cd3a6` — CSV default options.
- `REQ-DATA-fc97e338` — WAV IEEE float header and interleaved samples.
- `REQ-FUNC-b6e1d313` — `bits` lines per channel with trigger marker.
- `REQ-DATA-b3867f4a` — OLS header and MSB-first sample records.
- `REQ-FUNC-3d58fb06` — transform modules are found by id.
- `REQ-FUNC-9f0dc71f` — `invert` complements logic bits.
- `REQ-FUNC-e9bd9d1d` — `scale` multiplies the analog scale by its factor.
- `hex`, `ascii`, `analog`, `wavedrom`, `chronovu-la8`, `binary` output
  formats; `invert` on analog packets swaps the scale numerator and
  denominator (no req).

## Files

- `src/output/output.c` — registry, option get/free, instance new/send/free.
- `src/output/analog.c` — analog values as text with SI prefixes and units.
- `src/output/ascii.c` — ASCII-art logic lines with edge characters.
- `src/output/binary.c` — raw logic bytes.
- `src/output/bits.c` — 0/1 logic lines.
- `src/output/chronovu_la8.c` — ChronoVu LA8 `.kdt` stream.
- `src/output/csv.c` — CSV with optional gnuplot script.
- `src/output/hex.c` — hex logic lines.
- `src/output/null.c` — discard sink.
- `src/output/ols.c` — OpenBench Logic Sniffer text format.
- `src/output/srzip.c` — `.sr` ZIP session writer (internal I/O).
- `src/output/vcd.c` — Value Change Dump, logic and analog.
- `src/output/wav.c` — WAV float32 analog.
- `src/output/wavedrom.c` — WaveDrom JSON.
- `src/transform/transform.c` — transform registry and instances.
- `src/transform/nop.c`, `src/transform/invert.c`, `src/transform/scale.c` —
  pass-through, invert and rational scale transforms.
- `tests/output_all.c` — list present; first module's id, name, description;
  find `bits`; its first option is `width`.
- `tests/transform_all.c` — list present; first module's id, name,
  description; find `nop`; its options are NULL.
