<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-decode-data

## Routing

Pick this page for: `DecodeSignal` (decoder stack, channel assignment,
logic mux, decode thread, libsigrokdecode session, annotation/binary/logic
output callbacks, decode errors, decode settings in `.pvs`), the decode
model in `pv/data/decode/` (`Decoder`, `DecodeChannel`, `Row`, `RowData`,
`Annotation`, `AnnotationClass`), and decoder option editing
(`pv/binding/decoder.*`).

Start at `05_Software/pulseview/pv/data/decodesignal.cpp`. The only test
file, `05_Software/pulseview/test/data/decoderstack.cpp`, is dead (see
Files).

Nearby: everything that draws or lists annotations (decode trace, binary
view, tabular view, decoder selector) is `pulseview-decoder-views`; the
Python decoders and the `srd_*` C API are the libsigrokdecode adoption
(`libsigrokdecode-*` pages); input logic samples come from
`pulseview-signal-data`.

## Purpose and boundaries

A `DecodeSignal` is a `SignalBase` of type `DecodeChannel` that owns a
stack of `decode::Decoder` objects (each wrapping one `srd_decoder`), maps
decoder channels to logic signals, multiplexes those signals into a packed
logic stream, and runs it through one `srd_session` on a background thread.
Results are stored per acquisition segment: annotations by row, binary
chunks by class, and decoder logic output as generated logic signals. This
is PulseView's whole interface to libsigrokdecode, built only with
`ENABLE_DECODE`.

## Public interface

- `pv::data::DecodeSignal(Session&)` - stack: `decoder_stack`,
  `stack_decoder`, `remove_decoder`, `toggle_decoder_visibility`;
  channels: `get_channels`, `auto_assign_signals`, `assign_signal`,
  `set_initial_pin_state`; control: `begin_decode`, `reset_decode`,
  `pause_decode`, `resume_decode`; results: `get_rows`,
  `get_annotation_count`, `get_annotation_subset`,
  `get_all_annotations_by_segment`, `get_binary_data_chunk*`,
  `get_merged_binary_data_chunks_by_sample/offset`,
  `get_binary_data_class`, `get_decoded_sample_count`,
  `get_working_sample_count`, `get_samplerate`, `start_time`.
  Signals: `decoder_stacked`, `decoder_removed`, `new_annotations`,
  `new_binary_data`, `decode_reset`, `decode_finished`,
  `channels_updated`, `annotation_visibility_changed`.
- `pv::data::decode::Decoder(srd_decoder*, stack_level)` - options,
  channels, rows, annotation classes, binary classes, logic output channels,
  `create_decoder_inst`.
- `Row` (title, colours, visibility), `RowData` (ordered annotations,
  subset query), `Annotation` (samples, texts, class, colours, visibility).
- `pv::binding::Decoder(DecodeSignal, Decoder)` - option editors.
- Entry from the session: `Session::add_decode_signal`,
  `Session::on_new_decoders_selected` (`pulseview-session`).

## Invariants

- Two worker threads per decode signal: `logic_mux_proc` produces the
  packed input, `decode_proc` consumes it; both stop and restart on
  `begin_decode`/`reset_decode`.
- `pause_decode` makes `decode_proc` wait after its current chunk until
  `resume_decode` or a stop; `decode_paused_` is guarded by
  `decode_pause_mutex_`, and `reset_decode` clears the pause.
- Channel `bit_id`s are assigned in `channels_` order over assigned
  channels only, and the mux and `create_decoder_inst` must agree on them.
- `stack_config_changed_` forces a new `srd_session`; otherwise the session
  is reset with `srd_session_terminate_reset` and reused.
- Annotation pointers in `all_annotations` refer into each row's deque; an
  out-of-order insert repairs the pointers that follow it.
- Decoder options store only values that differ from the default; the
  binding shows the default otherwise.
- `pv::data::decode::Row` colours depend on the decode signal colour and are
  set by the decode trace through `Row::set_base_color`.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Decoder stacking / naming | `DecodeSignal::stack_decoder` | none automated |
| Channel auto-assignment | `DecodeSignal::auto_assign_signals` | none automated |
| Feeding libsigrokdecode, segments, EOF | `decode_proc`, `decode_data`, `start_srd_session` | none automated |
| Annotation storage / ordering | `annotation_callback`, `RowData::emplace_annotation` | none automated |
| Binary or logic decoder output | `binary_callback`, `logic_output_callback`, `update_output_signals` | none automated |
| Saved decoder setup | `DecodeSignal::save_settings`, `restore_settings` | none automated |

## Key behaviors

- `REQ-FUNC-bd058283` - decoder stack and naming.
- `REQ-FUNC-1b14d5ef` - channel auto-assignment by name.
- `REQ-FUNC-66d523ed` - decode error messages.
- `REQ-FUNC-685e9f23` - logic mux of assigned channels.
- `REQ-FUNC-d28545cf` - per-segment decoding through libsigrokdecode.
- `REQ-FUNC-3eaa0905` - annotation storage and ordering.
- `REQ-FUNC-03c605dc` - visible annotations in a range.
- `REQ-FUNC-146a1875` - binary output chunks.
- `REQ-FUNC-600f4e0e` - logic output as generated signals.
- `REQ-DATA-410e0c7b` - decode settings in the setup.
- `REQ-FUNC-644bc4b7` - decoder option editors.
- `REQ-FUNC-b888dd14` - channel bits and initial pin states.
- `REQ-UX-1125225a` - row and class colours, row titles.

## Files

- `05_Software/pulseview/pv/data/decodesignal.cpp`, `decodesignal.hpp` -
  stack, channels, mux and decode threads, callbacks, settings.
- `05_Software/pulseview/pv/data/decode/decoder.cpp`, `decoder.hpp` -
  wrapper of one `srd_decoder`, `DecodeChannel`, `AnnotationClass`.
- `05_Software/pulseview/pv/data/decode/row.cpp`, `row.hpp` - annotation
  row, titles and colours.
- `05_Software/pulseview/pv/data/decode/rowdata.cpp`, `rowdata.hpp` -
  per-row annotation storage and range query.
- `05_Software/pulseview/pv/data/decode/annotation.cpp`, `annotation.hpp` -
  one annotation.
- `05_Software/pulseview/pv/binding/decoder.cpp`, `decoder.hpp` - decoder
  option editors.
- `05_Software/pulseview/test/data/decoderstack.cpp` - not compiled: wrapped
  in `#if 0`, absent from `test/CMakeLists.txt`, and written against the
  removed `DecoderStack` class; it verifies nothing today.
