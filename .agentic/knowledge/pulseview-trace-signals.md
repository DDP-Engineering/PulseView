<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-trace-signals

## Routing

Pick this page for: how logic and analog channels are drawn in the trace
view (levels, edges, sampling points, high-area fill, analog grid, V/div,
envelope, autoranging, threshold shading), the per-trace popup (name,
colour, trace height, divisions, resolution, conversion, display type,
per-channel trigger), and the trace header's Disable/Remove action.

Start at `05_Software/pulseview/pv/views/trace/logicsignal.cpp` or
`pv/views/trace/analogsignal.cpp`; shared parts are in
`pv/views/trace/signal.cpp`. No automated test covers this component.

Nearby: the view, ruler, header, cursors and the `Trace` base class are
`pulseview-trace-view`; the data being painted (segments, edges,
envelopes, conversion) is `pulseview-signal-data`; math traces extend the
analog trace in `pulseview-math-signal`; decode traces are
`pulseview-decoder-views`.

## Purpose and boundaries

`Signal` is the `Trace` for a `data::SignalBase` and adds name/colour
editing and disable/remove. `LogicSignal` paints logic edges from
`LogicSegment::get_subsampled_edges` and edits the per-channel trigger.
`AnalogSignal` derives from `LogicSignal` so it can also paint the converted
logic trace; it paints the analog waveform or its min/max envelope and owns
the vertical scale. Painting runs on the GUI thread.

## Public interface

- `pv::views::trace::Signal(Session&, shared_ptr<SignalBase>)` - `base`,
  `enabled`, `set_name`, `save_settings`/`restore_settings` (map of
  per-trace keys), `populate_popup_form`, `create_header_context_menu`,
  `delete_pressed`.
- `LogicSignal` - `paint_mid`, `paint_fore`, `v_extents`,
  `get_nearest_level_changes`, trigger actions; constants `EdgeColor`,
  `HighColor`, `LowColor`, `Oversampling`.
- `AnalogSignal` - `paint_back`/`paint_mid`/`paint_fore`, `paint_grid`,
  `perform_autoranging`, `hover_point_changed`,
  `get_nearest_level_changes` (converted trace); constants
  `EnvelopeThreshold` (64), `MaximumVDivs` (10), scale indices -6..9.
- Saved keys: `trace_height`; analog adds `pos_vdivs`, `neg_vdivs`,
  `scale_index`, `display_type`, `autoranging`, `div_height`.

## Invariants

- Vertical resolution follows `get_resolution(i)` = 1-2-5 series with
  index 0 = 1 V/div; the popup lists indices -6..9 (0.01..1000).
- At least one vertical division always exists; showing the converted
  trace forces one positive and one negative division.
- Settings changes arrive through `on_setting_changed` (GlobalSettings
  handler); traces cache those values.
- Units are always shown as volts.

## Key behaviors

- `REQ-UX-84d41303` - logic trace colours, edges, sampling points, fill.
- `REQ-UX-70a8dca5` - logic trace height.
- `REQ-FUNC-78e21028` - per-channel trigger.
- `REQ-UX-bc71ec5c` - analog grid, polyline/envelope, V/div text.
- `REQ-FUNC-8904fd70` - autoranging and manual scale.
- `REQ-FUNC-98314a02` - conversion controls and threshold shading.
- `REQ-DATA-4b363465` - saved analog display settings.
- `REQ-UX-f86cee81` - name list, colour, Disable/Remove.
- `REQ-FUNC-02dcf969` - segment chosen by display mode.

## Files

- `05_Software/pulseview/pv/views/trace/signal.cpp`, `signal.hpp` - common
  signal trace, name suggestions, disable/remove.
- `05_Software/pulseview/pv/views/trace/logicsignal.cpp`, `logicsignal.hpp`
  - logic painting, trace height, trigger editing.
- `05_Software/pulseview/pv/views/trace/analogsignal.cpp`,
  `analogsignal.hpp` - analog painting, scale, autoranging, conversion UI.
