<!--
Copyright (c) 2026 DDP Engineering
This software is licensed under the PolyForm Noncommercial License 1.0.0.
Commercial use requires a separate commercial license.
See the LICENSE.txt in the .agentic folder for full license details.
SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
-->

# pulseview-docs

Knowledge page only; no requirements are kept for documentation (parent
RULING-004). The behaviour the documents describe is specified by the
owning components, for example the command line in `pulseview-app-shell`
and decoder export in `pulseview-decoder-views`.

## Routing

Pick this page for: the upstream PulseView user manual (AsciiDoc chapters,
images, stylesheet, `manual` build targets), the `pulseview(1)` man page,
and the upstream project documents `README`, `NEWS`, `INSTALL`, `HACKING`
and `COPYING`.

Start at `05_Software/pulseview/manual/manual.txt` (it includes the
chapters) or `05_Software/pulseview/doc/pulseview.1`. No test covers them.

Nearby: the project's own documentation lives in `01_Documentation/` and is
not part of this component; installing the man page is `pulseview-build`;
the manual URLs in the Windows installer are
`pulseview-platform-packaging`.

## Purpose and boundaries

Upstream user and developer documentation shipped with the PulseView
source. The manual is built with Asciidoctor by `manual/CMakeLists.txt`
(added from the top-level build): target `manual-html` (needs
`asciidoctor`), `manual-pdf` (needs `asciidoctor-pdf`, otherwise prints a
notice), and `manual` for both; outputs and images install to
`share/doc/pulseview`. The man page is installed to `man1` by the main
build.

## Public interface

- `manual/manual.txt` - title page; includes `license.txt`, `overview.txt`,
  `installation.txt`, `acquisition.txt`, `analysis.txt`, `decoders.txt`,
  `import_export.txt`, `cli.txt` in that order.
- `manual/images/` - PNG screenshots plus GIMP `.xcf` sources (the `.xcf`
  files are not installed).
- `manual/asciidoctor-stylesheet-factory/stylesheets/readthedocs.css` and
  its `LICENSE` - third-party stylesheet (MIT, Dan Allen).
- `doc/pulseview.1` - man page: synopsis `pulseview [OPTIONS] [FILE]`,
  option list and examples.
- `README`, `INSTALL`, `HACKING` (Linux kernel coding style, contribution
  route), `NEWS` (release notes), `COPYING` (GPL text).

## Invariants

- Documents describe upstream behaviour as of their last edit; the manual
  title page states "manual last changed 2020-02-29" and the man page is
  dated March 31, 2020. Current behaviour is defined by the source and the
  requirements of the owning components.
- The manual's command-line chapter and the man page must list the same
  options as `usage()` in `main.cpp`.
- `NEWS` ends at release 0.4.0 although the build reports 0.5.0.
- Third-party material keeps its own licence (`asciidoctor-stylesheet-
  factory/LICENSE`).

## Key behaviors

- None of their own (knowledge page only).

## Files

- `05_Software/pulseview/manual/manual.txt` - manual entry document.
- `05_Software/pulseview/manual/license.txt`, `overview.txt`,
  `installation.txt`, `acquisition.txt`, `analysis.txt`, `decoders.txt`,
  `import_export.txt`, `cli.txt` - manual chapters.
- `05_Software/pulseview/manual/CMakeLists.txt` - manual build targets.
- `05_Software/pulseview/manual/images/*` - 28 screenshots and sources.
- `05_Software/pulseview/manual/asciidoctor-stylesheet-factory/LICENSE`,
  `stylesheets/readthedocs.css` - manual stylesheet.
- `05_Software/pulseview/doc/pulseview.1` - man page.
- `05_Software/pulseview/README`, `INSTALL`, `HACKING`, `NEWS`, `COPYING`
  - upstream project documents.
