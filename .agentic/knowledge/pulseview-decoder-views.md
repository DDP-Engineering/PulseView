<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-decoder-views

## Routing

Pick this page for: how decoder results are shown and exported - the decode
trace (annotation rows, expand/hide rows and classes, tooltip, popup with
channel assignment and options, Stack Decoder, annotation export, copy,
pause), the Binary Decoder Output view and its `QHexView`, the tabular
Decoder Output view and CSV save, the decoder selector subwindow, and the
`DecoderGroupBox` / `DecoderMenu` widgets.

Start at `05_Software/pulseview/pv/views/trace/decodetrace.cpp` for the
trace, `pv/views/decoder_binary/view.cpp`, `pv/views/tabular_decoder/view.cpp`
or `pv/subwindows/decoder_selector/subwindow.cpp` for the others. No
automated test covers this component.

Nearby: the data behind these views (stack, channels, annotations, binary
chunks, decode threads) is `pulseview-decode-data`; the trace view
framework, `Trace` base class and `ViewBase` are `pulseview-trace-view`;
the main window creating views and subwindows is `pulseview-app-shell`.

## Purpose and boundaries

GUI-thread presentation of a `DecodeSignal`. `DecodeTrace` is a `Trace` in
the main view that paints annotation rows and hosts per-row show/hide
widgets in the view's scroll area. The binary and tabular views are
`ViewBase` dock views that observe the session's metadata objects (main
view range, mouse position) to follow the main view. The decoder selector
is a `SubWindowBase` that builds a decoder stack and hands it to
`Session::on_new_decoders_selected`. All of this exists only with
`ENABLE_DECODE`.

## Public interface

- `views::trace::DecodeTrace(Session&, shared_ptr<SignalBase>, int index)` -
  paint passes, `populate_popup_form`, `create_header_context_menu`,
  `create_view_context_menu`, `hover_point_changed`,
  `mouse_left_press_event`, `delete_pressed`.
- `views::decoder_binary::View` (`ViewTypeDecoderBinary`) with
  `SaveType` {Binary, HexDumpPlain, HexDumpWithOffset, HexDumpComplete};
  `QHexView` (`set_data`, `get_selection`, `create_hex_line`,
  `set_visible_sample_range`, `set_highlighted_data_sample`).
- `views::tabular_decoder::View` (`ViewTypeTabularDecoder`),
  `AnnotationCollectionModel`, `CustomFilterProxyModel`,
  `CustomTableView`; `SaveType` {CSVEscaped, CSVQuoted}, `ViewModeType`
  {All, Latest, Visible}; saved keys `view_mode`, `hide_hidden`.
- `subwindows::decoder_selector::SubWindow` - signal
  `new_decoders_selected(vector<const srd_decoder*>)`;
  `DecoderCollectionModel`, `QCustomSortFilterProxyModel`.
- `widgets::DecoderGroupBox`, `widgets::DecoderMenu`.

## Invariants

- All code runs on the GUI thread; `DecodeSignal` notifications arrive
  through queued/auto connections. The binary and tabular models read
  `DecodeSignal` segment storage through raw pointers without the decode
  output mutex.
- Annotation export reads `GlobalSettings::Key_Dec_ExportFormat`; the
  decode trace reads `Key_Dec_AlwaysShowAllRows` and
  `Key_Dec_InitialStateConfigurable`.
- File dialogs start in the `MainWindow/SaveDirectory` setting.
- Dock views repaint through `ViewBase`'s delayed updater (at most 25 Hz);
  the decode trace through its own 1 s timer.
- Text exports use `QTextStream` without an explicit encoding, so the
  output encoding follows the Qt major version's default.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Annotation painting, row visibility | `DecodeTrace::paint_mid`, `draw_annotations` | none automated |
| Decode trace popup / channel assignment UI | `DecodeTrace::populate_popup_form`, `create_decoder_form` | none automated |
| Annotation export format | `DecodeTrace::export_annotations` | none automated |
| Hex view rendering, keys, save | `QHexView::paintEvent`, `keyPressEvent`, `decoder_binary::View::save_data` | none automated |
| Annotation table, CSV | `AnnotationCollectionModel::data`, `tabular_decoder::View::save_data_as_csv` | none automated |
| Decoder selection and auto-stacking | `SubWindow::on_item_activated` | none automated |

## Key behaviors

- `REQ-UX-9594fc13` - annotation row painting and row visibility rules.
- `REQ-UX-8aa0e632` - 1 Hz repaint throttle, decode trace colours.
- `REQ-UX-c47ee4b1` - expandable rows, show/hide rows and classes.
- `REQ-UX-b2ed0642` - annotation tooltip.
- `REQ-UX-3b12c021` - decode trace popup and Stack Decoder.
- `REQ-FUNC-0b908b40` - annotation export and its template.
- `REQ-UX-49a4d7c9` - copy, pause/resume, delete.
- `REQ-FUNC-7f4f2b36` - binary output hex dump view.
- `REQ-FUNC-1f3a3443` - hex view selection, copy, save formats.
- `REQ-FUNC-2ea5aa78` - annotation table columns and filtering.
- `REQ-FUNC-cf669a9c` - table view modes and navigation.
- `REQ-FUNC-b69d1856` - CSV save.
- `REQ-FUNC-b759fc0d` - decoder selector and auto-stacking.

## Files

- `05_Software/pulseview/pv/views/trace/decodetrace.cpp`, `decodetrace.hpp`
  - decode trace painting, row widgets, popup, menus, export.
- `05_Software/pulseview/pv/views/decoder_binary/view.cpp`, `view.hpp` -
  binary output dock view, decoder/class selection, save.
- `05_Software/pulseview/pv/views/decoder_binary/QHexView.cpp`,
  `QHexView.hpp` - hex dump widget, MIT-licensed third-party code adapted for PulseView.
- `05_Software/pulseview/pv/views/tabular_decoder/model.cpp`, `view.cpp`,
  `view.hpp` - annotation table model, filter proxy, dock view, CSV.
- `05_Software/pulseview/pv/subwindows/decoder_selector/subwindow.cpp`,
  `subwindow.hpp`, `model.cpp`, `item.cpp` - decoder selector.
- `05_Software/pulseview/pv/widgets/decodergroupbox.cpp`,
  `decodergroupbox.hpp` - per-decoder group box in the popup.
- `05_Software/pulseview/pv/widgets/decodermenu.cpp`, `decodermenu.hpp` -
  menu of stackable decoders.
