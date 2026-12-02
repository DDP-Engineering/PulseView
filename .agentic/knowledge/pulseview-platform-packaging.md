<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-platform-packaging

## Routing

Pick this page for: PulseView's own platform integration files - the Linux
`.desktop` entry and AppStream metadata, the upstream NSIS Windows
installer template, and the Android port (firmware asset reader, Android
log forwarding, manifest and Ant build rules).

Start at `05_Software/pulseview/contrib/` for desktop and Windows files and
`05_Software/pulseview/android/` for Android. No automated test covers this
component.

Nearby: how CMake installs these files and configures the NSIS template is
`pulseview-build`; the project's delivered packages (AppImage, `.deb`,
Windows build) are produced by `02_Tools/` scripts described in
`linux-build-tooling` and the repository's build tooling, not by this
component.

## Purpose and boundaries

Upstream packaging inputs that travel with the PulseView source. The
desktop entry and AppStream file are installed by `make install`. The NSIS
template is configured into `contrib/pulseview_cross.nsi` with the version,
manual version, source dir and install prefix. The Android files are
compiled only when CMake's `ANDROID` is set, where `main.cpp` installs the
asset reader and log handler before libsigrok starts.

## Public interface

- `contrib/org.sigrok.PulseView.desktop` - desktop id
  `org.sigrok.PulseView`, MIME `application/vnd.sigrok.session`.
- `contrib/org.sigrok.PulseView.appdata.xml` - AppStream component.
- `contrib/pulseview_cross.nsi.in` - NSIS script template (`@...@`
  placeholders filled by CMake; includes `FileAssociation.nsh`).
- `pv::AndroidAssetReader` (`android/assetreader.*`) - `sigrok::ResourceReader`
  with `open`, `close`, `read`.
- `pv::AndroidLogHandler` (`android/loghandler.*`) -
  `install_callbacks`, `sr_callback`, `srd_callback`.
- `android/AndroidManifest.xml`, `custom_rules.xml`, `bundled_libs.xml.in`,
  `res/` - Ant-era Android project.

## Invariants

- The desktop entry and AppStream id must stay in step (`org.sigrok.PulseView`)
  and declare the same MIME type.
- The NSIS template copies files from the cross-build prefix by fixed name
  (e.g. `python34.dll`, `python34.zip`, `zadig.exe`); the prefix layout must
  match it for `makensis` to succeed.
- Android firmware lookup order: generic data location, then APK assets.
- Desktop and AppStream files are CC0-1.0; the NSIS template is GPL-3.0+.

## Key behaviors

- `REQ-PLAT-cbe261ac` - desktop entry and AppStream metadata.
- `REQ-PLAT-de4b4406` - NSIS installer contents, shortcuts, registry.
- `REQ-PLAT-321b1aed` - Android firmware lookup.
- `REQ-REL-a57b2c1e` - Android log forwarding.
- `REQ-PLAT-133a68a8` - Android package and bundled libraries.

## Files

- `05_Software/pulseview/contrib/org.sigrok.PulseView.desktop` - Linux
  desktop entry.
- `05_Software/pulseview/contrib/org.sigrok.PulseView.appdata.xml` -
  AppStream metadata.
- `05_Software/pulseview/contrib/pulseview_cross.nsi.in` - Windows installer
  template.
- `05_Software/pulseview/android/assetreader.cpp`, `assetreader.hpp` -
  firmware resource reader.
- `05_Software/pulseview/android/loghandler.cpp`, `loghandler.hpp` -
  Android log forwarding.
- `05_Software/pulseview/android/AndroidManifest.xml` - app manifest.
- `05_Software/pulseview/android/custom_rules.xml`,
  `bundled_libs.xml.in` - Ant build rules and bundled library list.
- `05_Software/pulseview/android/res/layout/splash.xml`,
  `res/values/libs.xml`, `res/values/strings-pv.xml` - Android resources.
