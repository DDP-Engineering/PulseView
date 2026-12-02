<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-math-signal

## Routing

Pick this page for: math channels (`Math1`, `Math2`, ...), expression
symbols (`t`, `s`, `T`, signal names, `sample('name', n)`), expression
errors shown on the trace, the generation thread, the math trace popup and
the Math Expression Editor dialog.

Start at `05_Software/pulseview/pv/data/mathsignal.cpp`; the UI is
`pv/views/trace/mathsignal.cpp`. No automated test covers this component.

Nearby: the vendored ExprTk header is `pulseview-exprtk`; analog painting
inherited by the math trace is `pulseview-trace-signals`; the toolbar
button that creates a math signal is `pulseview-ui-dialogs`; saving the
generated-signal group is `pulseview-session`.

## Purpose and boundaries

A `data::MathSignal` is a generated (`MathChannel`) `SignalBase` with its own
`Analog` container. It compiles its expression with ExprTk, binds unknown
symbols to analog signals of the session by name, and fills one analog
segment per session segment on a background thread. The trace-side
`views::trace::MathSignal` is an `AnalogSignal` that adds the expression
field to the popup and hosts `MathEditDialog`.

## Public interface

- `pv::data::MathSignal(Session&)` - `get_expression`, `set_expression`
  (Qt property `expression`, signal `expression_changed`),
  `save_settings`, `restore_settings`; error text through
  `SignalBase::get_error_message` / `error_message_changed`.
- `pv::views::trace::MathSignal(Session&, shared_ptr<SignalBase>)` -
  `populate_popup_form`.
- `pv::views::trace::MathEditDialog(Session&, shared_ptr<data::MathSignal>,
  parent)` - `set_expr`; OK applies, Cancel restores.

## Invariants

- `pv/data/mathsignal.hpp` defines `exprtk_disable_rtl_io_file`,
  `exprtk_disable_rtl_vecops` and `exprtk_disable_caseinsensitivity`
  before including `pv/exprtk.hpp`; any other includer of ExprTk must use
  the same configuration to keep one definition of its templates.
- Only analog signals can be inputs; logic and decode signals are not
  resolvable names.
- Generation waits until the sample rate is not 1 Hz (the containers'
  default), so `t` is always in real seconds.
- A self-referencing expression drops the chunk size to one sample so
  `sample('MathN', s - 1)` sees the previous output.
- Input names are resolved once per compile; renaming an input requires the
  expression to be set again.

## Key behaviors

- `REQ-FUNC-534bf2d3` - math signals are generated analog signals `MathN`.
- `REQ-FUNC-4a7555b1` - expression symbols and `sample()`.
- `REQ-FUNC-f57a87aa` - error messages and no generation on error.
- `REQ-FUNC-af1ef3b4` - background generation per segment.
- `REQ-FUNC-bc4585dc` - restart on new expression or acquisition.
- `REQ-DATA-22f915b1` - saved math settings.
- `REQ-SEC-86f43761` - no ExprTk file I/O.
- `REQ-UX-e3d0ffb1` - inline edit with 2 s delay and reference dialog.

## Files

- `05_Software/pulseview/pv/data/mathsignal.cpp`, `mathsignal.hpp` -
  expression compile, symbol binding, generation thread, settings.
- `05_Software/pulseview/pv/views/trace/mathsignal.cpp`, `mathsignal.hpp` -
  math trace popup fields and `MathEditDialog`.
