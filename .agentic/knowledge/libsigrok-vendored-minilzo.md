<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# libsigrok-vendored-minilzo

Boundary page for third-party code. It records what the vendored copy is, who
uses it and how it is built; the code itself is not adopted line by line and
carries no project requirements. Paths below are relative to
`05_Software/libsigrok/`.

## Routing

- Signals: LZO, miniLZO, `lzo1x_decompress_safe`, `lzo_init`, LZO version in
  build info, upgrading or replacing the vendored compressor.
- First entry point: `src/minilzo/minilzo.h` (public API, version macro).
- Focused tests: none in `tests/`; upstream `src/minilzo/testmini.c` is shipped
  but not built.
- Look-alikes elsewhere: decoding Asix `.stf` files ->
  `libsigrok-input-formats`; library initialization and build-info strings ->
  `libsigrok-core-api`.

## Purpose and boundaries

`src/minilzo/` is a vendored copy of miniLZO 2.10 (01 Mar 2017) by
Markus F.X.J. Oberhumer, the single-file subset of LZO that provides the
LZO1X-1 compressor and the standard and safe LZO1X decompressors
(`src/minilzo/README.LZO`, `src/minilzo/lzoconf.h:32-34`). It is licensed
GPL-2.0-or-later (`src/minilzo/COPYING`), and its README requires shipping
`README.LZO` with the project. libsigrok links it into `libsigrok` as support
code; it has no libsigrok-specific changes known to this page (UNKNOWN: no
upstream baseline is available here to diff against).

## Public interface

- Used by libsigrok:
  - `lzo_init()` — called once from `sr_init`; a failure makes `sr_init`
    return `SR_ERR` (`src/backend.c:608-613`).
  - `lzo_version_string()` — reported as the `minilzo` entry of
    `sr_buildinfo_libs_get` (`src/backend.c:150-151`).
  - `lzo1x_decompress_safe()` — decompresses Asix Sigma Test File records in
    `src/input/stf.c:1109-1110`; the caller bounds the output by its record
    buffer and rejects decompression errors with `SR_ERR_DATA`.
- No other libsigrok source includes `minilzo.h` (`grep -rln lzo src`, excluding
  `src/minilzo/`: only `src/backend.c` and `src/input/stf.c`).

## Invariants

- Build: `minilzo.c` and the three headers are always compiled into
  `libsigrok_la_SOURCES` (`Makefile.am:77-82`); `COPYING`, `Makefile`,
  `README.LZO` and `testmini.c` are distribution-only (`Makefile.am:876-879`).
- `minilzo.h` refuses to compile against a different `lzoconf.h` version
  (`src/minilzo/minilzo.h:38`, `57`).
- The `stf` input module that consumes the decompressor is built only when
  zlib is available (`configure.ac:99-106`); `lzo_init` runs regardless.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| Upgrade miniLZO | replace all four sources and `README.LZO` together | build; `sr_init` succeeds; `sr_buildinfo_libs_get` shows the new version; import an Asix `.stf` example |
| Replace with system LZO or zlib-only path | `src/backend.c` `lzo_init` call, `src/input/stf.c` decompression | same as above; `Makefile.am` source list |

## Key behaviors

- `sr_init` fails when `lzo_init` reports an inconsistent build (no req;
  third-party boundary).
- STF records are decompressed with the safe LZO1X decompressor (no req; the
  requirement belongs to `libsigrok-input-formats`).

## Files

- `src/minilzo/minilzo.c` — miniLZO implementation (LZO1X-1 compress, LZO1X
  decompress and safe decompress).
- `src/minilzo/minilzo.h` — public API and `MINILZO_VERSION`.
- `src/minilzo/lzoconf.h` — LZO configuration, types and version strings.
- `src/minilzo/lzodefs.h` — platform and compiler detection macros.
- `src/minilzo/COPYING` — GPL-2.0 license text.
- `src/minilzo/README.LZO` — upstream README (must be distributed).
- `src/minilzo/Makefile` — upstream standalone makefile for `testmini`, not
  used by libsigrok's build.
- `src/minilzo/testmini.c` — upstream self-test program, not built.
