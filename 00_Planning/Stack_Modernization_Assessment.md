<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE-PolyForm.txt file for full license details. SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# Stack Modernization Assessment

Assessed 2026-12-02 against `master` at `7f49634`. This is an assessment, not
an accepted plan: nothing below has been started, and the version facts are a
snapshot that will drift.

The question: are the languages and libraries under `05_Software/` too old,
and what are the options - upgrade in place, or an agent-driven rewrite in
another language?

Short answer: the concern is partly right. The code itself is not the
problem. Two specific dependencies (Qt 5 and the `glibmm-2.4` ABI) and the
pace of the upstream project are.

## What is in 05_Software

Line counts are `*.c`, `*.h`, `*.cpp`, `*.hpp` and `*.py` files.

| Component | Size | Language | State in this fork |
|---|---|---|---|
| `libsigrok` | ~185k lines, ~115k of them drivers (89 hardware directories) | C99, autotools | Two first-party drivers (`hantek-dso3062l`, `atk-dl16`, ~5k lines), bench-verified |
| `libsigrokdecode` | ~16k engine + ~48k decoders | C + Python | Six decoders imported from ATK-Logic (100BASE-FX stack) |
| `pulseview` | ~82k lines | C++17, Qt, Boost | Identical to upstream: no commit has touched it since `08ebc9e` folded it into the tree |
| `sigrok-cli`, `libserialport`, `libusb` | ~50k lines | C | `libusb` carries the WinUSB RAW_IO patch |
| `protocol_probe` | ~2k lines | Python | First party |

## Versions that actually ship

Taken from `02_Tools/build/STATUS.md`, the builder Dockerfiles and the
vendored build files.

| Dependency | Version | Verdict |
|---|---|---|
| Qt | 5.15.19 | **Main risk.** Open-source Qt 5 support ended in 2023; continued fixes depend on MXE and the KDE patch collection. |
| glibmm | 2.66.2 (`glibmm-2.4` ABI) | **Second risk.** Unmaintained in MXE; it is the reason glib is held at 2.89.1 (see the glibmm gap in `STATUS.md`). |
| Python | 3.13.15 on Windows; the Ubuntu 22.04 system Python in the AppImage | Minor. `libsigrokdecode/configure.ac` only probes `-embed` variants up to 3.12. |
| Boost | 1.92 | Fine. Usage is light: `optional`, `serialization`, `multiprecision`, one `filesystem`. |
| C++17, C99, libusb 1.0.30 | - | Fine. |
| gcc 11.5 (MXE), CMake minimum 2.8.12 | - | Old but adequate. |

### Upstream activity

Checked on GitHub on the assessment date. The last tagged releases are
PulseView 0.4.2 (2020) and libsigrok 0.5.2 (2019). `master` moves
sporadically: the newest commits were November 2025 in libsigrok and PulseView
and October 2024 in libsigrokdecode. The pinned PulseView and libsigrokdecode
commits are zero commits behind upstream `master`, so there is nothing to
catch up on. The upstream is effectively in maintenance mode; modernization
will not come from there.

## Observations that shape the options

- **PulseView already builds against both Qt 5 and Qt 6.** `CMakeLists.txt`
  falls back to Qt 6.2+ when Qt 5 is absent, and every Qt 5-only API
  (`QRegExp`, `QDesktopWidget`) sits behind `#if QT_VERSION >= 6` branches -
  for example `pv/data/decodesignal.cpp:312`. Moving to Qt 6 is mostly a
  toolchain change, not a source change.
- **The Qt 6 branches are not exactly equivalent.** Where Qt 5 uses
  `QRegExp::exactMatch()`, the Qt 6 branch uses
  `QRegularExpression::match().hasMatch()`, which accepts partial matches
  (`pv/views/trace/analogsignal.cpp`, `pv/widgets/timestampspinbox.cpp`). A
  Qt 6 move should anchor these patterns with
  `QRegularExpression::anchoredPattern`.
- **Both `configure` scripts already accept `glibmm-2.68`.** libsigrok and
  PulseView prefer `glibmm-2.4` but fall back to `glibmm-2.68` (with
  `sigc++-3`), so the newer ABI is a dependency swap, not a port.
- **The most valuable assets are not the GUI.** They are the Python decoder
  API - a de facto standard also used by DSView and ATK-Logic - and the two
  drivers whose behaviour is backed by bench evidence.

## Options

### A. Modernize in place - recommended first step

Low risk; weeks, not months.

1. **Qt 5 -> Qt 6.** MXE `qt6-*` packages for Windows. Ubuntu 22.04 only
   ships Qt 6.2, so the AppImage builder probably needs its own Qt 6 build to
   keep the glibc 2.35 floor. Fix the anchoring difference above.
2. **`glibmm-2.4` -> `glibmm-2.68` + `sigc++-3`.** Removes the glib hold.
3. **Python.** Add `python-3.13-embed` and `python-3.14-embed` to
   `libsigrokdecode/configure.ac`. The single `PyEval_InitThreads` call
   (`srd.c:311`) is already guarded by `PY_VERSION_HEX < 0x03090000`, so it
   needs no change.
4. **Boost (optional).** `boost::optional` -> `std::optional`,
   `boost::filesystem` -> `std::filesystem`. Leaves Boost close to
   `serialization` only.

Each step is a builder-image change and goes through the existing builder
lifecycle (`Builder_Environment_Lifecycle_Improvement_Plan.md`) and the
delivery verification in `02_Tools/build/`.

### B. Keep the engine, replace only the GUI

Keep `libsigrok` and `libsigrokdecode` in C/Python; write a new front end in
Qt 6/QML, Rust (egui or Slint) or web technology (Tauri). Worth it only if
there are UX goals PulseView cannot meet. The GUI is the one layer where a
rewrite yields a visible gain and can be verified without hardware.

### C. Full rewrite, including agent-driven (for example Rust)

Not recommended. An agent can generate ~330k lines; the bottleneck is
verifying them:

- Of the 89 hardware directories, only the two first-party drivers can be
  verified on the bench here. The rest would be dropped or shipped
  unverified, which contradicts the project rule that claims carry their
  evidence.
- All existing evidence - bench verification, decode tests, offline builds -
  would have to be re-established from zero.

If a rewrite happens anyway, the realistic shape is a new core supporting
**only the instruments on the bench**, loading the existing Python decoders
(for example through PyO3) to keep the decoder ecosystem. That is a new
project, not a conversion.

### Adjacent option, not yet evaluated

For the Hantek oscilloscope specifically, ngscopeclient / libscopehal (C++17,
Vulkan) is a modern oscilloscope ecosystem. A driver there might be worth
more than a new GUI here. Its fit for the DSO-3062L's USB protocol has not
been checked.

## Recommendation

Do option A first, starting with Qt 6: it addresses the only dependency that
is genuinely out of support. Decide between B and C afterwards, driven by UX
goals rather than by the age of the language.
