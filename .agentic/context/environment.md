<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->


# Environment guide

## Toolchain

- Windows target: MXE cross-toolchain in the `mingw` builder image (gcc
  11.5.0, Qt 5.15.19, glib held at 2.89.1, glibmm 2.66.2 with the
  `glibmm-2.4` API, Boost 1.92), with CPython 3.13.15 embedded. The Windows
  build satisfies libsigrokdecode's Python probe with a hand-written
  `python3.pc`.
- Linux targets: Ubuntu 22.04 builder for the AppImages (x86_64 and aarch64,
  glibc 2.35 floor); Ubuntu 24.04 container for the thin tarball.
- C99 for libsigrok, libsigrokdecode and sigrok-cli (autotools); C++17 for
  PulseView and libsigrokcxx (CMake for PulseView).

## Setup

Restore or build the builder images with
`02_Tools/bootstrap/ensure_build_environment.sh`; check the host with
`02_Tools/bootstrap/check_host.sh` or `check_host.ps1`. The container engine
runs in WSL on Windows hosts.

## Configuration and services

None at runtime. Builds read pins from `02_Tools/upstream/upstreams.lock.toml`.

## Readiness checks

`02_Tools/bootstrap/check_host.sh` / `check_host.ps1`.

## Build and run

- Windows: `bash 02_Tools/build/build_windows_mxe.sh --stage`.
- Linux: `02_Tools/build/build_appimage.sh` and `build_linux.sh`
  (`--arch aarch64` for Raspberry Pi).
- Full delivery set from Windows: `02_Tools/build/build_delivery_set.ps1`.

## Verification

`bash 02_Tools/test/run_tests.sh` (or `run_tests.ps1`) runs the artifact
tests; exit code 77 means skipped. The upstream unit suites - PulseView's
`test/`, libsigrok's and libsigrokdecode's Check suites under `tests/` - are
not built or run by any `02_Tools` script. Driver behavior is verified on the
bench; only the two first-party drivers have bench hardware here.

## Platform details

The Windows build is statically linked; its only non-system DLL import is
`python313.dll`, shipped beside it.

## Authoritative references

- `01_Documentation/Environment_Setup.md` - prerequisites and host roles.
- `01_Documentation/Testing.md` - what each test asserts.
- `02_Tools/build/STATUS.md` - which build scripts are verified, and how.
