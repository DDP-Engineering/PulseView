<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-bindings-cxx

Paths below are relative to `05_Software/libsigrok/` unless they start with
`05_Software/`.

## Routing

- Signals: libsigrokcxx, `namespace sigrok`, C++ `Context`/`Driver`/`Session`/
  `Packet`, `sigrok::Error`, generated enum classes (`ConfigKey`, `Quantity`,
  `Unit`, ...), the `GVariant` to `Glib::VariantBase` boundary,
  `libsigrokcxx.pc`, the glibmm-2.4 to glibmm-2.68 switch.
- First entry point: `bindings/cxx/include/libsigrokcxx/libsigrokcxx.hpp`, then
  `bindings/cxx/classes.cpp`.
- Focused tests: none; `tests/` is a C-only program linked against
  `libsigrok.la` (`Makefile.am:882-905`).
- Look-alikes elsewhere: the wrapped C API -> `libsigrok-core-api`; Python, Ruby
  and Java on top of this header -> `libsigrok-bindings-swig`; configure and
  Makefile rules -> `libsigrok-build-packaging`; PulseView's own glibmm
  selection -> the pulseview adoption.

## Purpose and boundaries

libsigrokcxx is an object-oriented C++ wrapper over the public libsigrok C API
that manages lifetimes through `std::shared_ptr` and turns C error codes into
exceptions (`libsigrokcxx.hpp:27-66`). It owns no acquisition logic; every
operation forwards to an `sr_*` call. Enum wrapper classes are generated at
build time from the C header.

## Public interface

- Header `libsigrokcxx.hpp` (installed under `$(includedir)/libsigrokcxx`) plus
  generated `enums.hpp`; library `libsigrokcxx.la` built from `classes.cpp`,
  which includes the generated `enums.cpp` (`Makefile.am:916-929`).
- `sigrok::Error : std::exception` with `result` and `what()`.
- Ownership templates `ParentOwned<Class, Parent>` and `UserOwned<Class>`.
- `Context` (create, versions, drivers, input/output formats, log level and
  callback, resource reader, sessions, user devices, triggers, packet
  factories, `load_session`, `open_file`, `open_stream`, `serials`);
  `Configurable` (`config_keys/get/set/list/capabilities/check`); `Driver`;
  `Device` with `HardwareDevice`, `UserDevice`, `SessionDevice`,
  `InputDevice`; `Channel`, `ChannelGroup`; `Trigger`, `TriggerStage`,
  `TriggerMatch`; `Session` (devices, datafeed callbacks, start/run/stop,
  stopped callback, trigger); `Packet` with `Header`, `Meta`, `Logic`,
  `Analog`, `Rational`; `InputFormat`, `Input`, `OutputFormat`, `Output`,
  `Option`; `EnumValue<Class, Enum>`.
- Generated enum classes (`enums.py:35-46`): `LogLevel`, `PacketType`,
  `Quantity`, `Unit`, `QuantityFlag`, `ConfigKey`, `Capability`, `DataType`,
  `ChannelType`, `TriggerMatchType`, `OutputFlag`; extra members spliced from
  `ConfigKey_methods.*` and `QuantityFlag_methods.*`.
- Callbacks are `std::function`; the API uses no sigc++.
- Glib types in the public API: `Glib::VariantBase` (config get/set, scan
  options, meta packets, input/output options, `Option` defaults and values,
  `ConfigKey::parse_string`), `Glib::VariantContainerBase` (`config_list`),
  `Glib::DateTime` (header packets); the header includes `<glibmm.h>`
  (`libsigrokcxx.hpp:75-79`).

## Invariants

- Objects come only from factories or parent accessors; constructors are
  private and results are `std::shared_ptr`.
- A parent-owned child handed out to a caller holds a reference to its parent,
  so the parent outlives every handed-out child (`libsigrokcxx.hpp:135-196`).
- Every C result other than `SR_OK` passed through `check()` throws
  `Error(result)`, whose `what()` is `sr_strerror(result)`
  (`classes.cpp:36-42`, `66-69`).
- `Context::create()` runs `sr_init` and registers drivers, input and output
  formats by name; the last reference runs `sr_exit` (`classes.cpp:125-148`,
  `219-222`).
- `config_get`/`config_list` adopt the reference returned by libsigrok;
  `config_set` passes a borrowed pointer that libsigrok sinks itself
  (`classes.cpp:548-594`; `src/hwdriver.c:845`, `881`, `1009`).
- Enum constants use the C enumerator symbols as ids and drop the `SR_<WORD>_`
  prefix for names; `enums.hpp`, `enums.cpp` and `bindings/swig/enums.i` are
  generated together from the Doxygen XML of the C sources
  (`Makefile.am:933-943`).
- `libsigrokcxx.pc` requires `libsigrok` plus the glibmm module chosen by
  configure: `glibmm-2.4` when present, otherwise `glibmm-2.68`
  (`libsigrokcxx.pc.in:9`, `configure.ac:454-470`).
- Because Glib types appear in public signatures, libsigrokcxx and its
  consumers must be built against the same glibmm flavour.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Add or alter a wrapped C call | the class section in `classes.cpp` and its declaration in `libsigrokcxx.hpp` | build; PulseView build (no unit test) |
| New enum wrapper | mapping in `enums.py`; optional `<Class>_methods.*`; `Makefile.am` dependencies | compare generated `enums.hpp` with `libsigrok.h` |
| Config string parsing | `ConfigKey_methods.cpp`, `Option::parse_string` in `classes.cpp` | table of strings per data type |
| Packet or payload types | `Packet` constructor and payload classes | demo capture through a C++ callback |
| GVariant ownership | `config_get/set/list`, `Meta`, `Option`, `ConfigKey::parse_string` | leak checker over a demo session |
| pkg-config or install | `libsigrokcxx.pc.in`, `Makefile.am:916-961` | `pkg-config --print-requires libsigrokcxx` |
| glibmm-2.68 migration | glibmm order in `configure.ac:454-470`; header include and `auto_ptr` suppression at `libsigrokcxx.hpp:75-79`; `Glib::DateTime` uses in `classes.cpp`; Variant constructors in `classes.cpp` and `ConfigKey_methods.cpp`; PulseView's own glibmm choice | build against glibmm-2.68 only; PulseView link |
| API documentation | `bindings/cxx/Doxyfile` | `make` docs target |

## Key behaviors

- `REQ-REL-598ff6e2` — failing libsigrok calls raise `sigrok::Error`.
- `REQ-FUNC-d163940e` — `Context::create()` wraps libsigrok initialization.
- `REQ-REL-0b6741e8` — parents stay alive while children are held.
- `REQ-DATA-78cc13a4` — config values cross the GVariant boundary without extra references.
- `REQ-DATA-80c9fd5f` — enum classes generated from the C header enums.
- `REQ-FUNC-055e0e83` — `ConfigKey::parse_string` returns typed variants.
- `REQ-FUNC-b56759ed` — `Option::parse_string` uses the default's type.
- `REQ-FUNC-0df4f7c1` — datafeed callbacks receive typed packet wrappers.
- `REQ-PLAT-0ad9a136` — `libsigrokcxx.pc` requires the configured glibmm.
- `REQ-PLAT-5effdc63` — the bindings build only with their prerequisites.
- Resource reader delegate, log callback, packet factories, input/output
  option maps (no req).

## Files

- `bindings/cxx/classes.cpp` — all class implementations; includes generated `enums.cpp`.
- `bindings/cxx/include/libsigrokcxx/libsigrokcxx.hpp` — public C++ API (installed).
- `bindings/cxx/enums.py` — generator for `enums.hpp`, `enums.cpp` and `../swig/enums.i`.
- `bindings/cxx/ConfigKey_methods.hpp`, `ConfigKey_methods.cpp`,
  `ConfigKey_methods.i` — extra `ConfigKey` members for C++ and SWIG.
- `bindings/cxx/QuantityFlag_methods.hpp`, `QuantityFlag_methods.cpp` — mask
  and flag-set conversion helpers.
- `bindings/cxx/libsigrokcxx.pc.in` — pkg-config template.
- `bindings/cxx/Doxyfile` — C++ API documentation (HTML and XML).
- Generated at build time, not in Git: `bindings/cxx/enums.cpp`,
  `bindings/cxx/include/libsigrokcxx/enums.hpp`, `bindings/swig/enums.i`,
  `bindings/cxx/enums.timestamp`.
