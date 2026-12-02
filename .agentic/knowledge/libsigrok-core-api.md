<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-core-api

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: `sr_init`/`sr_exit`, libsigrok context, driver list / init / scan,
  `SR_CONF_*` keys and GET/SET/LIST capabilities, `sr_config_get/set/list/commit`,
  device open/close, channel enable or rename, user device instances, log level
  or log callback, error codes and `sr_strerror`, package/library version,
  firmware search paths and resource hooks, `std_*` driver helpers, software
  limits (`sr_sw_limits_*`), driver registration (`SR_REGISTER_DEV_DRIVER`).
- First entry point: `src/backend.c` (`sr_init`); config layer `src/hwdriver.c`.
- Focused tests: `tests/core.c`, `tests/device.c`, `tests/version.c`,
  `tests/driver_all.c`, run by `tests/main` (`make check`).
- Look-alikes elsewhere: sessions, datafeed, triggers, `sr_analog_*`, string
  parsing -> `libsigrok-session-data`; C++ `Context`/`Driver` ->
  `libsigrok-bindings-cxx`; driver selection in `configure.ac` ->
  `libsigrok-build-packaging`; serial/USB helpers -> `libsigrok-transport-comm`.

## Purpose and boundaries

Owns the libsigrok context lifecycle, the compiled-in hardware-driver registry,
the generic configuration-key API with capability checks, device-instance and
channel handling, logging, error strings, version queries, firmware resource
access, and the `std_*` / `sr_sw_limits_*` helpers every driver builds on. It
also owns the public headers and `src/libsigrok-internal.h`; sections of that
header that declare other components' APIs (input/output/transform, serial,
SCPI, session, meter parsers, feed queues) are read here but described by those
components.

## Public interface

- Lifecycle: `sr_init(&ctx)`, `sr_exit(ctx)`; build info
  `sr_buildinfo_libs_get`, `sr_buildinfo_host_get`, `sr_buildinfo_scpi_backends_get`.
- Drivers: `sr_driver_list(ctx)` (NULL-terminated, owned by the context),
  `sr_driver_init`, `sr_driver_scan_options_list`, `sr_driver_scan(drv, options)`
  (caller frees the returned `GSList` with `g_slist_free`).
- Config: `sr_config_get(drv, sdi, cg, key, &gv)`, `sr_config_set(sdi, cg, key, gv)`,
  `sr_config_list(drv, sdi, cg, key, &gv)`, `sr_config_commit(sdi)`; key metadata
  `sr_key_info_get`, `sr_key_info_name_get` (`SR_KEY_CONFIG`, `SR_KEY_MQ`,
  `SR_KEY_MQFLAGS`).
- Devices: `sr_dev_list`, `sr_dev_clear`, `sr_dev_open`, `sr_dev_close`,
  `sr_dev_has_option`, `sr_dev_options`, `sr_dev_config_capabilities_list`,
  `sr_dev_channel_name_set`, `sr_dev_channel_enable`, `sr_dev_inst_user_new`,
  `sr_dev_inst_channel_add`, getters `sr_dev_inst_{driver,vendor,model,version,
  sernum,connid,channels,channel_groups}_get`.
- Logging: `sr_log_loglevel_set/get`, `sr_log_callback_set`,
  `sr_log_callback_set_default`, `sr_log_callback_get`; internal `sr_log()` with
  `sr_spew/dbg/info/warn/err` prefixed by each file's `LOG_PREFIX`.
- Errors: `sr_strerror(code)`, `sr_strerror_name(code)` for `enum sr_error_code`.
- Version: `sr_package_version_{major,minor,micro,string}_get`,
  `sr_lib_version_{current,revision,age,string}_get`, macros from `version.h`.
- Resources: `sr_resourcepaths_get(type)`, `sr_resource_set_hooks(ctx, open,
  close, read, data)`; internal `sr_resource_open/close/read/load`.
- Driver helpers (`src/std.c`): `std_init`, `std_cleanup`, `std_dev_list`,
  `std_dev_clear[_with_callback]`, `std_scan_complete`, `std_opts_config_list`
  (`STD_CONFIG_LIST`), `std_session_send_df_{header,end,trigger,frame_begin,
  frame_end}`, `std_serial_dev_{open,close,acquisition_stop}`, `std_dummy_*`,
  `std_gvar_*` builders and `std_*_idx` lookups.
- Software limits (`src/sw_limits.c`): `sr_sw_limits_init`, `_config_get`,
  `_config_set`, `_acquisition_start`, `_check`, `_get_remain`,
  `_update_samples_read`, `_update_frames_read`.

## Invariants

- `sr_init` fails unless every registered driver has a name, long name,
  `api_version >= 1` and all mandatory callbacks, and every input, output and
  transform module passes its sanity check (`src/backend.c:304-392`, `580-598`).
- The driver list is the linker section `__sr_driver_list` between the
  `driver_list_start.c` and `driver_list_stop.c` sentinels; it is built per
  context and freed by `sr_exit` (`src/drivers.c:49-55`, `src/backend.c:679`).
- `sr_exit` runs every driver's cleanup and resets each driver's context to NULL
  (`src/hwdriver.c:612-617`).
- Capability bits are `SR_CONF_GET/SET/LIST` in bits 31..29; keys are compared
  after masking with `SR_CONF_MASK` (`include/libsigrok/libsigrok.h:694-701`,
  `src/hwdriver.c:776`).
- `sr_config_get/set/list` accept a key other than SCAN_OPTIONS/DEVICE_OPTIONS
  only when the driver publishes it in `SR_CONF_DEVICE_OPTIONS` with the matching
  capability bit; samplerate, `LIMIT_MSEC` and `LIMIT_SAMPLES` of 0 and capture
  ratio above 100 are refused (`src/hwdriver.c:720-793`).
- GVariant ownership: `sr_config_get/list` hand the caller a sunk reference on
  `SR_OK`; `sr_config_set` sinks the caller's value (`src/hwdriver.c:845`,
  `1009`, `881`). The C++ bindings rely on this contract.
- `sr_dev_open` sets `SR_ST_ACTIVE` only after the driver's `dev_open`
  succeeds; `sr_dev_close` sets `SR_ST_INACTIVE` before calling `dev_close`
  (`src/device.c:733-744`, `773-783`).
- Error codes are negative, unique and never reused; each has a text and a name
  (`include/libsigrok/libsigrok.h:49-81`, `src/error.c`).
- Log level and log callback are process-global, shared by all contexts;
  default level `SR_LOG_WARN`, default sink stderr (`src/log.c:46-59`).
- Resource hooks are set all together or reset all together to the defaults
  (`src/resource.c:272-285`).
- Software limits: a limit of 0 disables that limit; `limit_msec` is stored in
  microseconds (`src/sw_limits.c:106`, `143-168`).

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New or renamed `SR_CONF` key | `enum sr_configkey` in `libsigrok.h`, `sr_key_info_config` in `src/hwdriver.c` | build; `tests/main`; key lookup via `sr_key_info_get` |
| New config datatype | `enum sr_datatype`, `sr_variant_type_get` (`src/hwdriver.c`) | `sr_config_set` with a typed GVariant |
| New error code | `libsigrok.h:66-81` and both switches in `src/error.c` | `sr_strerror`/`sr_strerror_name` output |
| Config validation rule | `check_key`, `check_options` (`src/hwdriver.c`) | demo driver config round trip (no unit test) |
| Init/exit behaviour | `src/backend.c` `sr_init`/`sr_exit` | `tests/core.c` |
| Driver registration | `SR_REGISTER_DEV_DRIVER` in `libsigrok-internal.h`, `src/drivers.c` | `tests/driver_all.c` |
| Device or channel API | `src/device.c` | `tests/device.c` |
| Version numbers | `src/version.c`, `version.h.in`, values in `configure.ac` | `tests/version.c` |
| Firmware paths or hooks | `src/resource.c` | debug log "Firmware search paths" during `sr_init` |
| `std_*` helper | `src/std.c` | `tests/driver_all.c` plus a full driver build |
| Software limits | `src/sw_limits.c` | a driver using `sr_sw_limits_*` (no unit test) |

## Key behaviors

- `REQ-FUNC-08ef749a` — independent contexts are created and exited in any order.
- `REQ-REL-0e3b7301` — `sr_init(NULL)` and `sr_exit(NULL)` return `SR_ERR`.
- `REQ-FUNC-43ddf944` — compiled-in drivers are listed and initialized.
- `REQ-REL-83d7515a` — scans refuse uninitialized drivers and invalid scan options.
- `REQ-DATA-06fedcc9` — config keys are validated against published capabilities.
- `REQ-FUNC-42cc892f` — config set/commit and close need an active device.
- `REQ-FUNC-a7b3fb45` — user device instances accept channels.
- `REQ-FUNC-58ec1150` — log level is range-checked before it applies.
- `REQ-DATA-27a75c31` — every error code maps to a fixed description and name.
- `REQ-FUNC-9d40bcfc` — runtime version API matches the build-time headers.
- `REQ-FUNC-a77099cc` — `std_init`/`std_cleanup` manage the per-driver context.
- `REQ-FUNC-608a1363` — software limits report when a limit is reached.
- Channel enable/rename, `sr_dev_options`, resource hooks and `std_gvar_*`
  builders (no req).

## Files

- `include/libsigrok/libsigrok.h` — public enums (errors, log levels,
  datatypes, quantities, units, config keys) and structs.
- `include/libsigrok/proto.h` — all `SR_API` prototypes, grouped by source file.
- `include/libsigrok/version.h.in` — version macro template filled by configure.
- `src/libsigrok-internal.h` — private header: helper macros and endian
  readers/writers, driver registration and `sr_context`, `drv_context`, log,
  device, hwdriver, std, resource and sw_limits declarations; other sections
  belong to the components named in Purpose.
- `src/backend.c` — `sr_init`/`sr_exit`, module sanity checks, build-info strings.
- `src/device.c` — channels, channel groups, device-instance API, open/close/clear,
  connection id.
- `src/hwdriver.c` — key-info tables, variant type checks, driver list/init/scan,
  `sr_config_*`.
- `src/drivers.c` — builds the context's driver list from the linker section.
- `src/driver_list_start.c`, `src/driver_list_stop.c` — section sentinels.
- `src/error.c` — `sr_strerror`, `sr_strerror_name`.
- `src/log.c` — log level, callbacks, default stderr sink.
- `src/version.c` — version getters.
- `src/resource.c` — firmware search paths, default and custom resource hooks.
- `src/fallback.c` — `sr_serial_list`/`sr_serial_free` stubs without serial support.
- `src/std.c` — `std_*` driver helpers and GVariant builders/lookups.
- `src/sw_limits.c` — software sample, frame and time limits.
- `tests/main.c` — Check runner that adds every suite.
- `tests/lib.c`, `tests/lib.h` — `srtest_setup`/`srtest_teardown` fixture and
  driver helpers.
- `tests/core.c` — init/exit with one to three contexts in both orders, NULL rejection.
- `tests/version.c` — version getters equal the macros; string lengths.
- `tests/device.c` — user device instance fields and channel add.
- `tests/driver_all.c` — driver list present; `sr_driver_init` on every driver.
