"""REQ-FUNC-1477f1de, REQ-FUNC-c61ac674, REQ-FUNC-1c7cea8e: JTAG, cJTAG, EJTAG and SWD."""

from harness import expect, expect_texts, run

MHZ = 1_000_000

# (tms, tdi, tdo) per TCK cycle from TEST-LOGIC-RESET: a 4-bit DR scan with
# a SHIFT -> EXIT1 -> PAUSE -> EXIT2 -> SHIFT excursion after bit 1.
# Bits shifted LSB first: TDI 1, 0, 1, 1 and TDO 0, 1, 1, 0.
PAUSED_SCAN = [(0, 0, 0), (1, 0, 0), (0, 0, 0), (0, 0, 0),
               (0, 1, 0), (1, 0, 1), (0, 0, 0), (1, 0, 0), (0, 0, 0),
               (0, 1, 1), (1, 1, 0), (1, 0, 0), (0, 0, 0)]


def jtag_cycles(cycles: list) -> list:
    """tdi=bit0, tdo=bit1, tck=bit2, tms=bit3."""
    out = []
    for tms, tdi, tdo in cycles:
        v = (tms << 3) | (tdo << 1) | tdi
        out += [v] * 4 + [v | 0x04] * 4
    return out + [0] * 8


def bitstrings(res, inst: str) -> list:
    return [p.split(', [[')[0] for p in res.python(inst) if p.startswith("['DR T")]


def test_jtag_pause_excursion_adds_no_bits():
    res = run('jtag', jtag_cycles([(1, 0, 0)] * 5 + PAUSED_SCAN), samplerate=MHZ)
    expect(bitstrings(res, 'jtag-1') == ["['DR TDI', ['1101'", "['DR TDO', ['0110'"],
           f'bitstrings {bitstrings(res, "jtag-1")}', res)


def cjtag_oscan1(cycles: list) -> list:
    """tckc=bit0, tmsc=bit1: escape (6 TMSC edges), 13-bit OAC, then OScan1.

    TMSC changes only while TCKC is low, after the falling edge, so only the
    escape toggles count as TMSC edges. The first OScan1 packet after the
    OAC has no nTDI slot.
    """
    out = [0] * 8
    prev = 0

    def clock(tmsc: int, toggles: int = 0):
        nonlocal prev
        level = tmsc << 1
        out.extend([prev] * 2 + [level] * 2 + [level | 1] * 2)
        for _ in range(toggles):
            level ^= 2
            out.extend([level | 1] * 2)
        out.extend([level | 1] * 2)
        prev = level

    clock(0, toggles=6)
    for _ in range(13):
        clock(1)
    for n, (tms, tdi, tdo) in enumerate(cycles):
        if n:
            clock(1 - tdi)
        clock(tms)
        clock(tdo)
    return out + [prev] * 8


def test_cjtag_pause_excursion_adds_no_bits():
    res = run('cjtag', cjtag_oscan1(PAUSED_SCAN), samplerate=MHZ)
    expect(bitstrings(res, 'cjtag-1') == ["['DR TDI', ['1101'", "['DR TDO', ['0110'"],
           f'bitstrings {bitstrings(res, "cjtag-1")}', res)


def ejtag_control_scans(tdo_values: list) -> list:
    """Select the CONTROL register (IR 0x0A), then one 32-bit DR scan per value."""
    cycles = [(1, 0, 0)] * 5 + [(0, 0, 0), (1, 0, 0), (1, 0, 0), (0, 0, 0), (0, 0, 0)]
    ir = 0x0A
    cycles += [(1 if i == 4 else 0, (ir >> i) & 1, 0) for i in range(5)]
    cycles += [(1, 0, 0), (0, 0, 0)]
    for value in tdo_values:
        cycles += [(1, 0, 0), (0, 0, 0), (0, 0, 0)]
        cycles += [(1 if i == 31 else 0, 0, (value >> i) & 1) for i in range(32)]
        cycles += [(1, 0, 0), (0, 0, 0)]
    return jtag_cycles(cycles)


def test_jtag_ejtag_parses_the_scan_that_just_ended():
    res = run('jtag,jtag_ejtag', ejtag_control_scans([1 << 21, 0]), samplerate=MHZ)
    halt = [t for t in res.texts('jtag_ejtag-1', 'control_field_out')
            if 'system bus clock' in t]
    expect(halt == ['Internal system bus clock is stopped',
                    'Internal system bus clock is running'], f'Halt field {halt}', res)


def swd_cycles(bits: list) -> list:
    """swclk=bit0, swdio=bit1; each bit is on SWDIO at both clock edges of its cycle."""
    out, prev = [0] * 8, bits[0]
    for b in bits:
        out += [prev << 1] * 2 + [b << 1] * 2 + [(b << 1) | 1] * 4
        prev = b
    return out + [prev << 1] * 8


def swd_dp_read(value: int) -> list:
    data = [(value >> i) & 1 for i in range(32)]
    return [1, 0, 1, 0, 0, 1, 0, 1] + [1, 0, 0] + data + [sum(data) % 2] + [0]


def test_swd_strict_start_decodes_after_line_reset():
    bits = [1] * 60 + [0, 0] + swd_dp_read(0x2BA01477) + [0] * 8
    for strict in ('yes', 'no'):
        res = run('swd:strict_start=' + strict, swd_cycles(bits), samplerate=MHZ)
        expect(not res.log_text(), f'strict_start={strict}: log {res.log_text()}', res)
        expect_texts(res, ['LINERESET', 'IDCODE', 'OK', '0x2ba01477'], inst='swd-1')
        expect("['DP_READ', (0, 731911287, 'OK')]" in res.python('swd-1'),
               f'strict_start={strict}: packets {res.python("swd-1")}', res)
