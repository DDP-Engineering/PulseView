"""REQ-FUNC-587b748f: characterize decoders that read logic lines directly."""

import ctypes
import threading

from harness import LIBDIR, expect, expect_contains, expect_log, expect_seq, run
from signals import manchester, merge, pulses

MHZ = 1_000_000


def nec_frame(addr: int, cmd: int, us: float = 1.0) -> list:
    """Active-low NEC frame; us is microseconds per sample."""
    spec = [(1, 2000), (0, 9000), (1, 4500)]
    for byte in (addr, addr ^ 0xFF, cmd, cmd ^ 0xFF):
        for i in range(8):
            spec += [(0, 560), (1, 1690 if (byte >> i) & 1 else 560)]
    spec += [(0, 560), (1, 20000)]
    return pulses([(level, round(n / us)) for level, n in spec])


def test_irmp_nec_at_library_rate_and_oversampled():
    for rate, us in ((20_000, 50), (MHZ, 1)):
        res = run('ir_irmp', nec_frame(0x04, 0x08, us), samplerate=rate)
        expect_contains(res, 'ir_irmp-1', 'Protocol: NEC (2), Address 0xfb04, Command: 0x0008, '
                        'Flags: -')
        frames = res.of('A', 'ir_irmp-1', 'packet')
        expect(len(frames) == 1, f'{len(frames)} frames at {rate} Hz', res)


def test_irmp_polarity_active_high():
    inverted = [1 - v for v in nec_frame(0x10, 0x20, 50)]
    res = run('ir_irmp:polarity=active-high', inverted, samplerate=20_000)
    expect_contains(res, 'ir_irmp-1', 'NEC', 'Command: 0x0020')


def test_irmp_refuses_bad_samplerate_and_missing_library():
    res = run('ir_irmp', nec_frame(0x04, 0x08, 50), samplerate=30_000)
    expect_log(res, r'SamplerateError: .*multiple of library samplerate \(20000\)')
    expect(not res.of('A'), 'no annotations at 30 kHz', res)
    res = run('ir_irmp', nec_frame(0x04, 0x08, 50), samplerate=20_000,
              env={'LD_LIBRARY_PATH': '/nonexistent'})
    expect_log(res, r'LibraryError')
    expect(not res.of('A'), 'no annotations without libirmp', res)


def test_irmp_instance_lock_is_exclusive():
    lib = ctypes.CDLL(str(LIBDIR / 'libirmp.so'))
    lib.irmp_instance_alloc.restype = ctypes.c_void_p
    lib.irmp_instance_lock.argtypes = [ctypes.c_void_p, ctypes.c_int]
    lib.irmp_instance_unlock.argtypes = [ctypes.c_void_p]
    a, b = lib.irmp_instance_alloc(), lib.irmp_instance_alloc()
    got = {}
    expect(lib.irmp_instance_lock(a, 1) == 0, 'blocking lock returns 0')

    def try_b(key):
        got[key] = lib.irmp_instance_lock(b, 0)
    t = threading.Thread(target=try_b, args=('busy',))
    t.start()
    t.join()
    lib.irmp_instance_unlock(a)
    t = threading.Thread(target=try_b, args=('free',))
    t.start()
    t.join()
    # Both calls follow the header: 0 when the lock is taken, non-zero when not.
    expect(got['busy'] != 0 and got['free'] == 0, f'trylock results {got}')
    lib.irmp_instance_unlock(b)


def test_ir_nec_address_and_command():
    res = run('ir_nec', nec_frame(0x04, 0x08), samplerate=MHZ)
    expect_contains(res, 'ir_nec-1', 'Address: 0x04', 'Command: 0x08')


def test_ir_rc5_frame():
    bits = [1, 1, 0] + [(5 >> i) & 1 for i in range(4, -1, -1)] + \
        [(0x35 >> i) & 1 for i in range(5, -1, -1)]
    line = [1] * 3000 + manchester(bits, 889, one_is_rising=False) + [1] * 5000
    res = run('ir_rc5', line, samplerate=MHZ)
    expect_contains(res, 'ir_rc5-1', 'Address: 5', 'Command: 53')


def crc8_maxim(data: bytes) -> int:
    crc = 0
    for byte in data:
        for _ in range(8):
            mix = (crc ^ byte) & 1
            crc >>= 1
            if mix:
                crc ^= 0x8C
            byte >>= 1
    return crc


class OneWire:
    """Standard-speed 1-Wire line at 1 sample per microsecond."""

    def __init__(self):
        self.spec = [(1, 100)]

    def reset(self, recovery: int = 350):
        # recovery=330 starts the next slot exactly 480 us after the reset pulse ends.
        self.spec += [(0, 480), (1, 30), (0, 120), (1, recovery)]
        return self

    def byte(self, value: int, tight: bool = False):
        # Tight slots last exactly the 60 us minimum: the next slot starts on
        # the sample the previous one ends.
        one, zero = ([(0, 6), (1, 54)], [(0, 59), (1, 1)]) if tight else \
            ([(0, 6), (1, 64)], [(0, 60), (1, 10)])
        for i in range(8):
            self.spec += one if (value >> i) & 1 else zero
        return self

    def samples(self) -> list:
        return pulses(self.spec + [(1, 200)])


ROM = bytes([0x42, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66])
ROM += bytes([crc8_maxim(ROM)])


def test_onewire_read_rom_and_match_rom():
    line = OneWire().reset().byte(0x33)
    for b in ROM:
        line.byte(b)
    line.reset().byte(0x55)
    for b in ROM:
        line.byte(b)
    line.byte(0x44)
    res = run('onewire_link,onewire_network,ds28ea00', line.samples(), samplerate=MHZ)
    rom = int.from_bytes(ROM, 'little')
    expect_contains(res, 'onewire_network-1', 'Read ROM', 'Match ROM', '0x%016x' % rom)
    expect_contains(res, 'ds28ea00-1', 'Convert temperature')
    py = res.python('onewire_link-1')
    expect("['RESET/PRESENCE', True]" in py and "['BIT', 1]" in py, 'link packets', res)
    expect('[\'ROM\', %d]' % rom in res.python('onewire_network-1'), 'ROM packet', res)


def test_onewire_slots_on_window_boundaries():
    line = OneWire().reset(recovery=330).byte(0x33, tight=True)
    for b in ROM:
        line.byte(b, tight=True)
    res = run('onewire_link,onewire_network', line.samples(), samplerate=MHZ)
    rom = int.from_bytes(ROM, 'little')
    bits = [p for p in res.python('onewire_link-1') if p.startswith("['BIT'")]
    expect(len(bits) == 72, f'{len(bits)} of 72 bits', res)
    expect_contains(res, 'onewire_network-1', 'Read ROM', '0x%016x' % rom)


def jtag_idcode(idcode: int) -> list:
    """tdi=bit0, tdo=bit1, tck=bit2, tms=bit3: reset, shift a 32-bit DR."""
    clocks = [(1, 0)] * 5 + [(0, 0), (1, 0), (0, 0), (0, 0)]
    for i in range(32):
        clocks.append((1 if i == 31 else 0, (idcode >> i) & 1))
    clocks += [(1, 0), (0, 0), (0, 0)]
    out = []
    for tms, tdo in clocks:
        v = (tms << 3) | (tdo << 1)
        out += [v] * 4 + [v | 0x04] * 4
    return out + [0] * 8


def test_jtag_idcode_scan():
    res = run('jtag', jtag_idcode(0x4BA00477), samplerate=MHZ)
    states = [p for p in res.python('jtag-1') if p.startswith("['NEW STATE'")]
    for want in ('RUN-TEST/IDLE', 'SELECT-DR-SCAN', 'CAPTURE-DR', 'SHIFT-DR', 'EXIT1-DR',
                 'UPDATE-DR'):
        expect(any(want in s for s in states), f'missing state {want}', res)
    bits = format(0x4BA00477, '032b')
    expect(any(p.startswith("['DR TDO', ['%s'" % bits) for p in res.python('jtag-1')),
           'DR TDO bitstring MSB first', res)


def microwire(frames: list) -> list:
    """cs=bit0, sk=bit1, si=bit2, so=bit3; frames are [(si, so), ...] bit lists.

    SI is stable around the SK rising edge, where the slave samples it. The
    slave changes SO on that rising edge, so a bit's SO value holds through
    the falling edge that follows, where the master samples it.
    """
    out = [0] * 8
    for bits in frames:
        out += [1] * 4
        prev_so = 0
        for si, so in bits:
            out += [1 | (si << 2) | (prev_so << 3)] * 4 + [3 | (si << 2) | (so << 3)] * 4
            prev_so = so
        out += [1 | (prev_so << 3)] * 4 + [0] * 8
    return out


def test_microwire_and_eeprom93xx_read_then_write():
    addr = [(0x15 >> i) & 1 for i in range(5, -1, -1)]
    data = [(0xBEEF >> i) & 1 for i in range(15, -1, -1)]
    # A 93Cxx drives its dummy 0 while the last address bit is clocked in,
    # so the 16 data bits follow the address with no extra clock.
    read = [(1, 0), (1, 0), (0, 0)] + [(a, 0) for a in addr] + [(0, d) for d in data]
    write = [(1, 0), (0, 0), (1, 0)] + [(a, 0) for a in addr] + [(d, 0) for d in data]
    res = run('microwire,eeprom93xx:addresssize=6', microwire([read, write]), samplerate=MHZ)
    expect(len(res.python('microwire-1')) == 2, 'one packet per chip-select period', res)
    texts = res.texts('eeprom93xx-1')
    expect(texts == ['Read word', 'Address: 0x0015', 'Data: 0xbeef',
                     'Write word', 'Address: 0x0015', 'Data: 0xbeef'], f'eeprom93xx {texts}', res)
    expect(any(i.cls == 'address' for i in res.of('B', 'eeprom93xx-1')), 'binary address', res)


def test_parallel_items_and_words():
    items = [0x12, 0x34, 0x56, 0x78]
    out = [0] * 4
    for it in items:
        out += [it] * 4 + [it | 0x100] * 4
    out += [0] * 4
    chans = ':'.join('d%d=%d' % (i, i) for i in range(8))
    for endian, words in (('little', [0x3412, 0x7856]), ('big', [0x1234, 0x5678])):
        res = run('parallel:clk=8:%s:wordsize=2:endianness=%s' % (chans, endian), out,
                  samplerate=MHZ, unitsize=2)
        py = res.python('parallel-1')
        expect(["['ITEM', (%d, 8)]" % i for i in items] ==
               [p for p in py if p.startswith("['ITEM'")], f'items {py}', res)
        expect(["['WORD', (%d, 8, 2)]" % w for w in words] ==
               [p for p in py if p.startswith("['WORD'")], f'{endian} words {py}', res)


def test_parallel_items_wider_than_eight_bits():
    items = [0x1FF, 0x100, 0x0AB]
    out = [0] * 4
    for it in items:
        out += [it] * 4 + [it | 0x200] * 4
    out += [0] * 4
    chans = ':'.join('d%d=%d' % (i, i) for i in range(9))
    res = run('parallel:clk=9:%s' % chans, out, samplerate=MHZ, unitsize=2)
    py = [p for p in res.python('parallel-1') if p.startswith("['ITEM'")]
    expect(py == ["['ITEM', (%d, 9)]" % i for i in items], f'items {py}', res)
    blobs = [i.text for i in res.of('B', 'parallel-1')]
    expect(blobs == ['01ff', '0100', '00ab'], f'binary {blobs}', res)


def test_counter_edges_and_words():
    res = run('counter:divider=4', ([0] * 5 + [1] * 5) * 5, samplerate=MHZ)
    expect(res.texts('counter-1', 'edge_count')[-1:] == ['9'], 'edge count', res)
    expect(res.texts('counter-1', 'word_count')[-1:] == ['2'], 'word count', res)


def test_graycode_quadrature_count():
    seq = [0, 1, 3, 2] * 3 + [0]
    out = []
    for v in seq:
        out += [v] * 10
    res = run('graycode:d0=0:d1=1', out, samplerate=MHZ)
    # 13 states, 12 steps: the last state is never annotated.
    expect(res.texts('graycode-1', 'count') == [str(i) for i in range(12)], 'counts', res)


def test_numbers_and_state_signed_and_unsigned():
    out = [0] * 4
    for v in (0x05, 0xFB, 0x00):
        out += [v << 1] * 4 + [(v << 1) | 1] * 4
    chans = ':'.join('bit%d=%d' % (i, i + 1) for i in range(8))
    res = run('numbers_and_state:clk=0:%s:interp=signed' % chans, out + [0] * 4,
              samplerate=MHZ, unitsize=2)
    py = res.python('numbers_and_state-1')
    expect("('NUMBER', 5)" in py and "('NUMBER', -5)" in py, f'signed numbers {py}', res)
    expect("('RAW', (8, 251))" in py, 'raw pattern', res)


def test_timing_pwm_and_jitter_measurements():
    wave = ([1] * 25 + [0] * 75) * 4
    res = run('pwm', wave, samplerate=MHZ)
    expect_contains(res, 'pwm-1', '25.000000%', '10.000 kHz', '100.0 μs')
    meta = [i.text for i in res.of('M', 'pwm-1')]
    expect(meta and meta[0] == '25.0', f'pwm average duty meta {meta}', res)
    res = run('timing', wave, samplerate=MHZ)
    expect_contains(res, 'timing-1', '25.0', '75.0')
    clk = ([1] * 50 + [0] * 50) * 4
    sig = [0] * 10 + clk[:-10]
    res = run('jitter', merge({0: clk, 1: sig}), samplerate=MHZ)
    expect_contains(res, 'jitter-1', '10')


def test_stepper_motor_position():
    out = [2] * 4
    for _ in range(5):
        out += [3] * 4 + [2] * 4
    for _ in range(2):
        out += [1] * 4 + [0] * 4
    res = run('stepper_motor', out, samplerate=MHZ)
    # Each position spans to the next step, so the final step is not shown.
    expect_seq(res, ['1 steps', '2 steps', '3 steps', '4 steps', '5 steps', '4 steps'],
               inst='stepper_motor-1', cls='position')


def test_seven_segment_digits():
    out = []
    for v in (0x06, 0x4F, 0x7F, 0x6D):
        out += [v] * 10
    res = run('seven_segment', out + [0] * 10, samplerate=MHZ)
    expect(res.texts('seven_segment-1')[:4] == ['1', '3', '8', '5'], 'digits', res)


def test_wiegand_26_bit_frame():
    bits = [1] + [(0x5A1234 >> i) & 1 for i in range(23, -1, -1)] + [0]
    d0, d1 = [1] * 100, [1] * 100
    for b in bits:
        low = [0] * 5 + [1] * 95
        d0 += low if b == 0 else [1] * 100
        d1 += low if b == 1 else [1] * 100
    res = run('wiegand', merge({0: d0 + [1] * 1000, 1: d1 + [1] * 1000}), samplerate=100_000)
    expect(len(res.of('A', 'wiegand-1', 'bit')) == 26, '26 bits', res)
    expect_contains(res, 'wiegand-1', '1' + format(0x5A1234, '024b') + '0')
