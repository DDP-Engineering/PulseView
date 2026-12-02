<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-engine

## Routing

Pick this page for: `srd_init`/`srd_exit`, the embedded Python interpreter's
lifetime and GIL hand-off, decoder search paths (`SIGROKDECODE_DIR`,
`SIGROKDECODE_PATH`, `DECODERS_DIR`, XDG data dirs), sessions
(`srd_session_*`), decoder instances and stacking (`srd_inst_*`), the
per-stack worker thread, sample chunk feeding, EOF and reset, logging
(`srd_log_*`), error codes (`srd_strerror*`), version and build info
(`srd_*version*`, `srd_buildinfo_*`), and the public header.

- Start in `05_Software/libsigrokdecode/srd.c` (init/exit) or
  `05_Software/libsigrokdecode/instance.c` (decode loop and threads).
- Focused tests: `05_Software/libsigrokdecode/tests/core.c`, `inst.c`,
  `session.c` (Check framework, `make check`; not run by any `02_Tools`
  script). End to end: `02_Tools/test/appimage_runtime_smoke.sh`.
- Nearby: loading a decoder module, the `sigrokdecode.Decoder` type and
  `wait()`/`put()`/`register()` belong to `libsigrokdecode-python-api`;
  configure, Python detection and install rules to `libsigrokdecode-build`.

## Purpose and boundaries

The engine is the C library that front ends (PulseView, sigrok-cli) link
against. It owns one process-wide embedded CPython interpreter, keeps the
list of decoder search paths, and runs decoder instances inside sessions: it
feeds logic sample chunks to the bottom instance of each stack in a worker
thread, propagates samplerate metadata, EOF, flush and reset down each stack,
and routes log output. The `libsigrokdecode-python-api` component supplies
the Python-side contract that the engine's threads execute.

## Public interface

Declared in `libsigrokdecode.h` (all `SRD_API`):

- Lifecycle: `srd_init(path)`, `srd_exit()`, `srd_searchpaths_get()`.
- Sessions: `srd_session_new`, `srd_session_start`,
  `srd_session_metadata_set` (key `SRD_CONF_SAMPLERATE`, uint64 GVariant,
  ownership taken on success), `srd_session_send(sess, abs_start, abs_end,
  inbuf, inbuflen, unitsize)`, `srd_session_send_eof`,
  `srd_session_terminate_reset`, `srd_session_destroy`,
  `srd_pd_output_callback_add(sess, output_type, cb, cb_data)`.
- Instances: `srd_inst_new(sess, decoder_id, options)` (option `"id"`
  overrides the default `<decoder_id>-<n>` instance ID),
  `srd_inst_option_set`, `srd_inst_channel_set_all` (name -> int32 channel),
  `srd_inst_stack(sess, bottom, top)`, `srd_inst_find_by_id`,
  `srd_inst_initial_pins_set_all` (values `SRD_INITIAL_PIN_LOW/HIGH/
  SAME_AS_SAMPLE0`).
- Logging: `srd_log_loglevel_set/get`, `srd_log_callback_set/get/
  set_default`. Errors: `enum srd_error_code`, `srd_strerror`,
  `srd_strerror_name`. Version: `srd_package_version_*`,
  `srd_lib_version_*`, `srd_buildinfo_libs_get`, `srd_buildinfo_host_get`.
- Output data handed to callbacks: `struct srd_proto_data` with
  `srd_proto_data_annotation`, `_binary`, `_logic`, or a GVariant for meta.

## Invariants

- One initialization at a time: `max_session_id` is -1 when uninitialized;
  `srd_init` fails while it is >= 0 (`srd.c`, `session.c`).
- `srd_init` acquires the GIL through `Py_InitializeEx(0)` and releases it
  with `PyEval_SaveThread()` before returning; every later Python call is
  bracketed by `PyGILState_Ensure/Release`. `srd_exit` re-acquires the GIL
  and calls `Py_Finalize()`. `PyEval_InitThreads()` runs only for Python
  older than 3.9 (`srd.c:305-312`).
- `libsigrokdecode-internal.h` defines `Py_LIMITED_API 0x03020000` before
  including `Python.h`; the engine uses only the stable ABI.
- Search paths are inserted at index 0 of `sys.path`, so a path added later
  shadows earlier ones (REQ-PLAT-e44b12cf).
- Only bottom instances (those in `sess->di_list`) get a worker thread;
  `srd_inst_stack` moves the top instance out of `di_list` into the bottom's
  `next_di`. Stacked instances run synchronously inside `put()`.
- Chunks must be contiguous per instance (REQ-FUNC-22b86682), and
  `srd_session_send` returns only after the worker consumed the chunk
  (REQ-FUNC-5ce4f942).
- The engine uses the first registered callback per output type.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Python version / interpreter init | `srd_init`, `srd_exit` in `srd.c` | `tests/core.c`; `02_Tools/test/windows_python_smoke.sh` |
| Decoder search paths | `srd_decoder_searchpath_add`, `searchpath_add_xdg_dir` | none yet |
| Decode loop, threading, EOF | `srd_inst_decode`, `di_thread`, `srd_inst_send_eof` | `appimage_runtime_smoke.sh`, `networking_stack_decode_smoke.sh` |
| Condition matching per sample | `find_match`, `sample_matches` in `instance.c` | none yet |
| Options, channels, initial pins | `srd_inst_option_set`, `srd_inst_channel_set_all` | `tests/inst.c` |
| Session metadata | `srd_session_metadata_set`, `srd_inst_send_meta` | `tests/session.c` |
| Python exception reporting | `srd_exception_catch` in `exception.c` | none yet |

## Key behaviors

- `REQ-FUNC-a37b88f2` — one initialization at a time; re-init after exit.
- `REQ-PLAT-e44b12cf` — fixed decoder search path precedence.
- `REQ-FUNC-c473abf6` — only uint64 samplerate metadata, propagated down stacks.
- `REQ-FUNC-22b86682` — contiguous chunk feeding and argument checks.
- `REQ-FUNC-5ce4f942` — per-stack worker thread; `send` blocks until consumed.
- `REQ-FUNC-2c0fb6f5` — required channel mapping; unmapped optional pins read 0xff.
- `REQ-FUNC-7b3325de` — options set from supplied values or defaults, type-checked.
- `REQ-FUNC-8f7ec57d` — terminate_reset joins threads and calls `reset()`.
- `REQ-FUNC-6294f821` — log level filter (default WARN) and callback routing.
- Python exceptions are logged at error level with type, message and the
  formatted traceback, then cleared (`srd_exception_catch`) (no req).
- `decode()` ending with `EOFError` is treated as a normal end of data (no req).

## Files

- `srd.c` — `srd_init`/`srd_exit`, search paths, version/path debug output.
- `session.c` — session list, start, metadata, send, EOF, reset, destroy, callbacks.
- `instance.c` — instance create/options/channels/stack/lookup, condition
  matching per sample, worker thread, flush, EOF, reset, free.
- `util.c` — Python object to C string/list/GVariant helpers used by both components.
- `exception.c` — `srd_exception_catch` (logs and clears the pending Python exception).
- `log.c` — log level and callback; default writes `srd: ...` to stderr.
- `error.c` — error code strings. `version.c` — package/library version and build info.
- `libsigrokdecode.h` — public API and data structures.
- `libsigrokdecode-internal.h` — limited-API define, term types, internal prototypes.
- `tests/main.c`, `tests/lib.h` — Check runner and suite declarations.
- `tests/core.c` — init/exit nesting. `tests/inst.c` — instance creation and options.
- `tests/session.c` — session create/destroy, metadata, reset.
