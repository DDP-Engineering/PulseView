<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-signal-data

## Routing

Pick this page for: sample storage (`Segment` chunks, iterators, memory
release), logic edges and mip-maps (`LogicSegment::get_subsampled_edges`,
`get_surrounding_edges`), analog envelopes and min/max (`AnalogSegment`),
the `Logic`/`Analog` segment containers, `SignalBase` (name, colour,
enable, per-signal settings) and `SignalGroup`, and analog-to-logic
conversion (threshold, Schmitt trigger, presets).

Start at `05_Software/pulseview/pv/data/segment.cpp` for storage,
`pv/data/logicsegment.cpp` or `pv/data/analogsegment.cpp` for per-type
data, `pv/data/signalbase.cpp` for signal attributes and conversion.
Focused test: `05_Software/pulseview/test/data/segment.cpp` (`SegmentTest`).

Nearby: who creates segments from the datafeed is `pulseview-session`; how
traces paint edges and envelopes is `pulseview-trace-signals`; math signals
(a `SignalBase` subclass) are `pulseview-math-signal`; decode signals are
`pulseview-decode-data`.

## Purpose and boundaries

Holds all acquired and derived sample data in memory. A `Segment` is one
acquisition frame stored in 10 MiB chunks; `LogicSegment` packs all logic
channels of a device into one unit-size word per sample and keeps 16-fold
"any change" mip-maps; `AnalogSegment` stores floats and keeps 16-fold
min/max envelopes. `SignalBase` is the per-channel model object that views
and decoders use; it owns an optional background thread that converts an
analog signal into a one-bit logic signal.

## Public interface

- `pv::data::Segment` - `get_sample_count`, `samplerate`, `unit_size`,
  `segment_id`, `set_complete`/`is_complete` (signal `completed`),
  `free_unused_memory`; protected append/read/iterator API used by
  subclasses. `SharedPtrToSegment` Qt meta type.
- `LogicSegment(owner, id, unit_size, samplerate)` - `append_payload`,
  `get_samples`, `get_subsampled_edges`, `get_surrounding_edges`,
  `get_shared_ptr`.
- `AnalogSegment(owner, id, samplerate)` - `append_interleaved_samples`,
  `get_sample`, `get_samples`, `get_min_max`, `get_envelope_section`.
- `SignalData` (abstract) -> `Logic(num_channels)`, `Analog` -
  `push_segment`, `*_segments`, `get_segment_count`, `clear`,
  `max_sample_count`, `get/set_samplerate`; signals `samples_added`,
  `samples_cleared`, `segment_completed`, (`Analog`) `min_max_changed`.
- `SignalBase(channel, ChannelType)` - `name`/`set_name`, `internal_name`,
  `display_name`, `enabled`/`set_enabled`, `color`/`bgcolor`, `index`,
  `logic_bit_index`, `type` (`AnalogChannel`, `LogicChannel`,
  `DecodeChannel`, `MathChannel`), `is_generated`, `data`, `logic_data`
  (converted data when converting), `analog_data`, `segment_is_complete`,
  `has_samples`, `get_samplerate`, conversion API
  (`set_conversion_type`, `get_conversion_thresholds`,
  `get_conversion_presets`, `set_conversion_preset`,
  `set_conversion_option`), `save_settings`/`restore_settings`.
- `SignalGroup(name)` - `append_signal`, `remove_signal`, `signals`,
  `clear`.

## Invariants

- Segment chunks are a whole number of samples; `chunk_size + 7` bytes are
  allocated per chunk (upstream workaround for bug #1284).
- `LogicSegment` and `AnalogSegment` derive from
  `enable_shared_from_this<Segment>`; they must be owned by a `shared_ptr`
  before appending, because appends notify the owner with
  `shared_from_this()`.
- Segment data is guarded by the segment's recursive mutex; the session's
  acquisition thread appends while the GUI thread reads.
- Logic channel `n` is bit `n` of the packed sample; edge queries take
  `sig_index < 64`.
- A container's sample rate defaults to 1 Hz so time math never divides by
  zero.
- Converted logic data has unit size 1 and one segment per analog segment.
- An `AnalogSegment`'s range starts empty (min above max) and reports
  (0, 0) until a sample is counted; the trace view's autorange adds 0
  itself, the A2L Signal-average threshold does not.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Chunk storage, iterators, memory | `Segment::append_samples`, `get_raw_samples` | `test/data/segment.cpp` |
| Logic edge extraction / mip-maps | `LogicSegment::get_subsampled_edges`, `append_payload_to_mipmap` | none live (`test/data/logicsegment.cpp` disabled) |
| Analog envelope / min-max | `AnalogSegment::append_payload_to_envelope_levels` | `test/data/analogsegment_envelope.cpp` |
| Signal names, colours, saved attributes | `SignalBase::set_name`, `save_settings` | none automated |
| A2L conversion and presets | `SignalBase::get_conversion_thresholds`, `conversion_thread_proc` | none automated |

## Key behaviors

- `REQ-FUNC-77cce5d3` - chunked storage reads back unchanged.
- `REQ-REL-38323d54` - early `bad_alloc` with a probe allocation.
- `REQ-FUNC-1233541b` - last chunk shrunk after acquisition.
- `REQ-FUNC-a9972f25` - logic edges at a level of detail.
- `REQ-FUNC-1e5be878` - edges surrounding a sample.
- `REQ-FUNC-3cdd4cc6` - analog envelopes and value range.
- `REQ-FUNC-fc66a4b4` - segment containers and default sample rate.
- `REQ-FUNC-3fcae477` - names and enable state via the libsigrok channel.
- `REQ-UX-a155958b` - default colour palettes.
- `REQ-DATA-b26bdd59` - per-signal settings.
- `REQ-FUNC-23430f6d` - conversion thresholds and presets.
- `REQ-FUNC-95f792a6` - background analog-to-logic conversion.
- `REQ-FUNC-b0953018` - signal groups.

## Files

- `05_Software/pulseview/pv/data/segment.cpp`, `segment.hpp` - chunked
  sample storage and iterators.
- `05_Software/pulseview/pv/data/logicsegment.cpp`, `logicsegment.hpp` -
  packed logic samples, mip-maps, edge queries.
- `05_Software/pulseview/pv/data/analogsegment.cpp`, `analogsegment.hpp` -
  float samples, envelopes, min/max.
- `05_Software/pulseview/pv/data/logic.cpp`, `logic.hpp` - logic segment
  container.
- `05_Software/pulseview/pv/data/analog.cpp`, `analog.hpp` - analog segment
  container.
- `05_Software/pulseview/pv/data/signaldata.cpp`, `signaldata.hpp` - common
  container interface.
- `05_Software/pulseview/pv/data/signalbase.cpp`, `signalbase.hpp` - signal
  model, colours, settings, A2L conversion, `SignalGroup`.
- `05_Software/pulseview/test/data/segment.cpp` - `SegmentTest`: three live
  cases (multi-chunk append and read-back by index, range and iterator);
  seven further cases are commented out.
- `05_Software/pulseview/test/data/logicsegment.cpp` - `LogicSegmentTest`,
  body disabled with `#if 0`; only a placeholder `DummyTestSuite` runs.
- `05_Software/pulseview/test/data/analogsegment.cpp` - `AnalogSegmentTest`,
  body disabled with `#if 0`.
