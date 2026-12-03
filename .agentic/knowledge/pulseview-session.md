<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-session

## Routing

Pick this page for: `pv::Session` (device selection, acquisition start/stop,
capture state, the libsigrok datafeed, segments, triggers, session setup and
`.pvs` files, saved sessions), `StoreSession` (saving through a libsigrok
output format), `DeviceManager` (driver scan, `-d`/`-D`, device matching),
the device wrappers in `pv/devices/` (hardware, session file, input file),
and `MetadataObjManager`.

Start at `05_Software/pulseview/pv/session.cpp`; saving is
`pv/storesession.cpp`; scanning is `pv/devicemanager.cpp`. No automated test
covers this component.

Nearby: sample containers (`Logic`, `Analog`, segments) are
`pulseview-signal-data`; the device/option editors are
`pulseview-properties`; the toolbar that drives open/save/run is
`pulseview-ui-dialogs`; session tabs and saved-session groups are
`pulseview-app-shell`; decoders added to a session are
`pulseview-decode-data`.

## Purpose and boundaries

A `Session` owns one device, the signals derived from its channels, the
sample data received from libsigrok, and the views registered on it. It runs
each acquisition on its own `std::thread`, turns libsigrok datafeed packets
into logic and analog segments, records triggers, and saves or restores its
setup through `QSettings`. `DeviceManager` owns the list of detected
hardware devices for the whole process. `StoreSession` writes one session's
data to a file on its own thread.

## Public interface

- `pv::Session` - `select_device`, `set_device`, `set_default_device`,
  `load_init_file(file, format_spec, setup)`, `load_file`, `start_capture`,
  `stop_capture`, `get_capture_state` (`Stopped`, `AwaitingTrigger`,
  `Running`), `get_samplerate`, `get_triggers(segment)`,
  `get_highest_segment_id`, `get_segment_sample_count`, `signalbases`,
  `add_generated_signal`, `add_decode_signal`, `register_view`,
  `save_setup`/`restore_setup` (signals, views, markers),
  `save_settings`/`restore_settings` (device identity plus setup),
  `data_saved`, `metadata_obj_manager`. Signals: `capture_state_changed`,
  `device_changed`, `signals_changed`, `name_changed`, `trigger_event`,
  `new_segment`, `segment_completed`, `data_received`, `add_view`,
  `session_error_raised`. Static `sr_context`.
- `pv::StoreSession(file, output_format, options, sample_range, session)` -
  `start`, `wait`, `cancel`, `progress`, `error`; signals
  `progress_updated`, `store_successful`.
- `pv::DeviceManager(context, driver_spec, do_scan)` - `devices`,
  `user_spec_device`, `driver_supported`, `driver_scan`, `get_device_info`,
  `find_device_from_info`, `context`.
- `pv::devices::Device` (abstract) - `open`, `close`, `start`, `run`, `stop`,
  `read_config<T>`, `full_name`, `display_name`; implementations
  `HardwareDevice`, `File` -> `SessionFile`, `InputFile`
  (`save_meta_to_settings`, settings constructor).
- `pv::MetadataObjManager` - `create_object`, `delete_object`,
  `find_object_by_type`, `object`, observers.

## Invariants

- One acquisition thread per session; `stop_capture` stops the device and
  joins it, and `set_device` always stops capture first.
- `capture_state_` is guarded by `sampling_mutex_`; sample containers and
  current segments by the recursive `data_mutex_`.
- All logic channels share one `data::Logic`; each analog channel has its own
  `data::Analog`. Signal identity is the libsigrok channel.
- The main trace view is always `view0` in a saved setup; other views carry
  their `type`.
- Demo-device sessions are not saved across restarts (`pulseview-app-shell`);
  saving to srzip makes the session restore as a session file.
- Packets with more than 64 logic channels (`unit_size > 8`) are rejected.
- `ENABLE_FLOW` replaces the libsigrok run loop with a GStreamer pipeline
  stub; the default build does not use it.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Acquisition start/stop or state | `Session::start_capture`, `sample_thread_proc` | none automated |
| Datafeed, segments, triggers | `Session::data_feed_in`, `feed_in_*`, `trigger_sample_in_segment` | `test/session.cpp` |
| What a `.pvs` / saved session contains | `Session::save_setup`, `save_settings` | none automated |
| File loading and `-I` options | `Session::load_file`, `input_format_options` | none automated |
| Saving / export | `StoreSession::start`, `store_proc` | `test/storesession.cpp` |
| Device scan, `-d` spec, matching | `DeviceManager` constructor, `find_device_from_info` | none automated |

## Key behaviors

- `REQ-FUNC-90afb105` - input-format detection or session-file fallback.
- `REQ-FUNC-16a759cc` - `name:key=value` input-format specs.
- `REQ-FUNC-a6070078` - companion `.pvs` restored when loading a file.
- `REQ-FUNC-5659d427` - no device / no enabled channel refuses to start.
- `REQ-FUNC-1251a29b` - capture state transitions and unsaved-data flag.
- `REQ-REL-6aab31d0` - out-of-memory stops acquisition with a message.
- `REQ-FUNC-e43f7a9d` - one segment per frame.
- `REQ-FUNC-4a3dc3c7` - trigger positions per segment.
- `REQ-FUNC-3c35d17b` - signals rebuilt on device change.
- `REQ-DATA-6ebd8591` - session setup save/restore layout.
- `REQ-DATA-6a7a25c6` - device identity in saved sessions.
- `REQ-FUNC-7edeab81` - saved-identity device matching order.
- `REQ-FUNC-5f2b85db` - driver scan and `-d`/`-D`.
- `REQ-UX-735af430` - distinct device names, sorted list.
- `REQ-REL-95374d15` - config read falls back to a default.
- `REQ-FUNC-13fa04b7` - saving through an output format.
- `REQ-FUNC-dd14710c` - `.pvs` beside an srzip save.
- `REQ-FUNC-942d691f` - metadata object observers.

## Files

- `05_Software/pulseview/pv/session.cpp`, `session.hpp` - session lifecycle,
  acquisition thread, datafeed, setup persistence.
- `05_Software/pulseview/pv/storesession.cpp`, `storesession.hpp` - threaded
  save through `sigrok::Output`.
- `05_Software/pulseview/pv/devicemanager.cpp`, `devicemanager.hpp` - driver
  scan and device lookup.
- `05_Software/pulseview/pv/metadata_obj.cpp`, `metadata_obj.hpp` - shared
  metadata objects (view range, selection, markers, mouse position).
- `05_Software/pulseview/pv/devices/device.cpp`, `device.hpp` - abstract
  device, typed config reads.
- `05_Software/pulseview/pv/devices/hardwaredevice.cpp`, `hardwaredevice.hpp`
  - libsigrok hardware device and naming.
- `05_Software/pulseview/pv/devices/file.cpp`, `file.hpp` - file device base.
- `05_Software/pulseview/pv/devices/sessionfile.cpp`, `sessionfile.hpp` -
  srzip session files.
- `05_Software/pulseview/pv/devices/inputfile.cpp`, `inputfile.hpp` -
  libsigrok input modules, streamed in 4 MiB blocks.
