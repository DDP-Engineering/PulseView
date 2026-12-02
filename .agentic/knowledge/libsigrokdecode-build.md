<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-build

## Routing

Pick this page for: `configure.ac`, `Makefile.am`, `autogen.sh`,
`m4/sigrok.m4` macros (`SR_PKG_CHECK`, `SR_CHECK_COMPILE_FLAGS`, ...),
Python `-embed` detection, glib minimum, `--enable-irmp`, `make check`,
`make install` / `install-decoders`, `libsigrokdecode.pc`, `version.h`,
Doxygen, and the repository metadata files (README, HACKING, NEWS,
AUTHORS, COPYING).

- Start in `05_Software/libsigrokdecode/configure.ac` (detection) or
  `05_Software/libsigrokdecode/Makefile.am` (targets).
- Focused verification: the project build scripts
  `02_Tools/build/build_linux.sh` and `02_Tools/build/build_windows_mxe.sh`
  (`--offline --clean`); there is no in-repository build test.
- Nearby: how the project builds and packages the whole stack belongs to
  `linux-build-tooling` and the Windows build in `02_Tools/build/`; the C
  sources the build compiles belong to `libsigrokdecode-engine` and
  `libsigrokdecode-python-api`; `irmp/` to `libsigrokdecode-irmp`.

## Purpose and boundaries

This component turns the source tree into `libsigrokdecode` (shared or
static), the optional `libirmp`, the public headers including the generated
`version.h`, the `libsigrokdecode.pc` pkg-config file, and the installed
decoder tree. It decides which Python the library embeds. The project-level
scripts in `02_Tools/build/` drive it; they are not part of this component.

## Public interface

- `./autogen.sh` -> `autoreconf --force --install`.
- `./configure` options: standard autotools, `--enable-irmp` /
  `--disable-irmp`, `--enable-warnings=...` (`SR_ARG_ENABLE_WARNINGS`),
  `PYTHON3=` interpreter for `make install`.
- `make` targets: `libsigrokdecode.la`, `libirmp.la` (when `WITH_IRMP`),
  `check` (runs `tests/main` when `HAVE_CHECK`), `install` (with the
  `install-decoders` hook), `dist` (copies decoders via `install-decoders`),
  `ChangeLog` from `git log`.
- `libsigrokdecode.pc`: `Requires: glib-2.0`, `Requires.private:` the
  selected Python module, `decodersdir=${pkgdatadir}/decoders`.
- `version.h` macros `SRD_PACKAGE_VERSION_*` (0.6.0) and
  `SRD_LIB_VERSION_*` (libtool 4:0:0).
- `tools/install-decoders -i <src> -o <dst>`.

## Invariants

- Python is required: configure stops without one (REQ-PLAT-ce9167c7).
  The probe list ends at `python-3.12-embed`; newer Pythons are reached
  through `python3-embed` or `python3 >= 3.2` (the Windows build writes its
  own `python3.pc` for this, `build_windows_mxe.sh:360-366`).
- `PYTHON3` for `make install` is searched as `python3.8` ... `python3.2`,
  then `python3`.
- glib-2.0 >= 2.34 is required; libm is linked for Python.
- C99 and `-fvisibility=hidden` are enabled when the compiler accepts them;
  only `SRD_API` symbols are exported.
- `DECODERS_DIR` is compiled in only for non-Windows hosts
  (REQ-PLAT-1defad6c).
- Only `.py` files and `config` `extra-install` files are installed per
  decoder directory (REQ-PLAT-94208ca4).

## Key behaviors

- `REQ-PLAT-ce9167c7` — embedded Python chosen by pkg-config probe order.
- `REQ-PLAT-94208ca4` — decoder install copies `.py` and declared extras only.
- `REQ-PLAT-1defad6c` — `DECODERS_DIR` on non-Windows hosts only.
- `REQ-PLAT-ab53a670` — `libirmp` built by default.
- `REQ-PLAT-fe3980e4` — unit tests built and run only with Check.
- `REQ-PLAT-537f1db4` (related, owned by the Windows build) — Windows Python
  from pinned offline artifacts.
- `REQ-PLAT-1fe3f024` (related, owned by `02_Tools/upstream/upstreams.lock.toml`)
  — this tree is recorded as a `modified-vendor-tree`.
- The configure summary prints package and library versions, compiler,
  flags, detected libraries and the IRMP setting (no req).

## Files

- `configure.ac` — package version, Python/Check/glib detection, compiler
  flags, IRMP switch, summary.
- `Makefile.am` — library, libirmp, headers, pkg-config, tests, install and dist hooks.
- `autogen.sh` — bootstrap. `m4/sigrok.m4` — shared sigrok autoconf macros.
- `libsigrokdecode.pc.in` — pkg-config template. `version.h.in` — version macro template.
- `tools/install-decoders` — Python script that installs decoder files.
- `Doxyfile` — C API documentation config. `contrib/sigrok-logo-notext.png` — Doxygen logo.
- `README`, `HACKING`, `NEWS`, `AUTHORS`, `COPYING` (GPL-3.0) — upstream documentation and licence.
- `.gitignore`, `.gitattributes` — upstream repository metadata.
