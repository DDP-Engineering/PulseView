"""REQ-FUNC-a7e8c8bb: characterize uart, spi, i2c and the decoders stacked on them."""

from harness import expect, expect_log, expect_seq, expect_texts, run
from signals import I2C, merge, spi, uart, uart_break

RATE = 1_000_000
SPB = 10
UART = 'uart:rx=0:baudrate=100000'


def ptypes(res, inst: str) -> list:
    return [t.split(',')[0].strip("[ '") for t in res.python(inst)]


def test_uart_8n1_data_and_packets():
    res = run(UART, uart(b'Hi\x00\xff', SPB), samplerate=RATE)
    expect_seq(res, ['48', '69', '00', 'FF'], cls='rx-data')
    expect(ptypes(res, 'uart-1')[:4] == ['STARTBIT', 'DATA', 'STOPBIT', 'FRAME'],
           f'packet order {ptypes(res, "uart-1")[:6]}', res)
    py = res.python('uart-1')
    expect(py[1].startswith("['DATA', 0, (72, [[0, ") and py[3] == "['FRAME', 0, (72, True)]",
           f'DATA/FRAME packets {py[:4]}', res)
    expect([i.text for i in res.of('B', 'uart-1', 'rx')] == ['48', '69', '00', 'ff'],
           'binary rx bytes', res)


def test_uart_tx_line_and_formats():
    samples = merge({0: uart(b'A', SPB), 1: uart(b'z', SPB, idle=40)})
    res = run('uart:rx=0:tx=1:baudrate=100000:format=ascii', samples, samplerate=RATE)
    expect_seq(res, ['A'], cls='rx-data')
    expect_seq(res, ['z'], cls='tx-data')
    for fmt, want in (('dec', '65'), ('oct', '101'), ('bin', '01000001')):
        res = run(UART + ':format=' + fmt, uart(b'A', SPB), samplerate=RATE)
        expect_seq(res, [want], cls='rx-data')


def test_uart_7e2_parity_ok_and_error():
    good = uart(b'\x41', SPB, bits=7, parity='even', stop=2)
    bad = uart(b'\x41', SPB, bits=7, parity='odd', stop=2, idle=0)
    res = run(UART + ':data_bits=7:parity=even:stop_bits=2.0', good + bad, samplerate=RATE)
    expect_seq(res, ['41', '41'], cls='rx-data')
    expect(len(res.of('A', cls='rx-parity-ok')) == 1, 'one parity OK', res)
    expect(len(res.of('A', cls='rx-parity-err')) == 1, 'one parity error', res)
    # 0x41 has two set bits: even parity expects 0, the odd-parity frame sends 1.
    expect("['PARITY ERROR', 0, (0, 1)]" in res.python('uart-1'),
           'PARITY ERROR payload is (expected, actual)', res)
    flipped = run(UART + ':data_bits=7:parity=odd:stop_bits=2.0', good, samplerate=RATE)
    expect("['PARITY ERROR', 0, (1, 0)]" in flipped.python('uart-1'),
           'PARITY ERROR payload is (expected, actual) when the bit is 0', flipped)


def test_uart_msb_first_and_inverted():
    res = run(UART + ':bit_order=msb-first', uart(b'\x82', SPB, lsb=False), samplerate=RATE)
    expect_seq(res, ['82'], cls='rx-data')
    res = run(UART + ':invert_rx=yes', uart(b'\x5a', SPB, invert=True), samplerate=RATE)
    expect_seq(res, ['5A'], cls='rx-data')


def test_uart_break_condition():
    res = run(UART, uart_break(SPB) + uart(b'U', SPB), samplerate=RATE)
    expect(len(res.of('A', cls='rx-break')) == 1, 'one break annotation', res)
    expect("['BREAK', 0, 0]" in res.python('uart-1'), 'BREAK packet', res)
    expect_texts(res, ['55'], cls='rx-data')


def test_spi_mode0_with_cs():
    samples = spi([([0xA5, 0x3C], [0x5A, 0xC3])])
    res = run('spi:clk=0:mosi=1:miso=2:cs=3', samples, samplerate=RATE)
    expect_seq(res, ['A5', '3C'], cls='mosi-data')
    expect_seq(res, ['5A', 'C3'], cls='miso-data')
    py = res.python('spi-1')
    expect(py[0] == "['CS-CHANGE', None, 1]" and "['CS-CHANGE', 1, 0]" in py, f'cs {py[:2]}', res)
    expect("['DATA', 165, 90]" in py and "['DATA', 60, 195]" in py, 'DATA packets', res)
    expect("['TRANSFER', [Data(ss=" in ''.join(py) or any('TRANSFER' in p for p in py),
           'TRANSFER packet', res)
    expect_texts(res, ['A5 3C'], cls='mosi-transfer')


def test_spi_mode3_wordsize_and_bitorder():
    samples = spi([([0xC3], [0x18])], cpol=1, cpha=1)
    res = run('spi:clk=0:mosi=1:miso=2:cs=3:cpol=1:cpha=1', samples, samplerate=RATE)
    expect_seq(res, ['C3'], cls='mosi-data')
    expect_seq(res, ['18'], cls='miso-data')
    samples = spi([([0x1234], [0xBEEF])], bits=16, lsb=True)
    res = run('spi:clk=0:mosi=1:miso=2:cs=3:wordsize=16:bitorder=lsb-first', samples,
              samplerate=RATE)
    expect_seq(res, ['1234'], cls='mosi-data')
    expect_seq(res, ['BEEF'], cls='miso-data')


def test_spi_without_cs():
    samples = spi([([0x81, 0x7E], [0x00, 0xFF])])
    res = run('spi:clk=0:mosi=1:miso=2', samples, samplerate=RATE)
    expect_seq(res, ['81', '7E'], cls='mosi-data')
    cs = [p for p in res.python('spi-1') if 'CS-CHANGE' in p]
    expect(cs == ["['CS-CHANGE', None, None]"], f'one CS-CHANGE without cs {cs}', res)
    # Chip decoders that need CS# learn from that packet that it is missing.
    res = run('spi:clk=0:mosi=1:miso=2,nrf24l01', samples, samplerate=RATE)
    expect_log(res, r'CS# pin required')


def test_spi_cs_deasserted_mid_word_is_warned():
    partial = spi([([0xA], [0x5])], bits=4)
    res = run('spi:clk=0:mosi=1:miso=2:cs=3', partial + spi([([0xA5], [0x5A])]),
              samplerate=RATE)
    expect_seq(res, ['CS# was deasserted during this data word!'], cls='warning')
    expect_seq(res, ['A5'], cls='mosi-data')


def i2c_write_read() -> list:
    bus = I2C().write(0x50, b'\x00\x10', stop=False).read(0x50, b'\xab\xcd')
    return bus.samples()


def test_i2c_write_repeated_start_read():
    res = run('i2c', i2c_write_read(), samplerate=RATE)
    texts = [t for t in res.texts('i2c-1') if not (len(t) == 1 and t in '01')]
    expect(texts == ['Start', 'Write', 'Address write: 50', 'ACK', 'Data write: 00', 'ACK',
                     'Data write: 10', 'ACK', 'Start repeat', 'Read', 'Address read: 50', 'ACK',
                     'Data read: AB', 'ACK', 'Data read: CD', 'NACK', 'Stop'], f'i2c {texts}', res)
    types = [p.split(',')[0].strip("[ '") for p in res.python('i2c-1')]
    types = [t for t in types if t != 'BITS']
    expect(types == ['START', 'ADDRESS WRITE', 'ACK', 'DATA WRITE', 'ACK', 'DATA WRITE', 'ACK',
                     'START REPEAT', 'ADDRESS READ', 'ACK', 'DATA READ', 'ACK', 'DATA READ',
                     'NACK', 'STOP'], f'i2c packets {types}', res)


def test_i2c_unshifted_address_is_display_only():
    res = run('i2c:address_format=unshifted', i2c_write_read(), samplerate=RATE)
    expect_texts(res, ['Address write: A0', 'Address read: A1'], inst='i2c-1')
    py = res.python('i2c-1')
    expect("['ADDRESS WRITE', 80]" in py and "['ADDRESS READ', 80]" in py,
           'ADDRESS payload is the 7-bit address in both formats', res)
    res = run('i2c:address_format=unshifted,eeprom24xx', eeprom_traffic(), samplerate=RATE)
    expect_texts(res, ['Byte write'], inst='eeprom24xx-1')


def two_slaves() -> list:
    bus = I2C().write(0x50, b'\x01').read(0x51, b'\x02').write(0x51, b'\x03')
    return bus.samples()


def test_i2cfilter_by_address_and_direction():
    res = run('i2c,i2cfilter:address=0x51', two_slaves(), samplerate=RATE)
    py = res.python('i2cfilter-1')
    expect("['ADDRESS READ', 81]" in py and "['ADDRESS WRITE', 81]" in py, 'both 0x51', res)
    expect(not any(', 80]' in p for p in py), 'no 0x50 packets', res)
    res = run('i2c,i2cfilter:address=0x51:direction=read', two_slaves(), samplerate=RATE)
    py = res.python('i2cfilter-1')
    expect("['DATA READ', 2]" in py and "['DATA WRITE', 3]" not in py, f'read only {py}', res)


def test_i2cdemux_streams_per_address():
    res = run('i2c,i2cdemux', two_slaves(), samplerate=RATE)
    protos = sorted({i.cls for i in res.of('P', 'i2cdemux-1')})
    expect(protos == ['i2c-0x50', 'i2c-0x51'], f'demux streams {protos}', res)
    expect("['DATA WRITE', 1]" in res.python('i2cdemux-1', 'i2c-0x50'), 'stream 0x50', res)


def test_i2cdemux_stop_without_address():
    # Without a samplerate i2c keeps decoding after a STOP, so a stray SCL
    # pulse and a second STOP reach i2cdemux with no address since the first.
    bus = I2C().write(0x50, b'').stop().write(0x50, b'')
    res = run('i2c,i2cdemux', bus.samples())
    expect(not res.log_text(), f'log {res.log_text()}', res)
    data = [p for p in res.python('i2cdemux-1', 'i2c-0x50') if 'DATA WRITE' in p]
    expect(data == ["['DATA WRITE', 1]", "['DATA WRITE', 2]"], f'stream 0x50 {data}', res)


def eeprom_traffic() -> list:
    bus = I2C().write(0x50, b'\x10\x42').write(0x50, b'\x20\x01\x02\x03')
    bus.write(0x50, b'\x10', stop=False).read(0x50, b'\x42\x43')
    return bus.samples()


def test_eeprom24xx_generic_transfers():
    res = run('i2c,eeprom24xx', eeprom_traffic(), samplerate=RATE)
    expect_texts(res, ['Byte write', 'Page write',
                       'Sequential random read (addr=10, 2 bytes): 42 43'], inst='eeprom24xx-1')
    blobs = [i.text for i in res.of('B', 'eeprom24xx-1')]
    expect('42' in blobs and '010203' in blobs and '4243' in blobs, f'binary {blobs}', res)


def test_ds1307_write_and_read_summary():
    regs = bytes([0x30, 0x45, 0x12, 0x03, 0x15, 0x06, 0x26])
    bus = I2C().write(0x68, b'\x00' + regs).write(0x68, b'\x00', stop=False).read(0x68, regs)
    res = run('i2c,ds1307', bus.samples(), samplerate=RATE)
    summaries = [t for t in res.texts('ds1307-1') if 'date/time' in t]
    expect(len(summaries) == 2, f'summaries {summaries}', res)
    expect(all('15.06.2026' in t and '12:45:30' in t for t in summaries), f'{summaries}', res)


def test_lm75_pointer_selects_register_for_reads():
    # The pointer write selects the temperature register; the later reads
    # have no pointer write and still read it. The one-byte read is dropped
    # at the next START instead of pairing with 0xFF. 0xFF80 is -0.5 degrees.
    bus = I2C().write(0x48, b'\x00', stop=False).read(0x48, b'\x19\x80').read(0x48, b'\x19')
    bus = bus.read(0x48, b'\xff\x80')
    res = run('i2c,lm75', bus.samples(), samplerate=RATE)
    expect_seq(res, ['Temperature: 25.5 \u00b0C', 'Temperature: -0.5 \u00b0C'],
               inst='lm75-1', cls='celsius')
    expect_seq(res, ['Temperature: 298.6 K', 'Temperature: 272.6 K'], inst='lm75-1', cls='kelvin')
    expect(not res.of('A', 'lm75-1', 'warning'), 'no read-only warning for a pointer write', res)


def test_lm75_pointer_write_with_data():
    bus = I2C().write(0x48, b'\x03\x50\x00').read(0x48, b'\x50\x00').write(0x48, b'\x01\x02')
    res = run('i2c,lm75', bus.samples(), samplerate=RATE)
    expect_seq(res, ['T_OS trip temperature: 80.0 \u00b0C'] * 2, inst='lm75-1', cls='celsius')
    config = res.texts('lm75-1', 'text')
    expect(len(config) == 1 and 'CMP/INT = interrupt' in config[0], f'config {config}', res)


def test_pca9571_and_tca6408a_logic_output():
    bus = I2C().write(0x25, b'\xa5').write(0x25, b'\x0f').read(0x25, b'\x0e')
    res = run('i2c,pca9571', bus.samples(), samplerate=RATE)
    logic = [i.text.split()[-1] for i in res.of('L', 'pca9571-1')]
    expect(logic == ['ff', 'a5', '0f'], f'pca9571 logic {logic}', res)
    expect(res.of('A', 'pca9571-1', 'warning'), 'read mismatch warning', res)
    bus = I2C().write(0x20, b'\x01\x3c')
    res = run('i2c,tca6408a', bus.samples(), samplerate=RATE)
    logic = [i.text.split()[-1] for i in res.of('L', 'tca6408a-1')]
    expect(logic == ['00', '3c'], f'tca6408a logic {logic}', res)


SPI4 = 'spi:clk=0:mosi=1:miso=2:cs=3'


def test_spiflash_commands():
    xfers = [([0x06], [0xFF]), ([0x05, 0x00], [0xFF, 0x02]),
             ([0x03, 0x00, 0x01, 0x00, 0x00, 0x00], [0xFF] * 4 + [0x11, 0x22]),
             ([0x9F, 0, 0, 0], [0xFF, 0xC2, 0x20, 0x15])]
    res = run(SPI4 + ',spiflash', spi(xfers), samplerate=RATE)
    texts = res.texts('spiflash-1')
    for want in ('Write enable', 'Read status register', 'Read data', 'Read identification'):
        expect(any(want in t for t in texts), f'missing {want!r}', res)


def test_nes_gamepad_and_rgb_led_spi():
    res = run(SPI4 + ',nes_gamepad', spi([([0], [0x7F]), ([0], [0x5E]), ([0], [0xFF]),
                                          ([0], [0x00])]), samplerate=RATE)
    expect_seq(res, ['A', 'A + Select + East', 'No button is pressed',
                     'Gamepad is not connected'], inst='nes_gamepad-1')
    res = run(SPI4 + ',rgb_led_spi', spi([([0xFF, 0x00, 0x80], [0, 0, 0])]), samplerate=RATE)
    expect_texts(res, ['#ff0080'], inst='rgb_led_spi-1')


def uart_stack(top: str, data: bytes, baud: int = 100000, extra: str = '', **kw) -> object:
    spb = RATE // baud
    return run('uart:rx=0:baudrate=%d%s,%s' % (baud, extra, top), uart(data, spb, **kw),
               samplerate=RATE)


def test_midi_messages():
    res = uart_stack('midi', bytes([0x90, 0x3C, 0x64, 0x3E, 0x00, 0xB0, 0x07, 0x7F, 0xF8]),
                     baud=31250 * 2)
    expect_seq(res, ["Channel 1: note on (note = 60 'C4', velocity = 100)",
                     "Channel 1: note off (note = 62 'D4', velocity = 0)",
                     "Channel 1: control change 'channel volume MSB (formerly main volume)' "
                     "(param = 0x7f)", 'System Realtime: timing clock'], inst='midi-1')


def modbus_crc(data: bytes) -> bytes:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return bytes([crc & 0xFF, crc >> 8])


def test_modbus_read_holding_registers():
    req = bytes([0x01, 0x03, 0x00, 0x00, 0x00, 0x02])
    rsp = bytes([0x01, 0x03, 0x04, 0x12, 0x34, 0x56, 0x78])
    spb = 25
    lines = merge({0: uart(req + modbus_crc(req), spb, gap=0),
                   1: uart(rsp + modbus_crc(rsp), spb, gap=0, idle=3000)})
    res = run('uart:tx=0:rx=1:baudrate=40000,modbus', lines, samplerate=RATE)
    texts = res.texts('modbus-1')
    expect(texts == ['Slave ID: 1', 'Function 3: Read Holding Registers',
                     'Start at address 0x0 / 40001', 'Read 2 units of data', 'CRC correct',
                     'Slave ID: 1', 'Function 3: Read Holding Registers', 'Byte count: 4',
                     '0x1234 / 4660', '0x5678 / 22136', 'CRC correct'], f'modbus {texts}', res)


def test_modbus_modicon_reference_numbers():
    # One request per function at protocol address 0, then Read/Write
    # Multiple writing at 5 and reads at 9998 and 9999, where the six-digit
    # form starts.
    frames = [[1, 1, 0, 0, 0, 8], [1, 2, 0, 0, 0, 8], [1, 3, 0, 0, 0, 1], [1, 4, 0, 0, 0, 1],
              [1, 5, 0, 0, 0xFF, 0], [1, 6, 0, 0, 0x12, 0x34], [1, 15, 0, 0, 0, 8, 1, 0xFF],
              [1, 16, 0, 0, 0, 1, 2, 0x12, 0x34], [1, 22, 0, 0, 0xFF, 0xF0, 0, 0x0F],
              [1, 23, 0, 0, 0, 1, 0, 5, 0, 1, 2, 0x12, 0x34], [1, 3, 0x27, 0x0E, 0, 1],
              [1, 3, 0x27, 0x0F, 0, 1]]
    line = []
    for f in frames:
        line += uart(bytes(f) + modbus_crc(bytes(f)), 25, gap=0, idle=1000)
    res = run('uart:tx=0:baudrate=40000,modbus', line + [1] * 1000, samplerate=RATE)
    refs = [t.rsplit(' / ', 1)[1] for t in res.texts('modbus-1') if 'ddress 0x' in t]
    expect(refs == ['00001', '10001', '40001', '30001', '00001', '40001', '00001', '40001',
                    '40001', '40001', '40006', '49999', '410000'], f'reference numbers {refs}', res)
    # A server echoes a Write Single Register request; the reply is numbered alike.
    rsp = bytes([1, 6, 0, 0, 0x12, 0x34])
    line = uart(rsp + modbus_crc(rsp), 25, gap=0, idle=1000) + [1] * 1000
    res = run('uart:rx=0:baudrate=40000,modbus', line, samplerate=RATE)
    refs = [t.rsplit(' / ', 1)[1] for t in res.texts('modbus-1') if 'ddress 0x' in t]
    expect(bool(refs) and set(refs) == {'40001'}, f'echoed reply reference {refs}', res)


def test_lin_frame_checksum():
    data = bytes([0x01, 0x02])
    pid = 0x80 | 0x10  # parity bits for ID 0x10 are P0=1, P1=0
    total = pid + sum(data)
    cs = (~((total & 0xFF) + (total >> 8))) & 0xFF
    line = uart_break(5, nbits=14) + uart(bytes([0x55, pid]) + data + bytes([cs]), 5, idle=0)
    line += uart_break(5, nbits=14)
    res = run('uart:rx=0:baudrate=200000,lin', line, samplerate=RATE)
    texts = res.texts('lin-1')
    expect(any('Checksum' in t for t in texts), f'lin {texts}', res)


def test_pan1321_command_and_reply():
    samples = merge({0: uart(b'OK\r\n', SPB, idle=1200),
                     1: uart(b'AT+JSEC=3,1,2,04,1234\r\n', SPB)})
    res = run('uart:rx=0:tx=1:baudrate=100000,pan1321', samples, samplerate=RATE)
    expect_texts(res, ['Host set the Bluetooth PIN to "1234"', 'PIN = 1234',
                       'Device acknowledged last command'], inst='pan1321-1')
