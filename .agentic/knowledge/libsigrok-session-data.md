<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-session-data

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: session start/stop/run, datafeed callback, `SR_DF_*` packets,
  load a `.sr` file, `virtual-session` driver, trigger stages and matches,
  pre-trigger, soft trigger, analog to float, SI prefix, unit strings,
  samplerate/period/voltage strings, parsing `100k`/`10ms`/`3.3V`, rationals,
  analog-to-logic threshold, CRC16, binary value extraction.
- Public names: `sr_session_*`, `sr_packet_copy/free`, `sr_trigger_*`,
  `sr_analog_*`, `sr_rational_*`, `sr_parse_*`, `sr_samplerate_string`,
  `sr_period_string`, `sr_voltage_string`, `sr_si_string_u64`,
  `sr_*printf_ascii`, `sr_text_next_line/word`, `sr_next_power_of_two`,
  `sr_a2l_*`; private `sr_session_send`, `sr_session_source_*`,
  `soft_trigger_logic_*`, `sr_ato*`, `bv_get_value*`, `sr_crc16`.
- First entry point: `src/session.c` — `sr_session_start()` for lifecycle,
  `sr_session_send()` for data delivery.
- Focused tests: `tests/session.c`, `tests/trigger.c`, `tests/analog.c`,
  `tests/strutil.c`, `tests/conv.c` (all in the `tests/main` Check runner).
- Look-alikes elsewhere: writing `.sr` files and transform modules ->
  `libsigrok-output-transform`; `std_session_send_df_*`, device open/close and
  `sr_config_*` -> `libsigrok-core-api`; importing other file formats ->
  `libsigrok-input-core`.

## Purpose and boundaries

Owns the acquisition session: device membership, start/run/stop on a GLib main
context, event sources, and delivery of datafeed packets through transforms to
callbacks. It also owns the data-side helpers: `.sr` session-file loading
through the `virtual-session` driver, trigger objects and the software logic
trigger, analog encoding and units, rational arithmetic, string parsing and
formatting, analog-to-logic conversion, binary-value extraction and CRC16.
Packet framing (HEADER ... END) is produced by drivers and input modules; the
session bus forwards packets without validating their order.

## Public interface

- Lifecycle: `sr_session_new/destroy`, `sr_session_dev_add/remove/remove_all/list`,
  `sr_session_start`, `sr_session_run` (blocks in its own `GMainLoop`),
  `sr_session_stop` (thread-safe request), `sr_session_is_running`,
  `sr_session_stopped_callback_set`.
- Datafeed: `sr_session_datafeed_callback_add/remove_all`; callbacks receive
  `(sdi, packet, cb_data)`. Packet types `SR_DF_HEADER`, `END`, `META`,
  `TRIGGER`, `LOGIC`, `FRAME_BEGIN`, `FRAME_END`, `ANALOG`
  (`include/libsigrok/libsigrok.h:162-181`); `sr_packet_copy/free`.
- Private bus: `sr_session_send` (transforms, then callbacks),
  `sr_session_send_meta`; event sources `sr_session_source_add`,
  `_add_pollfd`, `_add_channel` and matching `_remove*`, built on a custom
  `GSource` that serves both fd and timer sources.
- Session files: `sr_session_load(ctx, filename, &session)` checks the ZIP
  `version` and `metadata` members and creates `virtual-session` devices.
- Triggers: `sr_trigger_new/free`, `sr_trigger_stage_add`,
  `sr_trigger_match_add`, `sr_session_trigger_set/get`; private
  `soft_trigger_logic_new/free/check`.
- Analog: `sr_analog_to_float`, `sr_analog_si_prefix`,
  `sr_analog_si_prefix_friendly`, `sr_analog_unit_to_string`,
  `sr_rational_set/eq/mult/div`; private `sr_analog_init`.
- Strings: `sr_parse_sizestring/timestring/boolstring/period/voltage/rational`,
  `sr_samplerate_string`, `sr_period_string`, `sr_voltage_string`,
  `sr_si_string_u64`, `sr_sprintf_ascii` family, `sr_parse_probe_names`,
  `sr_text_trim_spaces/next_line/next_word`, `sr_next_power_of_two`; private
  `sr_atol/atoi/atod/atof` (+`_ascii`), `sr_atol_base`, `sr_atoul_base`,
  `sr_hexdump_new/free`.
- Conversion: `sr_a2l_threshold`, `sr_a2l_schmitt_trigger`; private
  `bv_get_value_len`, `bv_get_value`, `sr_crc16` (reflected polynomial 0xA001).

## Invariants

- A device belongs to at most one session (`src/session.c:335-338`).
- `sr_session_start` validates before any device starts: at least one device,
  not already running, a well-formed trigger, at least one enabled channel per
  device, and a successful config commit (`src/session.c:765-803`, `547-581`).
- The main context belongs to the thread calling `sr_session_start`: the
  thread-default context if it can be acquired, otherwise a new one, guarded
  by `main_mutex` (`src/session.c:589-626`).
- A running session ends when its event-source table becomes empty; an idle
  handler then clears `running`, releases the context, quits the main loop and
  calls the stopped callback (`src/session.c:1471-1480`, `677-711`).
- `sr_session_stop` only marshals the stop into the session's main context with
  `g_main_context_invoke`; it does nothing without a context
  (`src/session.c:955-971`).
- Transforms run in list order and a NULL output packet drops the packet;
  callbacks then run in registration order (`src/session.c:1154-1188`).
- Session files must hold `version` 1 or 2 and a `metadata` member
  (`src/session_file.c:138-167`); logic channels get indices `0..N-1` and analog
  channels follow them (`src/session_file.c:311-331`).
- `sr_analog_init` produces host-endian float32 with scale 1/1 and offset 0/1
  (`src/analog.c:141-155`); unit and quantity string tables follow the enum order.
- Locale independence: rational and `_ascii` parsers use `g_ascii_strto*`; the
  `sr_*printf_ascii` functions force the C numeric locale except on Windows,
  where they use the current locale (`src/strutil.c:733-808`).
- `g_memdup` use is guarded by `GLIB_CHECK_VERSION(2,67,3)` and switches to
  `g_memdup2` (`src/session.c:1487-1491`, `1553-1561`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New packet type or payload | `libsigrok.h:162-181`; `datafeed_dump`, `sr_packet_copy/free` in `src/session.c` | build; `tests/main`; demo capture |
| Session start/stop/main loop | `src/session.c` start/run/stop | `tests/session.c` (lifecycle only); manual demo capture with `sr_session_run` |
| Event sources and timers | `src/session.c` `fd_source_*`, `sr_session_source_*` | demo or serial driver capture (no unit test) |
| Datafeed callbacks, transform hook | `src/session.c` `sr_session_send` | `tests/transform_all.c` (registry only); manual |
| `.sr` loading | `src/session_file.c` `sr_session_load`, `src/session_driver.c` | load a file written by `src/output/srzip.c` and replay it |
| Trigger objects | `src/trigger.c`, `verify_trigger` in `src/session.c` | `tests/trigger.c`, `tests/session.c` |
| Soft trigger | `src/soft-trigger.c` | demo capture with a trigger (no unit test) |
| Analog encoding, units, SI prefix, rationals | `src/analog.c` | `tests/analog.c` |
| String parse/format | `src/strutil.c` | `tests/strutil.c` |
| Endian readers/writers | `read_*`/`write_*` in `src/libsigrok-internal.h` | `tests/conv.c` |
| a2l conversion, CRC16, binary values | `src/conversion.c`, `src/crc.c`, `src/binary_helpers.c` | callers (`src/modbus/modbus_serial_rtu.c`, rdtech and atorch drivers); no unit test |

## Key behaviors

- `REQ-FUNC-702130cb` — sessions are created and destroyed; NULL arguments fail.
- `REQ-REL-057042e1` — invalid sessions are refused before any device starts.
- `REQ-REL-65fa936f` — removing the last event source finishes the session.
- `REQ-FUNC-3ef224ec` — packets pass transforms, then callbacks, in order.
- `REQ-DATA-bf4a993d` — `.sr` files load into replayable virtual-session devices.
- `REQ-FUNC-01f962e8` — trigger match types are validated per channel type.
- `REQ-FUNC-1a3f06af` — the session trigger is stored and returned unchanged.
- `REQ-FUNC-f1f1af7c` — the soft trigger sends pre-trigger data, then a trigger packet.
- `REQ-DATA-6830d60d` — analog payloads convert to floats with scale and offset.
- `REQ-FUNC-bc9828bb` — SI prefixes and unit strings for analog values.
- `REQ-DATA-942b3109` — exact rational arithmetic.
- `REQ-DATA-784f0bf3` — locale-independent decimal-to-rational parsing.
- `REQ-FUNC-e701c61a` — samplerate, period and voltage strings.
- `REQ-FUNC-18a176e7` — `_ascii` printf uses the C locale outside Windows.
- `REQ-FUNC-0bec3d6b` — text split into lines and words in place.
- `REQ-FUNC-2e5eb2bc` — bit width and power of two of a value.
- `REQ-DATA-f93f2083` — endian readers and writers for fixed-width values.
- Adding a device to a running session starts its acquisition; probe-name
  alias expansion; `sr_parse_sizestring/period/voltage/timestring`;
  analog-to-logic conversion; CRC16; binary values (no req).

## Files

- `src/session.c` — session lifecycle, main context, fd/timer `GSource`, bus,
  packet copy/free.
- `src/session_driver.c` — `virtual-session` driver replaying the logic and
  analog members of a `.sr` archive.
- `src/session_file.c` — `.sr` validation, metadata reading, `sr_session_load`.
- `src/trigger.c` — trigger, stage and match construction and validation.
- `src/soft-trigger.c` — multi-stage software logic trigger with pre-trigger buffer.
- `src/analog.c` — analog init and conversion, SI prefixes, unit strings, rationals.
- `src/strutil.c` — number parsing, locale-aware formatting, SI strings,
  probe names, text helpers.
- `src/conversion.c` — analog-to-logic threshold and Schmitt trigger.
- `src/binary_helpers.c` — typed value extraction from binary images.
- `src/crc.c` — CRC-16 with reflected polynomial 0xA001.
- `tests/session.c` — session new/destroy and trigger set/get, including NULLs.
- `tests/trigger.c` — trigger new/free, stage numbering, match validation.
- `tests/analog.c` — float conversion, SI prefix, unit strings, rationals.
- `tests/strutil.c` — `_ascii` printf under de_DE, SI strings, rational
  parsing, text lines and words, power of two.
- `tests/conv.c` — endian helpers from `src/libsigrok-internal.h`.
