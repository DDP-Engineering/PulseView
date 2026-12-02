<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->


# Project profile

## Purpose and users

A fork of the whole sigrok stack - libsigrok, libsigrokdecode, PulseView,
sigrok-cli and their transport libraries - that adds support for the Hantek
DSO-3062L mixed-signal oscilloscope and the ALIENTEK ATK-DL16 logic analyzer
and ships one PulseView build for Windows x86_64, Linux x86_64 and Raspberry
Pi 4/5 (aarch64). Users are bench engineers capturing and decoding signals
from those instruments.

## Product responsibilities

- `05_Software/libsigrok`: acquisition library; 89 driver directories, two
  of them first-party (`hantek-dso3062l`, `atk-dl16`), plus the libsigrokcxx
  C++ binding PulseView links against.
- `05_Software/libsigrokdecode`: decoder engine embedding CPython; 137
  decoders - upstream commit `71f45144` plus six imported from ATK-Logic (the
  100BASE-FX chain `nrzi`, `4b5b`, `ethernet`, `arp`, `ipv4`, `udp`).
- `05_Software/pulseview`: the Qt GUI, 0.5.0, unmodified from upstream.
- `05_Software/sigrok-cli`: CLI frontend that drives every decode test.
- `02_Tools/`: builder images, build and packaging drivers, tests.

## Supported operation

Five delivered packages in `07_Delivery/`: a statically linked Windows ZIP, a
thin Linux tarball, x86_64 and aarch64 AppImages, and an arm64 Debian package.

## Established constraints

- libsigrok has no runtime plugin ABI; a driver means rebuilding libsigrok
  and, on Windows, PulseView.
- The stack is carried as plain files, not submodules; `05_Software` is not
  re-vendorable without losing work (`02_Tools/upstream/upstreams.lock.toml`).
- Builds run in pinned container builders and must work offline from the
  archived builder images.

## Implementation orientation

Every file of `pulseview`, `libsigrok` and `libsigrokdecode` has a component
knowledge page: `python .agentic/aegis.py components` lists them, prefixed
`pulseview-`, `libsigrok-` and `libsigrokdecode-`. Build tooling is
`linux-build-tooling`. The other trees in `05_Software/` are not adopted.

## Authoritative references

- `README.md`, `00_Planning/Overview.md` - project scope and current state.
- `02_Tools/build/STATUS.md` - build verification ledger.
- `04_HardwareDocu/<device>/` - recovered wire protocols.
- `01_Documentation/Code_Style.md`, `01_Documentation/Testing.md`.
