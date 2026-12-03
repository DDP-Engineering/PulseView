<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-irmp

## Routing

Pick this page for: the `ir_irmp` decoder, `libirmp` (`libirmp.so`,
`irmp.dll`), the IRMP multi-protocol IR detector (IRMP 3.1.5), which IR
protocols are enabled (`irmpconfig.h`), `F_INTERRUPTS`, `LibraryError`
from `ir_irmp`, and the ctypes binding `IrmpLibrary`.

- Start in `05_Software/libsigrokdecode/decoders/ir_irmp/pd.py` (decoder)
  or `05_Software/libsigrokdecode/irmp/irmp-main-sharedlib.c` (C API).
- Focused tests: none exist.
- Nearby: the pure-Python IR decoders `ir_nec`, `ir_rc5`, `ir_rc6`,
  `ir_sirc` and `rc_encode` belong to `libsigrokdecode-pd-rf-ir-rfid`; the
  `--enable-irmp` build switch to `libsigrokdecode-build`.

## Purpose and boundaries

`irmp/` is a vendored subset of the IRMP project (IR decoder for
microcontrollers, `README.txt`) plus a sigrok wrapper that builds it as a
host shared library, `libirmp`. The `ir_irmp` decoder loads that library at
decode time through `ctypes`, feeds it one sample per IRMP tick, and
annotates each frame the library reports. All protocol knowledge lives in
`irmp.c` and is selected at compile time by `irmpconfig.h` (39 protocols
enabled, 12 disabled).

## Public interface

- C (`irmp-main-sharedlib.h`, exported with default visibility):
  `irmp_instance_alloc/free/id`, `irmp_instance_lock(inst, wait)` (0 when taken, `-EBUSY` when
  `wait` is 0 and the lock is held),
  `irmp_instance_unlock`, `irmp_get_sample_rate()` (returns
  `F_INTERRUPTS` = 20000), `irmp_reset_state()`,
  `irmp_add_one_sample(level)` (1 when a frame completed),
  `irmp_get_result_data(struct irmp_result_data *)`,
  `irmp_get_protocol_name(nr)`; flags `IRMP_DATA_FLAG_REPETITION` (bit 0),
  `IRMP_DATA_FLAG_RELEASE` (bit 1). `irmp_detect_buffer` is compiled out
  (`WITH_IRMP_DETECT_BUFFER 0`).
- Python (`irmp_library.IrmpLibrary`): context manager taking the lock;
  `get_sample_rate`, `reset_state`, `add_one_sample`, `get_result_data()`
  -> dict `proto_nr, proto_name, address, command, repeat, release, start,
  end`.
- Decoder `ir_irmp`: input `logic`, channel `ir`, option `polarity`
  (`active-low` default, `active-high`), annotation class `packet` in row
  `packets`; no outputs for stacking.

## Invariants

- One IRMP detector per process: `irmp.c` state is file-scope globals,
  guarded by one library-wide `GMutex` (REQ-REL-fd44bdd9).
- The capture samplerate must be an integer multiple of 20 kHz; sample
  positions reported by the library are multiplied by that factor
  (REQ-FUNC-587b748f, REQ-FUNC-de7132fb).
- `irmp-main-sharedlib.c` compiles `irmp.c` in its `ANALYZE` host mode
  (selected by `irmpsystem.h` for `unix`/`WIN32`/`__APPLE__`) and includes
  `Python.h` to release the GIL while waiting for the lock.
- The library file name is chosen by platform name only: `libirmp.so`
  (Linux), `libirmp.dylib` (macOS), `irmp.dll` (anything else).

## Key behaviors

- `REQ-FUNC-587b748f` — annotate frames detected by libirmp with protocol, address, command and flags.
- `REQ-FUNC-de7132fb` — `LibraryError` / `SamplerateError` instead of decoding.
- `REQ-REL-fd44bdd9` — library-wide mutex serializes IRMP use.
- Annotation text has five zoom variants, from the full
  `Protocol: ... Flags: ...` down to `C:<cmd>` (no req).

## Files

- `irmp/irmp-main-sharedlib.c` — sigrok wrapper: instance/lock API, sample feeding, result extraction, protocol names.
- `irmp/irmp-main-sharedlib.h` — exported C API and result struct.
- `irmp/irmp.c` — upstream IRMP detector state machine (`irmp_ISR`, `irmp_get_data`), included by the wrapper.
- `irmp/irmp.h`, `irmp/irmpsystem.h` — IRMP data types and platform selection.
- `irmp/irmpconfig.h` — enabled protocols, `F_INTERRUPTS`, feature switches.
- `irmp/irmpprotocols.h` — protocol numbers and timing constants.
- `irmp/README.txt`, `irmp/README-sigrok.txt` — IRMP version and subset note.
- `decoders/ir_irmp/__init__.py` — module docstring and export.
- `decoders/ir_irmp/pd.py` — the `ir_irmp` decoder.
- `decoders/ir_irmp/irmp_library.py` — ctypes binding.
