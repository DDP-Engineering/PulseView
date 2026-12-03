"""REQ-FUNC-2a2919ad: CAN and CAN FD CRC fields."""

from harness import expect, run

RATE = 1_000_000
SPB = 8
CAN = 'can:can_rx=0:nominal_bitrate=125000'


def msb(value: int, n: int) -> list:
    return [(value >> i) & 1 for i in range(n - 1, -1, -1)]


def crc15(bits: list) -> int:
    crc = 0
    for b in bits:
        top = b ^ (crc >> 14)
        crc = (crc << 1) & 0x7FFF
        if top:
            crc ^= 0x4599
    return crc


def stuff(bits: list) -> list:
    """Insert a complement bit after five equal bits (stuff bits count)."""
    out, run_len, last = [], 0, None
    for b in bits:
        out.append(b)
        run_len = run_len + 1 if b == last else 1
        last = b
        if run_len == 5:
            out.append(1 - b)
            last, run_len = 1 - b, 1
    return out


def tail() -> list:
    """CRC delimiter, dominant ACK slot, ACK delimiter, EOF, intermission."""
    return [1, 0, 1] + [1] * 7 + [1] * 3


def frame(ident: int, data: bytes, crc_xor: int = 0) -> list:
    bits = [0] + msb(ident, 11) + [0, 0, 0] + msb(len(data), 4)
    for b in data:
        bits += msb(b, 8)
    return stuff(bits + msb(crc15(bits) ^ crc_xor, 15)) + tail()


def fd_frame(ident: int, data: bytes, crc17: int) -> list:
    """FD base frame without bit rate switch; CRC field with fixed stuff bits."""
    head = [0] + msb(ident, 11) + [0, 0, 1, 0, 0, 0] + msb(len(data), 4)
    for b in data:
        head += msb(b, 8)
    bits = stuff(head)
    count = (len(bits) - len(head)) % 8
    gray = msb(count ^ (count >> 1), 3)
    field = [1 - bits[-1]] + gray + [sum(gray) % 2]
    crc = msb(crc17, 17)
    for i in range(0, 17, 4):
        field += [1 - field[-1]] + crc[i:i + 4]
    raw = bits + field
    for i in range(len(bits), len(raw)):
        expect(raw[i - 5:i + 1] not in ([0] * 5 + [1], [1] * 5 + [0]),
               'test frame must not look dynamically stuffed inside the CRC field')
    return raw + tail()


def capture(*frames: list) -> list:
    out = [1] * 16
    for f in frames:
        for b in f:
            out += [b] * SPB
        out += [1] * (SPB * 4)
    return out


def test_crc15_check_value():
    bits = [b for c in b'123456789' for b in msb(c, 8)]
    expect(crc15(bits) == 0x059E, 'CRC-15/CAN check value')


def test_can_crc_mismatch_is_reported():
    good, bad = frame(0x123, b'\x11\x22'), frame(0x123, b'\x11\x22', crc_xor=0x0001)
    res = run(CAN, capture(good, bad), samplerate=RATE)
    crcs = [t for t in res.texts('can-1', 'crc-sequence')]
    expect(len(crcs) == 2, f'CRC fields {crcs}', res)
    warnings = res.texts('can-1', 'warning')
    expect(warnings == ['CRC is invalid'], f'warnings {warnings}', res)
    expect(res.of('A', 'can-1', 'warning')[0].ss > res.of('A', 'can-1', 'crc-sequence')[0].es,
           'the warning belongs to the second frame', res)
    py = res.python('can-1')
    expect(py == ["('standard', 291, 'data', 2, [17, 34])"] * 2, f'frames {py}', res)


def test_can_fd_crc_value_excludes_stuff_count():
    res = run(CAN, capture(fd_frame(0x0A5, b'\x5A\x3C', 0x0A5A5)), samplerate=RATE)
    crcs = res.texts('can-1', 'crc-sequence')
    expect(crcs == ['CRC-17 sequence: 0xa5a5'], f'CRC field {crcs}', res)
    expect(not res.texts('can-1', 'warning'), 'no warnings', res)
    py = res.python('can-1')
    expect(py == ["('standard', 165, None, 2, [90, 60])"], f'frame {py}', res)
