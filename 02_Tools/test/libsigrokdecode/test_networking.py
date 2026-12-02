"""REQ-FUNC-f9a157d9: characterize the ATK-Logic nrzi, 4b5b, ethernet, arp, ipv4 and udp decoders."""

import struct
import zlib

import gen_networking_stack_captures as gen
from harness import (expect, expect_no_errors, expect_samplerate_error, expect_seq, expect_texts,
                     run)

RATE = 1_000_000
ARP = 'nrzi:preamble_len=4,4b5b,ethernet,arp'
UDP = 'nrzi:preamble_len=4,4b5b,ethernet,ipv4,udp'
SRC_MAC = bytes.fromhex('020000000001')


def frame_bits(frame: bytes, fcs: bytes | None = None, tail: str = 'T') -> list:
    """J K, preamble, SFD, frame, FCS, then the given control symbols."""
    bits = gen.encode_ctrl_bits('J') + gen.encode_ctrl_bits('K')
    for b in [0x55] * 7 + [0xD5]:
        bits += gen.encode_byte_bits(b)
    if fcs is None:
        fcs = struct.pack('<I', zlib.crc32(frame) & 0xFFFFFFFF)
    for b in frame + fcs:
        bits += gen.encode_byte_bits(b)
    for letter in tail:
        bits += gen.encode_ctrl_bits(letter)
    return bits


def capture(*frames: list, lead: list | None = None) -> list:
    bits = [1] * (2 * gen.PREAMBLE_LEN + 1) + (lead or [])
    for f in frames:
        bits += f
    return gen.nrzi_4b5b_samples(bits + [0] * 4)


def arp_frame(oper: int, sha: bytes, spa: bytes, tpa: bytes, payload_len: int = 28) -> bytes:
    payload = struct.pack('>2H2BH6s4s6s4s', 1, 0x0800, 6, 4, oper, sha, spa, bytes(6), tpa)
    return b'\xff' * 6 + sha + b'\x08\x06' + payload[:payload_len]


def udp_frame(payload: bytes, ident: int = 0x1234, flags_frag: int = 0, proto: int = 17,
              ihl: int = 5, break_ip_cs: bool = False, break_udp_cs: bool = False) -> bytes:
    src_ip, dst_ip = bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2])
    ulen = 8 + len(payload)
    ucs = gen.udp_checksum(src_ip, dst_ip, struct.pack('>4H', 40000, 5353, ulen, 0) + payload)
    seg = struct.pack('>4H', 40000, 5353, ulen, ucs ^ (0x0101 if break_udp_cs else 0)) + payload
    hdr = struct.pack('>BBHHHBBH4s4s', 0x40 | ihl, 0, 20 + len(seg), ident, flags_frag, 64,
                      proto, 0, src_ip, dst_ip)
    cs = gen.ip_checksum(hdr) ^ (0x0101 if break_ip_cs else 0)
    hdr = hdr[:10] + struct.pack('>H', cs) + hdr[12:]
    return bytes.fromhex('020000000002') + SRC_MAC + b'\x08\x00' + hdr + seg


def test_nrzi_preamble_rate_and_bits():
    bits = [1, 0, 1, 1, 0, 0, 1, 0]
    res = run('nrzi:preamble_len=4', capture(bits), samplerate=RATE)
    expect_seq(res, ['Preamble (62.5 kHz)'], cls='preamble')
    got = res.python('nrzi-1')[:len(bits)]
    expect(got == [str(bool(b)) for b in bits], f'nrzi bits {got}', res)
    expect(res.texts(cls='bit')[:len(bits)] == [str(b) for b in bits], 'bit annotations', res)


def test_nrzi_preamble_rate_units():
    for rate, label in ((1000, '62.5 Hz'), (100_000_000, '6.25 MHz')):
        res = run('nrzi:preamble_len=4', capture([1, 0]), samplerate=rate)
        expect_seq(res, [f'Preamble ({label})'], cls='preamble')


def test_nrzi_default_preamble_len_is_16():
    samples = gen.nrzi_4b5b_samples([1] * 33 + [1, 0, 1, 0, 0])
    res = run('nrzi', samples, samplerate=RATE)
    expect_seq(res, ['Preamble (62.5 kHz)'], cls='preamble')
    expect(res.python()[:4] == ['True', 'False', 'True', 'False'], 'bits after 16 periods', res)
    pre = res.of('A', cls='preamble')[0]
    expect((pre.ss, pre.es) == (4, 4 + 32 * 8), f'preamble span {pre.ss}-{pre.es}', res)


def test_nrzi_requires_samplerate():
    expect_samplerate_error('nrzi:preamble_len=4', capture([1, 0, 1]))


def test_4b5b_control_symbols_and_bytes():
    bits = []
    for sym in 'JK':
        bits += gen.encode_ctrl_bits(sym)
    bits += gen.encode_byte_bits(0xA5) + gen.encode_byte_bits(0x3C)
    for sym in 'THILQSR':
        bits += gen.encode_ctrl_bits(sym)
    res = run('nrzi:preamble_len=4,4b5b', capture(bits), samplerate=RATE)
    expect_seq(res, ['J', 'K', 'TERMINATE', 'HALT', 'IDLE', 'L', 'QUIET', 'SET', 'RESET'],
               cls='symbol_ctrl')
    expect_seq(res, ['0xA5', '0x3C'], inst='4b5b-1', cls='byte')
    expect_seq(res, ['0101', '1010', '1100', '0011'], inst='4b5b-1', cls='bit')
    expect_seq(res, ['01011', '10110', '11010', '10101'], inst='4b5b-1', cls='symbol_data')
    py = res.python('4b5b-1')
    expect(py == ["('J', True)", "('K', True)", '(165, False)', '(60, False)', "('T', True)",
                  "('H', True)", "('I', True)", "('L', True)", "('Q', True)", "('S', True)",
                  "('R', True)"], f'4b5b python {py}', res)


def test_4b5b_ignores_data_before_j_and_k():
    bits = gen.encode_byte_bits(0x11) + gen.encode_ctrl_bits('J') + gen.encode_byte_bits(0x22)
    bits += gen.encode_ctrl_bits('K') + gen.encode_byte_bits(0x33)
    res = run('nrzi:preamble_len=4,4b5b', capture(bits), samplerate=RATE)
    expect_seq(res, ['0x33'], cls='byte')


def test_4b5b_bit_offset_skips_leading_bits():
    bits = gen.encode_ctrl_bits('J') + gen.encode_ctrl_bits('K') + gen.encode_byte_bits(0x5A)
    aligned = run('nrzi:preamble_len=4,4b5b:bit_offset=2', capture(bits, lead=[0, 0]),
                  samplerate=RATE)
    expect_seq(aligned, ['0x5A'], cls='byte')
    shifted = run('nrzi:preamble_len=4,4b5b', capture(bits, lead=[0, 0]), samplerate=RATE)
    expect(not shifted.texts(cls='byte'), 'misaligned symbols must not yield bytes', shifted)


def test_ethernet_header_sequence_and_fcs_ok():
    frame = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    res = run(ARP, capture(frame_bits(frame)), samplerate=RATE)
    expect_seq(res, ['Preamble', 'Start Frame Delimiter',
                     'Destination MAC: FF:FF:FF:FF:FF:FF (Broadcast)',
                     'Source MAC:    02:00:00:00:00:01',
                     'EtherType: Address Resolution Protocol (0x0806)',
                     'Frame Check Sequence: OK'], inst='ethernet-1', cls='header')
    expect(len(res.texts('ethernet-1', 'data')) == 32, 'payload bytes include the 4 FCS bytes', res)
    expect_texts(res, ['FCS: OK', 'SFD', 'EtherType: ARP (0x0806)'], inst='ethernet-1')


def test_ethernet_fcs_failed_still_feeds_upper_layers():
    frame = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    res = run(ARP, capture(frame_bits(frame, fcs=b'\x00\x00\x00\x00')), samplerate=RATE)
    expect_texts(res, ['Frame Check Sequence: FAILED'], inst='ethernet-1')
    expect_texts(res, ['Who has 10.0.0.2? Tell 10.0.0.5 (02:00:00:00:00:01)'], inst='arp-1')


def test_ethernet_unknown_ethertype():
    frame = b'\xff' * 6 + SRC_MAC + b'\x12\x34' + bytes(range(46))
    res = run('nrzi:preamble_len=4,4b5b,ethernet', capture(frame_bits(frame)), samplerate=RATE)
    expect_texts(res, ['EtherType: UNKNOWN', 'Frame Check Sequence: OK'], inst='ethernet-1')


def test_ethernet_pcapng_stream():
    frame = udp_frame(b'ODDLEN!')
    res = run('nrzi:preamble_len=4,4b5b,ethernet', capture(frame_bits(frame)), samplerate=RATE)
    blobs = [bytes.fromhex(i.text) for i in res.of('B', 'ethernet-1', 'pcapng')]
    expect(len(blobs) == 3, f'{len(blobs)} pcapng blocks', res)
    shb, idb, spb = blobs
    expect(shb == struct.pack('<3I2HqI', 0x0A0D0D0A, 28, 0x1A2B3C4D, 1, 0, -1, 28), 'SHB', res)
    expect(idb == struct.pack('<2I2H2I', 1, 20, 1, 0, 1522, 20), 'IDB', res)
    full = frame + struct.pack('<I', zlib.crc32(frame) & 0xFFFFFFFF)
    # A frame of length 1 mod 4 needs 3 padding bytes to reach a 32-bit boundary.
    expect(len(full) % 4 == 1, 'fixture must have length 1 mod 4', res)
    block_len = 16 + len(full) + 3
    expect(spb == struct.pack('<3I', 3, block_len, len(full)) + full + bytes(3)
           + struct.pack('<I', block_len), 'SPB layout', res)
    expect(block_len % 4 == 0, 'SPB length is 32-bit aligned', res)


def test_ethernet_second_frame_after_terminate_reset():
    a = arp_frame(2, bytes.fromhex('020000000002'), bytes([10, 0, 0, 2]), bytes([10, 0, 0, 5]))
    b = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 5]))
    c = arp_frame(1, SRC_MAC, bytes([0, 0, 0, 0]), bytes([10, 0, 0, 9]))
    res = run(ARP, capture(frame_bits(a, tail='TRII'), frame_bits(b, tail='TRII'),
                           frame_bits(c)), samplerate=RATE)
    expect_seq(res, ['10.0.0.2 is at 02:00:00:00:00:02',
                     'ARP Announcement for 10.0.0.5 (02:00:00:00:00:01)',
                     'ARP Probe for 10.0.0.9 (02:00:00:00:00:01)'], inst='arp-1', cls='msg')
    expect_texts(res, ['Operation: Reply', 'Operation: Request', 'Hardware Type: 1',
                       'Protocol: Internet Protocol Version 4 (0x0800)',
                       'Hardware Address Length: 6', 'Protocol Address Length: 4',
                       'Destination MAC: 00:00:00:00:00:00'], inst='arp-1')


def test_ethernet_each_frame_starts_at_j_k():
    a = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    res = run(ARP, capture(frame_bits(a, tail='TII'), frame_bits(a)), samplerate=RATE)
    fcs = [t for t in res.texts('ethernet-1', 'header') if t.startswith('Frame Check')]
    expect(fcs == ['Frame Check Sequence: OK'] * 2, f'FCS {fcs}', res)
    expect(res.texts('ethernet-1', 'header').count('Start Frame Delimiter') == 2,
           'a second SFD without R', res)
    expect(len(res.of('A', 'arp-1', 'msg')) == 2, 'two ARP messages', res)


def test_ethernet_abandoned_frame_is_dropped_at_next_j_k():
    a = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    cut = frame_bits(a[:20], fcs=b'', tail='')
    res = run(ARP, capture(cut, frame_bits(a)), samplerate=RATE)
    fcs = [t for t in res.texts('ethernet-1', 'header') if t.startswith('Frame Check')]
    expect(fcs == ['Frame Check Sequence: OK'], f'FCS {fcs}', res)
    expect(len(res.of('A', 'arp-1', 'msg')) == 1, 'one ARP message', res)


def test_ethernet_terminate_without_frame_is_ignored():
    a = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    lead = gen.encode_ctrl_bits('T') + gen.encode_ctrl_bits('R')
    res = run(ARP, capture(frame_bits(a), lead=lead), samplerate=RATE)
    expect_no_errors(res)
    expect(len(res.of('B', 'ethernet-1', 'pcapng')) == 3, 'only SHB, IDB and one SPB', res)
    expect(len(res.of('A', 'arp-1', 'msg')) == 1, 'one ARP message', res)


def test_arp_ignores_short_payload():
    frame = arp_frame(1, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]), payload_len=20)
    res = run(ARP, capture(frame_bits(frame)), samplerate=RATE)
    expect_no_errors(res)
    expect(not res.of('A', 'arp-1'), 'no arp annotations for a short payload', res)


def test_arp_ignores_ipv4_payload():
    res = run('nrzi:preamble_len=4,4b5b,ethernet,arp', capture(frame_bits(udp_frame(b'BATCH1OK'))),
              samplerate=RATE)
    expect_no_errors(res)
    expect(not res.of('A', 'arp-1'), 'no ARP annotations for an IPv4 payload', res)


def test_arp_unknown_operation():
    frame = arp_frame(3, SRC_MAC, bytes([10, 0, 0, 5]), bytes([10, 0, 0, 2]))
    res = run(ARP, capture(frame_bits(frame)), samplerate=RATE)
    expect_no_errors(res)
    expect_texts(res, ['Operation: UNKNOWN (3)'], inst='arp-1')
    expect(not res.of('A', 'arp-1', 'msg'), 'no ARP message for an unknown operation', res)


def test_ipv4_header_fields():
    res = run(UDP, capture(frame_bits(udp_frame(b'BATCH1OK'))), samplerate=RATE)
    expect_seq(res, ['Version: 4 Header Length: 20 bytes',
                     'Differentiated Services Code Point (DSCP) and Explicit Congestion '
                     'Notification (ECN)',
                     'Packet Length: 36 bytes', 'Identification: 4660',
                     "Don't Fragment: False    More Fragments: False",
                     'Fragment Offset: 0 bytes', 'Time To Live: 64',
                     'Protocol: User Datagram Protocol (UDP)', 'Header Checksum: OK',
                     'Source IP Address: 10.0.0.5', 'Destination IP Address: 10.0.0.2'],
               inst='ipv4-1', cls='header')
    expect(res.texts('ipv4-1', 'data') == ['0x%02X' % b for b in udp_frame(b'BATCH1OK')[34:]],
           'ipv4 payload bytes', res)


def test_ipv4_flag_bits_and_fragment_offset():
    for flags_frag, df, mf, offset in ((0x4000, True, False, 0), (0x2000, False, True, 0),
                                       (0x0600, False, False, 12288),
                                       (0x7FFF, True, True, 0x1FFF * 8)):
        res = run(UDP, capture(frame_bits(udp_frame(b'X', flags_frag=flags_frag))),
                  samplerate=RATE)
        expect_texts(res, [f"Don't Fragment: {df}    More Fragments: {mf}",
                           f'Fragment Offset: {offset} bytes'], inst='ipv4-1')


def test_ipv4_and_udp_drop_ethernet_padding():
    frame = udp_frame(b'ODDLEN!')
    padded = frame + b'\xa5' * (60 - len(frame))
    res = run(UDP, capture(frame_bits(padded)), samplerate=RATE)
    expect_no_errors(res)
    expect(res.texts('ipv4-1', 'data') == ['0x%02X' % b for b in frame[34:]],
           'ipv4 payload stops at the packet length', res)
    expect_texts(res, ['Checksum: OK'], inst='udp-1')
    expect(res.texts('udp-1', 'data') == ['0x%02X' % b for b in b'ODDLEN!'], 'udp payload', res)
    expect([i.text for i in res.of('B', 'udp-1', 'raw')] == [b'ODDLEN!'.hex()], 'udp raw', res)


def test_ipv4_checksum_failed_and_unknown_protocol():
    res = run(UDP, capture(frame_bits(udp_frame(b'BATCH1OK', break_ip_cs=True))), samplerate=RATE)
    expect_texts(res, ['Header Checksum: FAILED'], inst='ipv4-1')
    res = run('nrzi:preamble_len=4,4b5b,ethernet,ipv4',
              capture(frame_bits(udp_frame(b'BATCH1OK', proto=0xFD))), samplerate=RATE)
    expect_texts(res, ['Protocol: UNKNOWN', 'Header Checksum: OK'], inst='ipv4-1')


def test_ipv4_skips_headers_with_options():
    res = run(UDP, capture(frame_bits(udp_frame(b'\0\0\0\0BATCH1OK', ihl=6))), samplerate=RATE)
    expect_texts(res, ['Frame Check Sequence: OK'], inst='ethernet-1')
    expect(not res.of('A', 'ipv4-1') and not res.of('A', 'udp-1'), 'IHL 6 is ignored', res)


def test_udp_payload_formats():
    for fmt, first in (('hex', '0x42'), ('dec', '66'), ('oct', '102'), ('bin', '0b01000010'),
                       ('ascii', "'B'")):
        res = run(UDP + ':format=' + fmt, capture(frame_bits(udp_frame(b'BATCH1OK'))),
                  samplerate=RATE)
        data = res.texts('udp-1', 'data')
        expect(len(data) == 8 and data[0] == first, f'{fmt}: {data}', res)
        expect_seq(res, ['Source Port: 40000', 'Destination Port: 5353', 'Length: 16 bytes',
                         'Checksum: OK'], inst='udp-1', cls='header')


def test_udp_binary_and_python_outputs():
    res = run(UDP, capture(frame_bits(udp_frame(b'BATCH1OK'))), samplerate=RATE)
    raw = res.of('B', 'udp-1', 'raw')
    expect([i.text for i in raw] == [b'BATCH1OK'.hex()], f'udp raw {raw}', res)
    py = res.python('udp-1')
    expect(len(py) == 1 and py[0].startswith("(bytearray(b'BATCH1OK'), [{'ss': "),
           f'udp python {py}', res)


def test_udp_checksum_failed():
    res = run(UDP, capture(frame_bits(udp_frame(b'BATCH1OK', break_udp_cs=True))), samplerate=RATE)
    expect_texts(res, ['Checksum: FAILED'], inst='udp-1')


def test_udp_ascii_shows_non_utf8_bytes_as_hex():
    res = run(UDP + ':format=ascii', capture(frame_bits(udp_frame(b'A\xffBC'))), samplerate=RATE)
    expect_no_errors(res)
    expect_seq(res, ["'A'", '[0xFF]', "'B'", "'C'"], inst='udp-1', cls='data')


def test_udp_odd_length_checksum():
    res = run(UDP, capture(frame_bits(udp_frame(b'ODDLEN!'))), samplerate=RATE)
    expect_no_errors(res)
    expect_seq(res, ['Source Port: 40000', 'Destination Port: 5353', 'Length: 15 bytes',
                     'Checksum: OK'], inst='udp-1', cls='header')
    bad = run(UDP, capture(frame_bits(udp_frame(b'ODDLEN!', break_udp_cs=True))), samplerate=RATE)
    expect_texts(bad, ['Checksum: FAILED'], inst='udp-1')


def test_udp_ignores_length_beyond_packet():
    frame = bytearray(udp_frame(b'BATCH1OK'))
    frame[38:40] = struct.pack('>H', 200)
    res = run(UDP, capture(frame_bits(bytes(frame))), samplerate=RATE)
    expect_no_errors(res)
    expect(not res.of('A', 'udp-1'), 'no udp annotations for a bad length field', res)
