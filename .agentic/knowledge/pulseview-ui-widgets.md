<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-ui-widgets

## Routing

Pick this page for: reusable Qt widgets in `pv/widgets/` - `Popup` (arrowed
bubble) and `PopupToolButton`, `ColorButton`/`ColorPopup`/`WellArray`,
`DeviceToolButton` (device selector), `ImportMenu`/`ExportMenu`,
`SweepTimingWidget` (sample rate/count control), `TimestampSpinBox` (marker
time editor), and `FlowLayout`.

Start at the widget's own file under `05_Software/pulseview/pv/widgets/`.
Only `TimestampSpinBox` has automated tests (`test/view/timestampspinbox.cpp`);
the test build only compiles the other widgets.

Nearby: the decoder widgets `DecoderGroupBox` and `DecoderMenu` in the same
directory belong to `pulseview-decoder-views`; the toolbar and popups that
use these widgets are `pulseview-ui-dialogs`; trace popups and time
markers are `pulseview-trace-view`.

## Purpose and boundaries

Self-contained widgets without session logic. Users: `Popup` is the base
of the channels/device-options popups and every trace, flag, cursor and
group popup; `SweepTimingWidget` backs the toolbar's sample count and rate;
`DeviceToolButton` is the toolbar's device selector; `TimestampSpinBox`
edits flag and cursor times; `ColorButton` serves trace popups (palette
mode) and Settings (dialog mode); `FlowLayout` holds decoder class check
boxes. All run on the GUI thread.

## Public interface

- `widgets::Popup(QWidget*)` - `Position` {Right, Top, Left, Bottom},
  `set_position(QPoint, Position)`, `show`, signal `closed`;
  `QWidthAdjustingScrollArea`.
- `widgets::PopupToolButton` - `popup`, `set_popup`.
- `widgets::ColorButton(QWidget*)` / `(rows, cols, QWidget*)` - `color`,
  `set_color`, `set_palette`, signal `selected(QColor)`; `ColorPopup`,
  `WellArray`.
- `widgets::DeviceToolButton(QWidget*, DeviceManager&, QAction*)` -
  `selected_device`, `set_device_list`, `reset`, signal `device_selected`.
- `widgets::ImportMenu` / `ExportMenu(QWidget*, Context, open_actions)` -
  signal `format_selected`.
- `widgets::SweepTimingWidget(suffix)` - `show_none`, `show_min_max_step`,
  `show_list`, `show_125_list`, `allow_user_entered_values`, `value`,
  `set_value`, signal `value_changed`.
- `widgets::TimestampSpinBox` - `precision`, `singleStep`, `value`,
  `setValue`, signal `valueChanged(Timestamp)`.
- `FlowLayout` (global namespace) - standard `QLayout` overrides.

## Invariants

- `FlowLayout` (BSD, Qt examples) and `WellArray` (Qt's QWellArray, LGPL
  2.1/GPL 3.0) are third-party code adapted in place; keep their licence
  headers.
- `SweepTimingWidget` stores the suffix as a raw `const char*`; callers pass
  string literals.
- Menus identify formats and devices by raw pointers in `QAction::data()`;
  libsigrokcxx returns stable context-owned objects.
- `Popup::show` and `QWidthAdjustingScrollArea::setWidget` hide, not
  override, the Qt base methods; call them on the derived type.

## Key behaviors

- `REQ-UX-0ccc745b` - popup placement, arrow, keyboard close.
- `REQ-UX-5ea55cde` - popup tool button anchoring.
- `REQ-UX-2b4b030b` - colour palette or colour dialog.
- `REQ-UX-aa8cd53e` - device selector menu and tooltips.
- `REQ-UX-4b8b98d5` - import/export format menus.
- `REQ-FUNC-cc64d289` - sample rate/count list, range and parsing.
- `REQ-UX-c43ac622` - timestamp spin box.
- `REQ-UX-b253b6c7` - flow layout.

## Files

- `05_Software/pulseview/pv/widgets/popup.cpp`, `popup.hpp` - popup bubble
  and width-adjusting scroll area.
- `05_Software/pulseview/pv/widgets/popuptoolbutton.cpp`,
  `popuptoolbutton.hpp` - tool button that opens a popup.
- `05_Software/pulseview/pv/widgets/colorbutton.cpp`, `colorbutton.hpp`,
  `colorpopup.cpp`, `colorpopup.hpp`, `wellarray.cpp`, `wellarray.hpp` -
  colour selection.
- `05_Software/pulseview/pv/widgets/devicetoolbutton.cpp`,
  `devicetoolbutton.hpp` - device selector.
- `05_Software/pulseview/pv/widgets/importmenu.cpp`, `importmenu.hpp`,
  `exportmenu.cpp`, `exportmenu.hpp` - format menus.
- `05_Software/pulseview/pv/widgets/sweeptimingwidget.cpp`,
  `sweeptimingwidget.hpp` - sample rate/count control.
- `05_Software/pulseview/pv/widgets/timestampspinbox.cpp`,
  `timestampspinbox.hpp` - time editor.
- `05_Software/pulseview/test/view/timestampspinbox.cpp` -
  `TimestampSpinBoxTest`: how typed text becomes a time.
- `05_Software/pulseview/pv/widgets/flowlayout.cpp`, `flowlayout.hpp` -
  wrapping layout.
