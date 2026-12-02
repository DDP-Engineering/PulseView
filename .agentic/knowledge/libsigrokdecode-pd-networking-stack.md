<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-networking-stack

## Routing

Pick this page for: the `nrzi`, `4b5b`, `ethernet`, `arp`, `ipv4` and `udp`
decoders; 100BASE-FX / 100BASE-X line decoding; Ethernet FCS, pcapng export,
MAC/EtherType annotations; IPv4 or UDP checksum verdicts; the
`-P nrzi,4b5b,ethernet,arp` and `-P nrzi,4b5b,ethernet,ipv4,udp` stacks.

- Start in `05_Software/libsigrokdecode/decoders/ethernet/pd.py` (the frame
  layer) or the decoder named in the request.
- Focused test: `02_Tools/test/networking_stack_decode_smoke.sh` with its
  capture generator `02_Tools/test/gen_networking_stack_captures.py`; both
  chains also run in `02_Tools/test/appimage_runtime_smoke.sh`.
- Nearby: the upstream networking-management decoders `mdio`, `cfp`, `xfp`
  and `enc28j60` belong to `libsigrokdecode-pd-industrial-automotive`; how
  `put()` routes OUTPUT_PYTHON between these decoders is in
  `libsigrokdecode-python-api`.

## Purpose and boundaries

These six decoders were imported unchanged from the ATK-Logic decoder
snapshot by TASK-53d70195 (2026-08-23); they are not part of upstream sigrok
and not written by this project. Each file carries a GPLv2-or-later header
with the bare line `Copyright (C) 2021` and no holder name, and
`license = 'gplv2+'`. Together they form one stack: `nrzi` recovers bits from
a logic line, `4b5b` turns bits into 100BASE-X code groups and bytes,
`ethernet` frames packets, and `arp` or `ipv4` -> `udp` decode the payload.

## Public interface

Shared decoder pattern (all six): `api_version = 3`; `reset()` clears state;
`metadata()` stores the samplerate; `start()` registers OUTPUT_ANN and
OUTPUT_PYTHON (plus OUTPUT_BINARY for `ethernet` and `udp`); helper `putx`
for annotations and `putp` for stacked output; annotation text in a long
and a short form. Per decoder:

| Decoder | Input -> output | Options | OUTPUT_PYTHON payload |
|---|---|---|---|
| `nrzi` | `logic` (channel `data`) -> `nrzi` | `preamble_len` 4/8/16/32/64, default 16 | bit as bool |
| `4b5b` | `nrzi` -> `4b5b` | `bit_offset` 0-4, default 0 | `(letter, True)` control, `(byte, False)` data |
| `ethernet` | `4b5b` -> `ethernet` | none | `(payload without FCS, blocks)`; binary class `pcapng` |
| `arp` | `ethernet` -> `''` | none | registered, never emitted |
| `ipv4` | `ethernet` -> `ipv4` | none | `(payload, blocks, src, dst)` |
| `udp` | `ipv4` -> `udp` | `format` ascii/dec/hex/oct/bin, default hex | `(payload, blocks)`; binary class `raw` |

`blocks` is a list of `{'ss': start, 'es': end}` sample ranges, one per
payload byte, used by upper layers to place per-field annotations.

## Invariants

- `nrzi` derives its symbol length from the average of the first
  `preamble_len` rising-edge periods; it raises `SamplerateError` without a
  samplerate (REQ-FUNC-253d8f29).
- `4b5b` emits data only after both J and K were seen; bytes are low nibble
  first (REQ-FUNC-dbe1abbf).
- `ethernet` starts a frame at SFD 0xD5 after K, closes it on T, and resets
  only on R (REQ-FUNC-b0f4025f).
- `ethernet` passes no EtherType upward; `arp` and `ipv4` decode whatever
  payload they receive, so the user picks the upper decoder per frame type.
- `ipv4` decodes only 20-byte headers and returns silently for other IHL
  values (REQ-FUNC-c1a81f4b).
- Metadata of these imported decoders follows REQ-PLAT-9e71afec: lowercase
  `id` equal to the directory, `license` matching the file header,
  attribution lines preserved.

## Key behaviors

- `REQ-FUNC-f9a157d9` — the stacked chain emits real field values (chain-level contract).
- `REQ-PLAT-9e71afec` — metadata normalization of imported third-party decoders.
- `REQ-FUNC-253d8f29` — NRZI preamble clock recovery and bit output.
- `REQ-FUNC-dbe1abbf` — 4B5B control symbols and data bytes.
- `REQ-FUNC-b0f4025f` — Ethernet framing, FCS verdict, pcapng, payload hand-off.
- `REQ-FUNC-33da41e7` — ARP fields and message classification.
- `REQ-FUNC-c1a81f4b` — IPv4 header fields and checksum.
- `REQ-FUNC-c2e6e6d9` — UDP ports, checksum, payload formats and raw binary.

## Files

- `decoders/nrzi/__init__.py`, `pd.py` — NRZ-I clock recovery and bits.
- `decoders/4b5b/__init__.py`, `pd.py`, `symbols.py` — 4B5B decoder and code-group tables.
- `decoders/ethernet/__init__.py`, `pd.py`, `dicts.py` — Ethernet II framing, FCS, pcapng; EtherType names.
- `decoders/arp/__init__.py`, `pd.py`, `dicts.py` — ARP decoder; EtherType names for the protocol field.
- `decoders/ipv4/__init__.py`, `pd.py`, `dicts.py` — IPv4 header decoder; IP protocol names.
- `decoders/udp/__init__.py`, `pd.py` — UDP decoder.
- `02_Tools/test/networking_stack_decode_smoke.sh` — runs both chains through sigrok-cli and asserts field values.
- `02_Tools/test/gen_networking_stack_captures.py` — builds the ARP and IPv4/UDP captures.
