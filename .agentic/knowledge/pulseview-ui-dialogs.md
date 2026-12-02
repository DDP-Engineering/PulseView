<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-ui-dialogs

## Routing

Pick this page for: the main toolbar (`MainBar`: device selector, sample
rate and sample count, Open/Save/Import/Export/Save Selected Range/Session
Setup, Connect, New View, Add decoder `D`, Add math `M`), the Connect to
Device dialog, the Settings dialog (General, Views, Decoders, About,
Logging), the save progress dialog, the import/export options dialog, the
channels popup, the device options popup, and `SubWindowBase`.

Start at `05_Software/pulseview/pv/toolbars/mainbar.cpp`; dialogs in
`pv/dialogs/`, popups in `pv/popups/`. No automated test covers this
component.

Nearby: what the settings keys mean and their defaults is
`pulseview-app-shell` (`GlobalSettings`); how a save or load actually runs
is `pulseview-session` (`StoreSession`, `Session::load_file`); the editors
inside the option popups are `pulseview-properties`; the toolbar's zoom and
segment widgets come from `StandardBar` in `pulseview-trace-view`; the
reusable widgets (`Popup`, `DeviceToolButton`, `SweepTimingWidget`,
`ImportMenu`/`ExportMenu`) are `pulseview-ui-widgets`.

## Purpose and boundaries

User-facing controls around a session. `MainBar` extends the trace view's
`StandardBar` with device and file actions and is created per session.
Dialogs are modal (`Connect`, `Settings`, options) or self-deleting
(`StoreProgress`). All code runs on the GUI thread; libsigrok configuration
calls are synchronous.

## Public interface

- `toolbars::MainBar(Session&, QWidget*, views::trace::View*)` -
  `update_device_list`, `set_capture_state`, `reset_device_selector`,
  `action_open/save/save_as/save_selection_as/connect`; signals `new_view`,
  `show_decoder_selector`; slots `export_file`, `import_file`.
- `dialogs::Connect(QWidget*, DeviceManager&)` - `get_selected_device`.
- `dialogs::Settings(DeviceManager&, QWidget*)` - modal, uses
  `GlobalSettings` change tracking.
- `dialogs::StoreProgress(file, OutputFormat, options, sample_range,
  Session&, parent)` - `run`.
- `dialogs::InputOutputOptions(title, options, parent)` - `options`.
- `popups::Channels(Session&, QWidget*)`, `popups::DeviceOptions(device,
  QWidget*)` - `binding`.
- `subwindows::SubWindowBase(Session&, QWidget*)` - `SubWindowType`
  {DecoderSelector}, virtual registration hooks, `on_signals_changed`.
- QSettings keys: `MainWindow/OpenDirectory`, `MainWindow/SaveDirectory`.

## Invariants

- `updating_sample_rate_` / `updating_sample_count_` guard against
  committing values while the widgets are being filled from the device.
- Settings controls write immediately; Cancel relies on
  `GlobalSettings::undo_tracked_changes` (only `GlobalSettings` keys are
  reverted).
- Sample count limits: 100 to 1e12, default 1,000,000.
- The channels and device-options popups are rebuilt on every device
  change; they require the session to have a device.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Sample rate / count controls | `MainBar::update_sample_rate_selector`, `update_sample_count_selector` | none automated |
| File actions, filters, directories | `MainBar::export_file`, `import_file`, `on_actionOpen_triggered` | none automated |
| New setting in the dialog | `Settings::get_*_settings_form`, `create_checkbox` | none automated |
| Connect dialog options | `Connect::scan_pressed` | none automated |
| Channel bulk actions | `Channels::enable_all_*_channels`, `disable_all_*_channels` | none automated |

## Key behaviors

- `REQ-FUNC-e34c8fc6` - sample rate control.
- `REQ-FUNC-53dbb521` - sample count control and sampling time tooltip.
- `REQ-UX-93bb46f3` - device controls locked during acquisition.
- `REQ-FUNC-b3aba2f5` - open/import/save/export/setup actions.
- `REQ-UX-dc581453` - New View, add decoder, add math.
- `REQ-FUNC-388143ee` - save progress and failure report.
- `REQ-FUNC-79666c17` - Connect to Device dialog.
- `REQ-FUNC-c5bd9777` - Settings pages and cancel.
- `REQ-UX-711d634a` - About page.
- `REQ-FUNC-cc47eee6` - Logging page.
- `REQ-FUNC-40b00ced` - channels popup and bulk actions.
- `REQ-UX-c4cbe944` - device options popup.
- `REQ-FUNC-1349311a` - sub-window base.

## Files

- `05_Software/pulseview/pv/toolbars/mainbar.cpp`, `mainbar.hpp` - main
  toolbar.
- `05_Software/pulseview/pv/dialogs/connect.cpp`, `connect.hpp` - Connect
  to Device dialog.
- `05_Software/pulseview/pv/dialogs/settings.cpp`, `settings.hpp` -
  Settings dialog.
- `05_Software/pulseview/pv/dialogs/storeprogress.cpp`, `storeprogress.hpp`
  - save progress.
- `05_Software/pulseview/pv/dialogs/inputoutputoptions.cpp`,
  `inputoutputoptions.hpp` - import/export options dialog.
- `05_Software/pulseview/pv/popups/channels.cpp`, `channels.hpp` - channels
  popup.
- `05_Software/pulseview/pv/popups/deviceoptions.cpp`, `deviceoptions.hpp`
  - device options popup.
- `05_Software/pulseview/pv/subwindows/subwindowbase.cpp`,
  `subwindowbase.hpp` - sub-window base class.
