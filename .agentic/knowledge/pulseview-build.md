<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-build

## Routing

Pick this page for: PulseView's own CMake build - Qt 5/Qt 6 and
glibmm-2.4/2.68 selection, C++ standard, dependencies and minimum versions,
build options (`ENABLE_DECODE`, `ENABLE_TESTS`, `ENABLE_STACKTRACE`, ...),
version string and `config.h`, feature checks, Qt resource and translation
compilation, Windows static plugins, install rules, CPack, the unit-test
harness, Doxygen config and the upstream GitHub workflow stub.

Start at `05_Software/pulseview/CMakeLists.txt`; tests at
`05_Software/pulseview/test/CMakeLists.txt`.

Nearby: the project scripts that drive this build in containers
(`02_Tools/build/*.sh`, MXE patches) are `linux-build-tooling` and the
repository's build tooling; the manual build (`manual/CMakeLists.txt`) is
`pulseview-docs`; installed desktop files and the NSIS template are
`pulseview-platform-packaging`; what the resources contain is
`pulseview-resources`.

## Purpose and boundaries

One CMake project (`project(pulseview C CXX)`, CMake 2.8.12 to 3.31.5)
that builds the `pulseview` executable (a shared library on Android) from
the `pv/` sources, `main.cpp` and the Qt resources, with AUTOMOC. It finds
its dependencies through pkg-config (glib, glibmm, libsigrokcxx,
libsigrokdecode, optional gstreamermm/libsigrokflow, libsigrokandroidutils)
and CMake packages (Qt, Boost, Threads, Backtrace).

## Public interface

- Configure options: `DISABLE_WERROR`, `ENABLE_SIGNALS`,
  `ENABLE_STACKTRACE`, `ENABLE_DECODE`, `ENABLE_FLOW`, `ENABLE_TESTS`,
  `STATIC_PKGDEPS_LIBS`, `ENABLE_TS_UPDATE`.
- Generated `config.h`: `PV_TITLE`, `PV_BIN_NAME`, `PV_VERSION_MAJOR/MINOR/
  MICRO/SUFFIX`, `PV_VERSION_STRING`, `HAVE_UNALIGNED_LITTLE_ENDIAN_ACCESS`,
  `HAVE_SRD_SESSION_SEND_EOF`, `PV_GLIBMM_VERSION`.
- Compile definitions: `QT_NO_KEYWORDS` (use `Q_SIGNALS`/`Q_SLOTS`/
  `Q_EMIT`), `ENABLE_DECODE`, `ENABLE_SIGNALS`, `ENABLE_STACKTRACE`,
  `ENABLE_FLOW`, `BOOST_MATH_DISABLE_FLOAT128=1`, `-Wall -Wextra`.
- Targets: `pulseview`, `pulseview-test` (with `ENABLE_TESTS`), CTest test
  `test`, `package_source`.

## Invariants

- Source lists are explicit: a new `.cpp` must be added to
  `pulseview_SOURCES` in `CMakeLists.txt` and to `pulseview_TEST_SOURCES`
  in `test/CMakeLists.txt` (the test binary recompiles all application
  sources); decode-only files go in the `ENABLE_DECODE` blocks of both.
- `QT_NO_KEYWORDS` is global: code must not use bare `signals`, `slots`
  or `emit`.
- The Qt 5 branch is taken whenever Qt 5 Core is found, even if Qt 6 is
  also installed.
- The version suffix uses the git HEAD found from the source directory
  upwards; in this repository that is the enclosing repository's HEAD.
- `.qm` files are build outputs; only `.ts` sources are tracked.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Qt / glibmm selection, versions | `find_package(Qt5/Qt6)`, `pkg_check_modules(GLIBMM_2_4)` | configure log |
| Add a source file | `pulseview_SOURCES`, `pulseview_TEST_SOURCES` | build both targets |
| Version string | `PV_VERSION_STRING`, `git_describe` | configure log, `pulseview --version` |
| Install layout / packaging | `install(...)`, CPack block | `make install DESTDIR=...` |
| Unit-test harness | `test/CMakeLists.txt`, `test/test.cpp` | `ctest` |

## Key behaviors

- `REQ-PLAT-2fe989d6` - Qt 5 preferred, Qt 6 fallback.
- `REQ-PLAT-503c0ba4` - glibmm-2.4 preferred, glibmm-2.68 fallback.
- `REQ-PLAT-5f59bef1` - C++17/14/11 selection.
- `REQ-PLAT-f78de506` - required libraries and minimum versions.
- `REQ-PLAT-81809555` - options and defaults, Windows overrides.
- `REQ-PLAT-bcdcb335` - Windows static plugins, icon, no console.
- `REQ-PLAT-2d0386e8` - version string and `config.h`.
- `REQ-PLAT-c30fc7e7` - configure-time feature checks.
- `REQ-PLAT-e56de1da` - embedded resources and translations.
- `REQ-PLAT-7da46090` - install layout, NSIS template, source tarball.
- `REQ-TEST-442012b8` - unit-test executable and CTest registration.

## Files

- `05_Software/pulseview/CMakeLists.txt` - the build.
- `05_Software/pulseview/CMake/GetGitRevisionDescription.cmake`,
  `GetGitRevisionDescription.cmake.in` - git describe helpers (third-party
  CMake module).
- `05_Software/pulseview/CMake/memaccess.cmake` - unaligned access check.
- `05_Software/pulseview/config.h.in` - `config.h` template.
- `05_Software/pulseview/pulseview.qrc` - icons and themes resource list.
- `05_Software/pulseview/translations.qrc` - compiled translations list.
- `05_Software/pulseview/pulseviewico.rc` - Windows icon resource.
- `05_Software/pulseview/Doxyfile` - API docs into `doxy/` (HTML only).
- `05_Software/pulseview/.gitignore` - build outputs and generated files.
- `05_Software/pulseview/.github/workflows/build.yml` - upstream workflow
  delegating to `sigrokproject/sigrok-build`.
- `05_Software/pulseview/test/CMakeLists.txt` - test executable build.
- `05_Software/pulseview/test/test.cpp`, `test.hpp` - Boost.Test main and
  `QString` stream operator.
