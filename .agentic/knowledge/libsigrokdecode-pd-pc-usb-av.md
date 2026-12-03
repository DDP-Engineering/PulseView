<!--
Copyright (c) 2026 DDP Engineering
This program is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Free
Software Foundation, either version 3 of the License, or (at your option)
any later version.
See the LICENSE.txt file for full license details.
SPDX-License-Identifier: GPL-3.0-or-later
-->

# libsigrokdecode-pd-pc-usb-av

## Routing

Pick this page for PC, USB, display and audio/instrument decoders:
`usb_signalling`, `usb_packet`, `usb_request`, `usb_power_delivery`,
`edid`, `hdcp`, `cec`, `ac97`, `i2s`, `spdif`, `tdm_audio`, `midi`,
`ieee488`. Signals: USB PID/CRC, usbmon pcap export, USB-C PD/PDO/RDO, EDID
timings, PNP vendor IDs, HDCP registers, HDMI CEC, I2S WAV export, S/PDIF
preambles, TDM channels, MIDI, GPIB/IEC.

- Start in `05_Software/libsigrokdecode/decoders/<id>/pd.py`.
- Focused tests: none exist.
- Nearby: `i2c` and `uart`, which `edid`, `hdcp` and `midi` stack on, are in
  `libsigrokdecode-pd-serial-buses`; the line codes `nrzi`/`4b5b` in
  `libsigrokdecode-pd-networking-stack`.

## Purpose and boundaries

These decoders cover PC and consumer-electronics links. One three-level
stack (`usb_signalling` -> `usb_packet` -> `usb_request`); `edid`, `hdcp`
stack on `i2c` and `midi` on `uart`; the rest read logic directly. All are
upstream sigrok files (commit `71f45144`), unmodified here.

## Public interface

Shared pattern: each file defines its own `SamplerateError`/`ChannelError`
and a string- or `SrdIntEnum`-keyed state machine. Only `usb_signalling`,
`usb_packet`, `i2s` and `ieee488` register OUTPUT_PYTHON; `usb_request`,
`hdcp` and `usb_power_delivery` declare `outputs` IDs but publish nothing on
them.

| Decoder | Input | OUTPUT_PYTHON | Binary / META |
|---|---|---|---|
| `usb_signalling` | logic `dp`,`dm`; `signalling` automatic/low/full | `[ptype, pdata]`: SOP, EOP, STUFF BIT, ERR, KEEP ALIVE, RESET, SYM (J/K/SE0/SE1), BIT ('0'/'1') | - |
| `usb_packet` | `usb_signalling` | `[ptype, pdata]`: SYNC, PID (name), ADDR, EP, FRAMENUM, CRC5/CRC16 (+ERROR), DATABYTE(S), `['PACKET', [category, pidname, fields]]` | - |
| `usb_request` | `usb_packet`; `in_request_start` | - | `pcap` (usbmon, `LINKTYPE_USB_LINUX_MMAPPED`) |
| `usb_power_delivery` | logic `cc1` (+`cc2`); `fulltext` | - | `raw-data`; META bitrate |
| `edid` | `i2c` (device 0x50); `pnpids.txt` via `config` `extra-install` | - | - |
| `hdcp` | `i2c` (device 0x3A) | - | - |
| `cec` | logic `cec`; `protocoldata.py` opcode tables | - | - |
| `ac97` | logic `sync`,`clk` (+`out`,`in`,`rst`) | - | `frame-out`, `frame-in`, `slot-raw-out`, `slot-raw-in` |
| `i2s` | logic `sck`,`ws`,`sd` | `['DATA', ['L'/'R', value]]` | `wav` |
| `spdif`, `tdm_audio` | logic | - | - |
| `midi` | `uart`; `lists.py` names | - | - |
| `ieee488` | logic `dio1`..`dio8`, handshake and control lines (+`clk` for IEC) | `[ptype, addr, pdata]` (IEC_BIT, GPIB_RAW, COMMAND, LISTEN, TALK, SECONDARY, MSB_SET, DATA_BYTE, PPOLL, TALK_LISTEN, TALKER_BYTES, TALKER_TEXT) | `raw`, `data` |

## Invariants

- `usb_signalling` recovers the clock with a DPLL that adjusts the bit width
  by 0.1% per edge; speed comes from the idle level unless forced.
- `usb_request` treats a missing handshake after half a token time as the
  end of a transaction and keys requests by `(address, endpoint|0x80)`.
- `edid` needs `pnpids.txt` installed next to `pd.py`; `install-decoders`
  copies it because of `edid/config`.
- `i2s` writes a fixed WAV header (stereo, 16 kHz, 32-bit) regardless of the
  captured format.
- `cec` raises `SamplerateError` without a samplerate; `spdif` decodes
  without one and shows 'No sample rate given' in place of the bit rate.

## Key behaviors

- `REQ-FUNC-c3919232` — USB signalling -> packet -> request stack and pcap export.
- `REQ-FUNC-87a5972b` — USB Power Delivery messages and CRC.
- `REQ-FUNC-955c6eab` — EDID, HDCP and CEC decoding.
- `REQ-FUNC-00d42ff8` — I2S, AC'97, S/PDIF and TDM audio decoding and export.
- `REQ-FUNC-92f89da6` — MIDI messages and IEEE-488/IEC bus traffic.
- `REQ-FUNC-58311ed1` — `SamplerateError` for the USB decoders.

## Files

For each decoder directory, `__init__.py` holds the module docstring and
`pd.py` the `Decoder` class.

- `decoders/usb_signalling/`, `decoders/usb_packet/`, `decoders/usb_request/` — USB 1.x stack.
- `decoders/usb_power_delivery/` — USB-C PD on CC.
- `decoders/edid/` (+ `pnpids.txt` vendor table, `config` install list) — EDID.
- `decoders/hdcp/` — HDCP over DDC. `decoders/cec/` (+ `protocoldata.py`) — HDMI CEC.
- `decoders/ac97/`, `decoders/i2s/`, `decoders/spdif/`, `decoders/tdm_audio/` — digital audio.
- `decoders/midi/` (+ `lists.py` names) — MIDI. `decoders/ieee488/` — GPIB and Commodore IEC.
