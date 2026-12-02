<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-app-shell

## Routing

Pick this page for: process start-up and command-line options (`-V`, `-l`,
`-d`, `-D`, `-i`, `-s`, `-I`, `-c`), `Application`, `MainWindow` (session
tabs, dock views, run/stop, close confirmation, keyboard shortcuts),
`GlobalSettings` keys, defaults, themes and language, the in-app log
(`pv::logging`), UNIX signal handling, crash stack traces, and the
`pv::util` formatters and `Timestamp` type.

Start at `05_Software/pulseview/main.cpp`, then `pv/mainwindow.cpp` or
`pv/globalsettings.cpp`. Focused test: `05_Software/pulseview/test/util.cpp`
(`UtilTest`).

Nearby: session and device lifecycle is `pulseview-session`; the Settings
dialog UI is `pulseview-ui-dialogs`; the trace view itself is
`pulseview-trace-view`; Qt/glibmm selection in CMake is `pulseview-build`.

## Purpose and boundaries

Owns everything between the process entry and the first `Session`: it parses
the command line, initialises libsigrok (`sigrok::Context`) and
libsigrokdecode, applies settings, theme and language, installs logging, and
creates `MainWindow`, which holds one tab per `Session` with dockable views
and subwindows. It also owns the shared utilities every other component uses:
the `pv::util::Timestamp` type (Boost.Multiprecision `cpp_dec_float<24>`),
SI/time formatters, string splitting, natural sort and text width.

## Public interface

- `main()` (`main.cpp`) - options per `usage()`; positional arguments are
  files to open. Registers Qt meta types `uint64_t`, `util::Timestamp`,
  `SharedPtrToSegment`, `shared_ptr<SignalBase>`.
- `Application` (`pv/application.*`) - `QApplication` subclass; language list
  and switching, version/driver/format/decoder inventory
  (`collect_version_info`, `print_version_info`, `get_*_list`), and
  exception-catching `notify`.
- `pv::MainWindow` (`pv/mainwindow.*`) - `add_session`, `remove_session`,
  `add_session_with_file`, `add_default_session`, `save_sessions`,
  `restore_sessions`, `add_view(ViewType, Session&)`, `add_subwindow`,
  `get_active_view`, slot `on_run_stop_clicked`, static
  `show_session_error`.
- `pv::GlobalSettings` (`pv/globalsettings.*`) - `QSettings` in group
  `Settings`; `Key_*` constants; `set_defaults_where_needed`, `apply_theme`,
  `apply_language`, change handlers (`GlobalSettingsInterface`), change
  tracking with undo, `store_/restore_` helpers for `GVariant`,
  `Glib::VariantBase` and `Timestamp`; `pv::Themes` table.
- `pv::logging` (`pv/logging.*`) - global `Logging` instance; `get_log`,
  `set_log_level`, signal `logged_text`.
- `SignalHandler` (`signalhandler.*`) - signals `int_received`,
  `term_received`, `usr1_received`.
- `pv::util` (`pv/util.*`) - `Timestamp`, `SIPrefix`, `TimeUnit`,
  `exponent`, `determine_value_prefix`, `format_time_si`,
  `format_value_si`, `format_time_si_adjusted`, `format_time_minutes`,
  `split_string`, `text_width`; `pv/strnatcmp.hpp` natural string compare.

## Invariants

- `Timestamp` has 24 significant decimal digits; time values everywhere in
  PulseView are this type, and its Boost text-archive encoding is the
  persisted form of saved timestamps (REQ-DATA-2b75415d).
- `GlobalSettings::setValue` is the only path that notifies handlers; code
  that writes keys through a plain `QSettings` bypasses notification.
- Change handlers are a process-wide static list; `Logging` and
  `Application` register themselves and must be removed before destruction.
- Saved sessions are the groups `Session0..N-1` plus key `sessions` at the
  top level of the QSettings file (outside group `Settings`); demo-device
  sessions are never saved.
- `MainWindow::restoreState` deliberately ignores Qt's dock-state restore;
  dock layout is rebuilt by sessions.
- The `ENABLE_DECODE`, `ENABLE_SIGNALS`, `ENABLE_STACKTRACE`, `ENABLE_FLOW`
  and `ANDROID` build switches gate code in `main.cpp` and here.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Time or value text formatting | `pv::util::format_*` in `pv/util.cpp` | `test/util.cpp` |
| New command-line option | `long_options` and `usage()` in `main.cpp` | manual start-up |
| New application setting | `Key_*` in `pv/globalsettings.*`, `set_defaults_where_needed` | none automated |
| Session tab / dock behaviour | `MainWindow::add_session`, `add_view` | none automated |
| Theme or palette | `GlobalSettings::apply_theme`, `pv::Themes` | none automated |
| Log buffer or colouring | `Logging::log` | none automated |

## Key behaviors

- `REQ-FUNC-5d3dc151` - SI-prefixed timestamp formatting.
- `REQ-FUNC-d14c6a59` - precision relative to the chosen prefix.
- `REQ-FUNC-2db6e3ff` - days/hours/minutes/seconds formatting.
- `REQ-FUNC-26ddd267` - `--version` inventory, no window.
- `REQ-FUNC-c3ff85e9` - files as sessions, else one default session with
  device preference user-spec > other > demo.
- `REQ-FUNC-bbcc54b6` - sessions saved on close, restored unless `--clean`.
- `REQ-UX-fd42f588` - confirmation before discarding unsaved data.
- `REQ-FUNC-358c309f` - run/stop of the focused or of all hardware sessions.
- `REQ-DATA-dd9a436e` - defaults for missing settings, legacy export format.
- `REQ-FUNC-89f5e3cc` - setting-change notification and tracked undo.
- `REQ-DATA-2b75415d` - persisted encodings of Timestamp and GVariant.
- `REQ-UX-908cd46d` - theme, style and dark palette.
- `REQ-UX-2c70046c` - run-time language switching.
- `REQ-REL-4007f0e7` - bounded, source-tagged in-memory log.
- `REQ-REL-7dc9bac4` - SIGINT/SIGTERM close, SIGUSR1 run/stop.
- `REQ-REL-4be1e84a` - previous-crash stack trace report.
- `REQ-REL-1d77a9dc` - exception escaping event dispatch terminates.
- `REQ-UX-30c3cf46` - main-window keyboard shortcuts.
- `-d DRIVER` / `-D` pass a driver scan spec and disable auto-scan to
  `DeviceManager` (no req; owned by `pulseview-session`).

## Files

- `05_Software/pulseview/main.cpp` - entry point, option parsing, library
  init order, stack-trace capture.
- `05_Software/pulseview/signalhandler.cpp`, `signalhandler.hpp` - signal to
  Qt-signal bridge via `socketpair`.
- `05_Software/pulseview/extdef.h` - `countof`, `begin_element`,
  `end_element` helper macros.
- `05_Software/pulseview/pv/application.cpp`, `application.hpp` - Qt
  application, translations, version inventory.
- `05_Software/pulseview/pv/mainwindow.cpp`, `mainwindow.hpp` - session tabs,
  views, subwindows, run/stop, shortcuts, close handling.
- `05_Software/pulseview/pv/globalsettings.cpp`, `globalsettings.hpp` -
  settings keys, defaults, themes, persistence helpers.
- `05_Software/pulseview/pv/logging.cpp`, `logging.hpp` - log capture and
  buffer.
- `05_Software/pulseview/pv/util.cpp`, `util.hpp` - Timestamp and formatters.
- `05_Software/pulseview/pv/strnatcmp.hpp` - natural-order string compare.
- `05_Software/pulseview/test/util.cpp` - `UtilTest`: exponent,
  `format_time_si`, `format_time_si_adjusted`, `format_time_minutes`.
