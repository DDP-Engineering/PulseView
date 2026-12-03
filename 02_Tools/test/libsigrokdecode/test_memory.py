"""REQ-FUNC-e2581f60, REQ-FUNC-a090485a, REQ-FUNC-d6c26aa2: I2C and SPI memory decoders."""

from harness import expect, expect_contains, expect_texts, run
from signals import I2C, spi

RATE = 1_000_000
SPI4 = 'spi:clk=0:mosi=1:miso=2:cs=3'
EEPROM_2B = 'i2c,eeprom24xx:chip=microchip_24lc64'


def eeprom_ops(res) -> list:
    return res.texts('eeprom24xx-1', 'byte-write') + res.texts('eeprom24xx-1', 'page-write') + \
        res.texts('eeprom24xx-1', 'random-read') + res.texts('eeprom24xx-1', 'seq-random-read')


def test_eeprom24xx_two_address_byte_transfers():
    bus = I2C().write(0x50, b'\x01\x23\x42').write(0x50, b'\x01\x23\x42\x43')
    bus.write(0x50, b'\x01\x23', stop=False).read(0x50, b'\x77')
    bus.write(0x50, b'\x01\x23', stop=False).read(0x50, b'\x77\x78')
    res = run(EEPROM_2B, bus.samples(), samplerate=RATE)
    expect(eeprom_ops(res) == ['Byte write (addr=0123, 1 byte): 42',
                               'Page write (addr=0123, 2 bytes): 42 43',
                               'Random access read (addr=0123, 1 byte): 77',
                               'Sequential random read (addr=0123, 2 bytes): 77 78'],
           f'operations {eeprom_ops(res)}', res)


def test_eeprom24xx_address_only_write_on_two_address_byte_part():
    bus = I2C().write(0x50, b'\x01\x23').write(0x50, b'\x01\x23\x42')
    res = run(EEPROM_2B, bus.samples(), samplerate=RATE)
    expect(not res.log_text(), f'log {res.log_text()}', res)
    expect(eeprom_ops(res) == ['Byte write (addr=0123, 1 byte): 42'],
           f'operations {eeprom_ops(res)}', res)


def test_eeprom24xx_sequential_current_address_read():
    bus = I2C().read(0x50, b'\x11\x22\x33').read(0x50, b'\x44')
    res = run('i2c,eeprom24xx', bus.samples(), samplerate=RATE)
    expect_texts(res, ['Sequential current address read: 11 22 33'], inst='eeprom24xx-1',
                 cls='seq-cur-addr-read')
    expect_texts(res, ['Current address read: 44'], inst='eeprom24xx-1', cls='cur-addr-read')
    blobs = [i.text for i in res.of('B', 'eeprom24xx-1')]
    expect(blobs == ['112233', '44'], f'binary {blobs}', res)


def test_spiflash_atmel_device_name():
    xfers = [([0x9F, 0, 0, 0], [0xFF, 0x1F, 0x28, 0x00])]
    res = run(SPI4 + ',spiflash:chip=atmel_at25128', spi(xfers), samplerate=RATE)
    texts = res.texts('spiflash-1')
    expect(not any('Unknown command' in t for t in texts), f'texts {texts}', res)
    expect_contains(res, 'spiflash-1', 'Device = Atmel Unknown')


def test_spiflash_wrsr_takes_written_status_from_mosi():
    # MISO floats high during WRSR; the written status has WEL (bit 1) clear.
    # Sector erase then warns that WREN might be missing.
    xfers = [([0x01, 0x00], [0xFF, 0xFF]), ([0x20, 0, 0x10, 0], [0xFF] * 4)]
    res = run(SPI4 + ',spiflash', spi(xfers), samplerate=RATE)
    expect_texts(res, ['Warning: WREN might be missing'], inst='spiflash-1')
    xfers = [([0x01, 0x02], [0x00, 0x00]), ([0x20, 0, 0x10, 0], [0xFF] * 4)]
    res = run(SPI4 + ',spiflash', spi(xfers), samplerate=RATE)
    texts = res.texts('spiflash-1')
    expect('Warning: WREN might be missing' not in texts, f'texts {texts}', res)


def sd_command(cmd: int, arg: int = 0) -> list:
    return [0x40 | cmd] + list(arg.to_bytes(4, 'big')) + [0x01]


def sd_bus(*steps: tuple) -> list:
    """steps: ('cmd', index, arg, r1) or ('read', data) after a CMD17."""
    mosi, miso = [], []
    for step in steps:
        if step[0] == 'cmd':
            _, cmd, arg, r1 = step
            mosi += sd_command(cmd, arg) + [0xFF, 0xFF]
            miso += [0xFF] * 7 + [r1]
        else:
            data = step[1]
            mosi += [0xFF] * (len(data) + 4)
            miso += [0xFF, 0xFE] + list(data) + [0x12, 0x34]
        mosi += [0xFF]
        miso += [0xFF]
    return spi([(mosi, miso)])


def sd_bits(res) -> list:
    return res.texts('sdcard_spi-1', 'bit')


def test_sdcard_spi_r1_error_flags():
    res = run(SPI4 + ',sdcard_spi', sd_bus(('cmd', 16, 4, 0x20), ('cmd', 16, 4, 0x40)),
              samplerate=RATE)
    bits = sd_bits(res)
    expect(bits.count('Misaligned address used in command') == 1, f'bits {bits}', res)
    expect(bits.count('Command argument outside allowed range') == 1, f'bits {bits}', res)
    expect(bits.count('No error in the sequence of erase commands') == 2, f'bits {bits}', res)


def test_sdcard_spi_unknown_acmd():
    res = run(SPI4 + ',sdcard_spi', sd_bus(('cmd', 55, 0, 0x01), ('cmd', 22, 0, 0x00),
                                           ('cmd', 16, 4, 0x00)), samplerate=RATE)
    expect(not res.log_text(), f'log {res.log_text()}', res)
    r1 = res.texts('sdcard_spi-1', 'r1')
    expect(r1 == ['R1: 0x01', 'R1: 0x00', 'R1: 0x00'], f'R1 responses {r1}', res)
    expect_contains(res, 'sdcard_spi-1', 'Set the block length to 4 bytes')


def test_sdcard_spi_two_single_block_reads():
    res = run(SPI4 + ',sdcard_spi', sd_bus(('cmd', 16, 4, 0x00), ('cmd', 17, 0, 0x00),
                                           ('read', b'\x01\x02\x03\x04'), ('cmd', 17, 4, 0x00),
                                           ('read', b'\x05\x06\x07\x08')), samplerate=RATE)
    blocks = [t for t in res.texts('sdcard_spi-1', 'cmd17') if t.startswith('Block data')]
    expect(blocks == ['Block data: [1, 2, 3, 4]', 'Block data: [5, 6, 7, 8]'],
           f'blocks {blocks}', res)
