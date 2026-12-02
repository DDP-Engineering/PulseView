<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-resources

Knowledge page only; no requirements are kept for these assets (parent
RULING-004). The behaviour that uses them is specified elsewhere: theme
switching in `pulseview-app-shell` (`REQ-UX-908cd46d`), language switching
in `pulseview-app-shell` (`REQ-UX-2c70046c`), resource embedding in
`pulseview-build` (`REQ-PLAT-e56de1da`).

## Routing

Pick this page for: toolbar, trace and decoder icons; the two dark theme
style sheets and their images; the `.ts` translation sources (German,
Mexican Spanish, Japanese, Simplified Chinese).

Assets live in `05_Software/pulseview/icons/`, `themes/` and `l10n/`. No
test covers them.

Nearby: which icon or theme a widget uses is decided by its code in the
owning component; the resource lists (`pulseview.qrc`,
`translations.qrc`) and `.ts` -> `.qm` compilation are `pulseview-build`.

## Purpose and boundaries

Static assets compiled into the executable as Qt resources. Icons are
addressed as `:/icons/<file>`, theme sheets as
`:/themes/qdarkstyle/style.qss` and `:/themes/darkstyle/darkstyle.qss`
(each referencing images under its own directory), translations as
`:/l10n/<lang>.qm` built from the `.ts` sources.

## Public interface

- `icons/` - 46 files (PNG and SVG). All are listed in `pulseview.qrc`
  except `pulseview.ico`, which is used only by the Windows executable
  resource (`pulseviewico.rc`) and the NSIS installer.
- `themes/qdarkstyle/style.qss` + `rc/*.png` - "QDarkStyleSheet" theme.
- `themes/darkstyle/darkstyle.qss` + `icon_*.png` - "DarkStyle" theme.
- `l10n/de.ts`, `es_MX.ts`, `ja_jp.ts`, `zh_cn.ts` - Qt Linguist sources;
  the language code is the file name stem, and translator credits are
  hard-coded in `Application::get_language_editors`.

## Invariants

- An icon or theme image must be listed in `pulseview.qrc` to be reachable
  at run time; `.qm` files are generated and never tracked.
- A new translation needs both the `.ts` file and an entry in
  `translations.qrc`; `Application::get_languages` lists whatever `.qm`
  files are embedded.
- Theme names and resource paths are fixed in `pv::Themes`
  (`pv/globalsettings.cpp`); the settings store the theme index, so the
  order must not change.
- Translation state (message counts from the `.ts` files, 2026-12-02):
  `de` 305 messages (17 obsolete), `es_MX` 405 (4 obsolete), `ja_jp` 399
  (79 unfinished), `zh_cn` 400 (90 unfinished).

## Key behaviors

- None of their own (see the requirements named at the top).

## Files

- `05_Software/pulseview/icons/*` - 46 application, toolbar, trigger,
  decoder and status icons.
- `05_Software/pulseview/themes/qdarkstyle/style.qss`,
  `themes/qdarkstyle/rc/*.png` - QDarkStyleSheet theme (third-party style
  sheet, adapted).
- `05_Software/pulseview/themes/darkstyle/darkstyle.qss`,
  `themes/darkstyle/icon_*.png` - DarkStyle theme (third-party style sheet,
  adapted).
- `05_Software/pulseview/l10n/de.ts`, `es_MX.ts`, `ja_jp.ts`, `zh_cn.ts` -
  translation sources.
