<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-python-api

## Routing

Pick this page for: PD API version 3, `import sigrokdecode as srd`, the
`Decoder` base class and its `wait()`, `put()`, `register()`,
`has_channel()`; `OUTPUT_ANN/PYTHON/BINARY/LOGIC/META`; `self.samplenum`,
`self.matched`, `self.options`; decoder loading and metadata validation
(`srd_decoder_load`, `srd_decoder_load_all`, `srd_decoder_list`,
`srd_decoder_get_by_id`, `srd_decoder_doc_get`, `srd_decoder_unload*`);
"decoder missing from the list"; zip-packaged decoders; the
`common.srdhelper` helpers (`bitpack*`, `SrdIntEnum`, ...).

- Start in `05_Software/libsigrokdecode/decoder.c` (`srd_decoder_load`) or
  `05_Software/libsigrokdecode/type_decoder.c` (`Decoder_wait`,
  `Decoder_put`).
- Focused tests: `05_Software/libsigrokdecode/tests/decoder.c` (Check);
  `02_Tools/test/windows_python_smoke.sh` (every installed decoder listed);
  `02_Tools/test/networking_stack_decode_smoke.sh` (stacked `put()` routing).
- Nearby: threads, sessions, chunk feeding and the per-sample matcher
  (`find_match`) live in `libsigrokdecode-engine`; individual protocol
  decoders live in the `libsigrokdecode-pd-*` pages; the SD card and
  pluggable-transceiver helpers in `decoders/common/` belong to
  `libsigrokdecode-pd-memory` and `libsigrokdecode-pd-industrial-automotive`.

## Purpose and boundaries

This component is the contract between the C engine and the Python decoders.
It imports decoder modules from the search paths, validates their `Decoder`
class and metadata into `struct srd_decoder`, and provides the built-in
`sigrokdecode` module whose `Decoder` type gives each decoder its sampling
(`wait`) and output (`register`, `put`) primitives. It also owns the
`common` package root and the `common.srdhelper` utilities that decoders
import.

## Public interface

C side (`libsigrokdecode.h`): `srd_decoder_load(module_name)`,
`srd_decoder_load_all()`, `srd_decoder_list()`, `srd_decoder_get_by_id(id)`,
`srd_decoder_doc_get(dec)`, `srd_decoder_unload(dec)`,
`srd_decoder_unload_all()`, and `struct srd_decoder` with its channel,
option, annotation, annotation row, binary class and logic output lists.

Python side, a decoder module `decoders/<dir>/__init__.py` exposing
`Decoder(srd.Decoder)` with:

- Class attributes: `api_version = 3`, `id`, `name`, `longname`, `desc`,
  `license`, `inputs`, `outputs`, `tags` (lists of str); optional
  `channels`, `optional_channels` (tuples of dicts `id/name/desc`),
  `options` (tuple of dicts `id/desc/default[/values]`), `annotations`
  (tuple of `(id, desc)`), `annotation_rows` (tuple of `(id, desc,
  (class indexes))`), `binary`, `logic_output_channels`.
- Methods it implements: `reset()`, `start()`, `decode()`; optional
  `metadata(key, value)`, `flush()`. Stacked decoders implement
  `decode(startsample, endsample, data)`.
- Methods it calls: `self.register(output_type, proto_id=None,
  meta=(type, name, desc))` -> output ID; `self.put(start, end, output_id,
  data)`; `self.wait(conditions=None)` -> pin tuple; `self.has_channel(idx)`.
- Module constants: `OUTPUT_ANN`, `OUTPUT_PYTHON`, `OUTPUT_BINARY`,
  `OUTPUT_LOGIC`, `OUTPUT_META`, `SRD_CONF_SAMPLERATE`.
- Put payloads: ANN `[class, [str, ...]]`; BINARY `[class, bytes]`; LOGIC
  `[group, bytes]`; META `int` or `float` as registered; PYTHON any object.

## Invariants

- Only `api_version == 3` decoders load (REQ-FUNC-07fc5234); `reset`,
  `start` and `decode` must be callable.
- A module already in `sys.modules` is never re-imported:
  `srd_decoder_load` returns `SRD_OK` early (REQ-FUNC-e98ff29b). The
  directory name is the module name; lookups use the class `id`.
- `srd_decoder_load_all` never fails because one decoder failed; it
  returns `SRD_OK` whenever the library is initialized
  (REQ-FUNC-93b514c3). The `common` package always fails to load as a
  decoder (it has no `Decoder` class) and is skipped without a message.
- Output IDs are zero-based positions in the instance's output list and are
  stable for identical `register()` calls (REQ-FUNC-6fbff5e1).
- `put()` releases the GIL around ANN, BINARY, LOGIC and META callbacks but
  keeps it for OUTPUT_PYTHON, whose payload is a Python object.
- Exceptions raised by a stacked decoder's `decode()` are logged and
  swallowed; the producing decoder continues.
- Decoders run under `Py_LIMITED_API 0x03020000`; the `Decoder` type is built
  with `PyType_FromSpec` and the module with `PyModule_Create`.

## Change map

| Change requested | Start with | Focused verification |
|---|---|---|
| New decoder attribute or metadata rule | `srd_decoder_load`, `get_*` in `decoder.c` | `tests/decoder.c` |
| Decoder not listed / load errors | `srd_decoder_load_all_path`, `py_import_by_name` | `windows_python_smoke.sh`, `tests/decoder.c::test_load_all` |
| `wait()` semantics | `Decoder_wait`, `set_new_condition_list`, `create_term_list` | none yet |
| `put()` / output types | `Decoder_put`, `convert_*` in `type_decoder.c` | `networking_stack_decode_smoke.sh` |
| `register()` | `Decoder_register` | none yet |
| Module constants | `PyInit_sigrokdecode` in `module_sigrokdecode.c` | `tests/decoder.c::test_load_all` |
| Helper functions | `decoders/common/srdhelper/mod.py` | none yet |

## Key behaviors

- `REQ-FUNC-07fc5234` — only PD API v3 decoders with the full class contract load.
- `REQ-FUNC-ed622d17` — malformed or duplicated metadata rejects the decoder.
- `REQ-FUNC-93b514c3` — `load_all` continues past failures and logs them.
- `REQ-FUNC-e98ff29b` — each module loads once; lookup by exact, case-sensitive ID.
- `REQ-FUNC-bda61bb7` — module docstring is the decoder documentation.
- `REQ-FUNC-6cada2b7` — `wait()` condition semantics, `samplenum`, `matched`, pin tuple.
- `REQ-FUNC-89baf846` — `wait()` raises `EOFError` at end of input.
- `REQ-FUNC-e6ae5394` — `put()` routes each output type; OUTPUT_PYTHON feeds stacked decoders.
- `REQ-FUNC-6fbff5e1` — `register()` reuses IDs for identical outputs.
- `REQ-FUNC-bf5cbec2` — built-in `sigrokdecode` module and constants.
- `REQ-FUNC-ef9c8c94` — `common.srdhelper` bit and enum helpers.
- `REQ-PLAT-84979f05` (related, owned by Windows build tooling) — decoders
  using post-3.4 syntax load in the Windows build.
- `has_channel(idx)` returns whether channel `idx` is mapped and raises
  `IndexError` outside the decoder's channel count (no req).

## Files

- `decoder.c` — module import, class contract and metadata extraction,
  duplicate checks, load all (directory or zip), list, lookup, doc, unload.
- `type_decoder.c` — `sigrokdecode.Decoder` type: `put`, `register`,
  `wait`, `has_channel`, output conversions, instance lookup by Python object.
- `module_sigrokdecode.c` — `PyInit_sigrokdecode`, module constants.
- `tests/decoder.c` — load, load_all, unload, list, lookup and doc cases.
- `decoders/common/__init__.py` — `common` package root (no `Decoder`).
- `decoders/common/srdhelper/__init__.py`, `mod.py` — bit packing, BCD and enum helpers.
