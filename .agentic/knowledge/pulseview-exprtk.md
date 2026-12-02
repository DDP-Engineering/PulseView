<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-exprtk

Boundary page for a vendored third-party header. It is not adopted line by
line and carries no requirements; the behaviour PulseView relies on is
specified in `pulseview-math-signal`.

## Routing

Pick this page for: the ExprTk library itself (`exprtk::parser`,
`exprtk::expression`, `exprtk::symbol_table`, `igeneric_function`), its
version, licence, configuration macros and build cost. Changes to how math
channels use it belong to `pulseview-math-signal`
(`05_Software/pulseview/pv/data/mathsignal.*`).

No test in the repository exercises ExprTk directly.

## Purpose and boundaries

`05_Software/pulseview/pv/exprtk.hpp` is Arash Partow's C++ Mathematical
Expression Toolkit Library, a single header of about 39,000 lines under the
MIT licence, copied unmodified into the tree. Its `exprtk::information`
block identifies the copy as version
`2.7182818284590452353602874713526624977572470936999595749` dated
`20200101`. PulseView owns only the decision to vendor it and the
configuration it is compiled with.

## Public interface

Two translation units include it:

- `pv/data/mathsignal.hpp` - defines `exprtk_disable_rtl_io_file`,
  `exprtk_disable_rtl_vecops` and `exprtk_disable_caseinsensitivity`, then
  includes the header; `pv/data/mathsignal.cpp` uses `symbol_table`,
  `expression`, `parser` with the unknown-symbol resolver, and an
  `igeneric_function` (`sample`).
- `pv/application.cpp` - includes the header directly, only to report
  `exprtk::information::date` in the version inventory.

## Invariants

- The header is third-party code: do not edit it in place; replace it as a
  whole from upstream and record the new version and date here.
- Every includer must define the same `exprtk_*` configuration macros before
  inclusion, so all translation units see one definition of its templates.
- It is listed in `pulseview_HEADERS` (and the test header list) in CMake,
  which is the list passed to Qt's moc although ExprTk has no `QObject`.
- On Windows (MXE) the build adds `-Wa,-mbig-obj -O3` globally, which
  object files using ExprTk need for their section count.

## Key behaviors

- None of its own. Math-channel behaviour is `REQ-FUNC-4a7555b1`,
  `REQ-FUNC-f57a87aa` and `REQ-SEC-86f43761` in `pulseview-math-signal`.

## Files

- `05_Software/pulseview/pv/exprtk.hpp` - vendored ExprTk (MIT), 39,052
  lines.
