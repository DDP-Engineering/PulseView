"""REQ-FUNC-c3919232, REQ-FUNC-955c6eab: usb_request SETUP handling and EDID CEA blocks."""

from harness import FIXTURES, expect, expect_contains, run
from signals import I2C

RATE = 1_000_000
PROBE_PATH = {'SIGROKDECODE_PATH': str(FIXTURES / 'decoders')}
SYNC, SETUP, DATA0, ACK = '00000001', '10110100', '11000011', '01001011'


def usb_script(packets: list) -> tuple:
    spec = 'probe_usb_packet:script=%s,usb_request' % repr(packets).encode().hex()
    samples = ([0] * 20 + [1] * 20) * len(packets) + [0] * 20
    return spec, samples


def setup_transfer(data: list) -> list:
    return [['TOKEN', 'SETUP', [SYNC, SETUP, 3, 0, 0]],
            ['DATA', 'DATA0', [SYNC, DATA0, data, 0]],
            ['HANDSHAKE', 'ACK', [SYNC, ACK]]]


def test_usb_request_short_setup_data_is_an_error():
    get_status = [0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00]
    for short in ([], [0x80, 0x06, 0x00]):
        spec, samples = usb_script(setup_transfer(short) + setup_transfer(get_status))
        res = run(spec, samples, samplerate=RATE, env=PROBE_PATH)
        expect(not res.log_text(), f'{short}: log {res.log_text()}', res)
        errors = res.texts('usb_request-1', 'error')
        expect(errors == ['ERR: SETUP data has %d bytes, expected 8' % len(short)],
               f'{short}: errors {errors}', res)
        expect(res.of('B', 'usb_request-1'), f'{short}: the next SETUP is still decoded', res)


def cea_extension(blocks: bytes) -> bytes:
    return bytes([0x02, 0x03, 4 + len(blocks), 0x00]) + blocks


def test_edid_cea_data_block_of_31_bytes():
    vics = bytes(range(1, 32))
    ext = cea_extension(bytes([(2 << 5) | len(vics)]) + vics)
    bus = I2C().write(0x50, b'\x80', stop=False).read(0x50, ext)
    res = run('i2c,edid', bus.samples(), samplerate=RATE)
    expect_contains(res, 'edid-1', '2: Video Data Block',
                    'VIC: ' + ', '.join(str(v) for v in vics))
