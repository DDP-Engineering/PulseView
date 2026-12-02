<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-trace-view

## Routing

Pick this page for: the main trace view and its framework - zoom, scroll,
pan, zoom-to-fit, sticky scrolling, focus on range, time units and zero
point, segment display modes, the ruler (ticks, labels, hover arrow,
context menu), the header (labels, drag, Group/Ungroup), cursors and their
readout, flags, trigger markers, snapping, trace labels/backgrounds/hover
marker/popup, the Standard Trace View toolbar, `ViewBase`, and saved view
state.

Start at `05_Software/pulseview/pv/views/trace/view.cpp`; ruler work at
`pv/views/trace/ruler.cpp`; time items at `cursorpair.cpp`/`flag.cpp`.
Focused test: `05_Software/pulseview/test/view/ruler.cpp` (`RulerTest`).

Nearby: how individual logic/analog traces paint is
`pulseview-trace-signals`; decode traces are `pulseview-decoder-views`;
math traces are `pulseview-math-signal`; main-window docking and the
shortcuts that flip view settings are `pulseview-app-shell`; reusable
popups and spin boxes are `pulseview-ui-widgets`.

## Purpose and boundaries

`View` is a `ViewBase` holding a scroll area with a `Viewport`, a `Ruler`
and a `Header` (both `MarginWidget`s), and owns the tree of
`TraceTreeItem`s (traces and `TraceGroup`s) plus the time items (cursor
pair, flags, trigger markers). It maps time to pixels (`scale` seconds per
pixel, `offset`), handles all mouse/keyboard navigation, persists its state
in the session setup, and publishes the main view range and pointer sample
as metadata objects. `ViewBase` is the base of all dock views and throttles
data-driven redraws.

## Public interface

- `views::ViewBase` - `get_type` (`ViewTypeTrace`,
  `ViewTypeDecoderBinary`, `ViewTypeTabularDecoder`), signal-base and
  decode-signal registration, `save_settings`/`restore_settings`,
  `focus_on_range`, slots `trigger_event`, `signals_changed`,
  `capture_state_updated`, `on_new_segment`, `on_segment_completed`,
  `perform_delayed_view_update`; `MaxViewAutoUpdateRate` = 25.
- `views::trace::View` - `scale`, `offset`, `ruler_offset`,
  `set_zero_position`, `reset_zero_position`, `zoom`, `zoom_fit`,
  `focus_on_range`, `set_scale_offset`, `segment_display_mode`,
  `set_segment_display_mode`, `current_segment`, `show_cursors`,
  `set_cursors`, `center_cursors`, `cursors`, `add_flag`, `remove_flag`,
  `time_items`, `get_nearest_level_change`, `get_time_extents`,
  tick queries; signals `scale_changed`, `offset_changed`,
  `segment_changed`, `segment_display_mode_changed`,
  `cursor_state_changed`, `always_zoom_to_fit_changed`, ...
- `Ruler::calculate_tick_positions` (static, tested),
  `Ruler::format_time_with_distance`.
- `Trace` (base of all traces) - `SegmentDisplayMode`, label painting,
  popup with Name and Color, `paint_error`, `paint_hover_marker`.
- `TimeItem` -> `TimeMarker` -> `Cursor`, `Flag`; `CursorPair`;
  `TriggerMarker`.
- `StandardBar` - zoom actions, Zoom to Fit (F), Show Cursors (C), segment
  mode button and segment spin box.
- Saved keys: `scale`, `v_offset`, `splitter_state`,
  `segment_display_mode`, `offset`, `zero_offset`, one group per signal.

## Invariants

- GUI thread only; data notifications reach views as Qt signals and are
  coalesced by 40 ms single-shot timers.
- `scale_` is always positive; user zoom paths clamp it to
  [1e-14, 1e9] s/px.
- Ruler time = `offset + zero_offset`; time items store absolute times.
- Item vertical offsets are relative to the owning group; `set_owner`
  converts between frames, and `add_child_item` requires an ownerless
  item.
- Header and ruler selections are mutually exclusive.
- Cursors, flags, time unit and trigger markers are part of the session
  setup only through `Session::save_setup` (`pulseview-session`), not the
  view's own keys.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Tick placement / labels | `Ruler::calculate_tick_positions`, `View::calculate_tick_spacing`, `Ruler::format_time_with_distance` | `test/view/ruler.cpp` |
| Zoom, scroll, fit, follow | `View::set_zoom`, `zoom_fit`, `Viewport::wheelEvent`, `View::capture_state_updated` | none automated |
| Cursors and readout | `CursorPair::format_string`, `paint_label` | none automated |
| Flags, markers, zero point | `View::add_flag`, `Flag`, `View::set_zero_position` | none automated |
| Trace ordering, groups, drag | `View::signals_changed`, `Header::on_group`, `TraceTreeItemOwner::restack_items` | none automated |
| Saved view state | `View::save_settings`, `restore_settings` | none automated |
| Segment modes / toolbar | `View::set_segment_display_mode`, `StandardBar` | none automated |

## Key behaviors

- `REQ-FUNC-4a88213c` - ruler tick positions (tested).
- `REQ-UX-32467934` - tick spacing and label format.
- `REQ-FUNC-eb4c5947` - zoom inputs and limits.
- `REQ-FUNC-6ebcbb29` - scroll and pan inputs.
- `REQ-FUNC-43aa576c` - zoom to fit, follow during acquisition.
- `REQ-FUNC-7fdef757` - focus on a sample range.
- `REQ-FUNC-6827313e` - user zero point and trigger markers.
- `REQ-FUNC-fddd9fc6` - segment display modes and segment selection.
- `REQ-FUNC-56534209` - cursor pair and readout.
- `REQ-FUNC-bf5c74cd` - flags.
- `REQ-FUNC-90ed4558` - snapping to edges.
- `REQ-UX-71741cc7` - drag, group, ungroup traces.
- `REQ-UX-0c8e3c1d` - trace labels, backgrounds, hover marker, popup.
- `REQ-DATA-635a7d2a` - saved view state.
- `REQ-FUNC-029cb001` - main view range and pointer metadata.
- `REQ-REL-018f3d42` - 25 Hz redraw limit.

## Files

- `05_Software/pulseview/pv/views/viewbase.cpp`, `viewbase.hpp` - base of
  all dock views, update throttling.
- `05_Software/pulseview/pv/views/trace/view.cpp`, `view.hpp` - the trace
  view: scale/offset, navigation, segments, time items, persistence.
- `05_Software/pulseview/pv/views/trace/viewport.cpp`, `viewport.hpp` -
  painting area, wheel/touch/double-click input.
- `05_Software/pulseview/pv/views/trace/viewwidget.cpp`, `viewwidget.hpp` -
  shared selection and drag handling.
- `05_Software/pulseview/pv/views/trace/ruler.cpp`, `ruler.hpp` - time
  ruler, ticks, menu.
- `05_Software/pulseview/pv/views/trace/header.cpp`, `header.hpp` - trace
  label column, grouping.
- `05_Software/pulseview/pv/views/trace/marginwidget.cpp`,
  `marginwidget.hpp` - common ruler/header behaviour, popups.
- `05_Software/pulseview/pv/views/trace/viewitem.cpp`, `viewitem.hpp`,
  `viewitemiterator.hpp`, `viewitemowner.cpp`, `viewitemowner.hpp`,
  `viewitempaintparams.cpp`, `viewitempaintparams.hpp` - item model and
  paint parameters.
- `05_Software/pulseview/pv/views/trace/tracetreeitem.cpp`,
  `tracetreeitem.hpp`, `tracetreeitemowner.cpp`, `tracetreeitemowner.hpp`,
  `tracegroup.cpp`, `tracegroup.hpp` - trace tree and groups.
- `05_Software/pulseview/pv/views/trace/trace.cpp`, `trace.hpp` - trace
  base class.
- `05_Software/pulseview/pv/views/trace/tracepalette.cpp`,
  `tracepalette.hpp` - 32-colour palette.
- `05_Software/pulseview/pv/views/trace/standardbar.cpp`,
  `standardbar.hpp` - Standard Trace View toolbar.
- `05_Software/pulseview/pv/views/trace/cursor.cpp`, `cursor.hpp`,
  `cursorpair.cpp`, `cursorpair.hpp`, `flag.cpp`, `flag.hpp`,
  `timeitem.cpp`, `timeitem.hpp`, `timemarker.cpp`, `timemarker.hpp`,
  `triggermarker.cpp`, `triggermarker.hpp` - time items.
- `05_Software/pulseview/test/view/ruler.cpp` - `RulerTest`: three
  `calculate_tick_positions` cases (major/minor positions and labels).
