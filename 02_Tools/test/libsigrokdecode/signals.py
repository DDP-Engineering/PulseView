"""Sample-level waveform builders for the libsigrokdecode characterization tests."""


def merge(lines: dict, idle: dict | None = None) -> list:
    """Combine per-channel level lists {bit: [0/1, ...]} into sample words.

    Shorter lines hold their last level (or the idle level) to the end.
    """
    idle = idle or {}
    n = max(len(v) for v in lines.values())
    out = [0] * n
    for bit, levels in lines.items():
        last = levels[-1] if levels else idle.get(bit, 0)
        for i in range(n):
            if (levels[i] if i < len(levels) else last):
                out[i] |= 1 << bit
    return out


def pulses(spec: list) -> list:
    """[(level, samples), ...] -> level list."""
    out = []
    for level, n in spec:
        out += [level] * int(n)
    return out


def uart(data: bytes, spb: int, bits: int = 8, parity: str = 'none', stop: float = 1,
         lsb: bool = True, idle: int = 20, gap: int = 0, invert: bool = False) -> list:
    """Idle-high UART line, spb samples per bit."""
    out = [1] * idle
    for byte in data:
        frame = [0]
        dbits = [(byte >> i) & 1 for i in range(bits)]
        frame += dbits if lsb else dbits[::-1]
        ones = sum(dbits)
        if parity == 'even':
            frame.append(ones & 1)
        elif parity == 'odd':
            frame.append(1 - (ones & 1))
        elif parity in ('zero', 'one'):
            frame.append(1 if parity == 'one' else 0)
        for b in frame:
            out += [b] * spb
        out += [1] * int(stop * spb) + [1] * gap
    out += [1] * idle
    return [1 - v for v in out] if invert else out


def uart_break(spb: int, nbits: int = 30, idle: int = 20) -> list:
    return [1] * idle + [0] * (spb * nbits) + [1] * idle


def spi(transfers: list, half: int = 4, cpol: int = 0, cpha: int = 0, bits: int = 8,
        lsb: bool = False, cs_active: int = 0, gap: int = 8,
        clk: int = 0, mosi: int = 1, miso: int = 2, cs: int = 3) -> list:
    """transfers: [(mosi_words, miso_words), ...], one chip-select period each."""
    lines = {clk: [], mosi: [], miso: [], cs: []}

    def put(c, d_o, d_i, s, n):
        lines[clk] += [c] * n
        lines[mosi] += [d_o] * n
        lines[miso] += [d_i] * n
        lines[cs] += [s] * n

    idle_cs = 1 - cs_active
    put(cpol, 0, 0, idle_cs, gap)
    for mosi_words, miso_words in transfers:
        put(cpol, 0, 0, cs_active, half)
        for wo, wi in zip(mosi_words, miso_words):
            order = range(bits) if lsb else range(bits - 1, -1, -1)
            for i in order:
                bo, bi = (wo >> i) & 1, (wi >> i) & 1
                if cpha == 0:
                    put(cpol, bo, bi, cs_active, half)
                    put(1 - cpol, bo, bi, cs_active, half)
                else:
                    put(1 - cpol, bo, bi, cs_active, half)
                    put(cpol, bo, bi, cs_active, half)
        put(cpol, 0, 0, cs_active, half)
        put(cpol, 0, 0, idle_cs, gap)
    return merge(lines)


class I2C:
    """Builds an SCL (bit 0) / SDA (bit 1) waveform, q samples per quarter bit."""

    def __init__(self, q: int = 2, scl: int = 0, sda: int = 1):
        self.q, self.scl_bit, self.sda_bit = q, scl, sda
        self.scl, self.sda = [1] * 8, [1] * 8

    def _put(self, scl: int, sda: int, n: int = 1):
        self.scl += [scl] * (n * self.q)
        self.sda += [sda] * (n * self.q)

    def start(self):
        self._put(1, 1)
        self._put(1, 0)
        self._put(0, 0)
        return self

    def bit(self, b: int):
        self._put(0, b)
        self._put(1, b, 2)
        self._put(0, b)
        return self

    def byte(self, value: int, ack: bool = True):
        for i in range(7, -1, -1):
            self.bit((value >> i) & 1)
        return self.bit(0 if ack else 1)

    def write(self, addr: int, data: bytes, stop: bool = True, nack_last: bool = False):
        self.start().byte(addr << 1)
        for i, b in enumerate(data):
            self.byte(b, ack=not (nack_last and i == len(data) - 1))
        return self.stop() if stop else self

    def read(self, addr: int, data: bytes, stop: bool = True):
        self.start().byte((addr << 1) | 1)
        for i, b in enumerate(data):
            self.byte(b, ack=i != len(data) - 1)
        return self.stop() if stop else self

    def stop(self):
        self._put(0, 0)
        self._put(1, 0)
        self._put(1, 1, 4)
        return self

    def samples(self) -> list:
        return merge({self.scl_bit: self.scl, self.sda_bit: self.sda})


def manchester(bits: list, half: int, one_is_rising: bool = True) -> list:
    """IEEE-style Manchester: '1' low-to-high when one_is_rising."""
    out = []
    for b in bits:
        first = 0 if (b == 1) == one_is_rising else 1
        out += [first] * half + [1 - first] * half
    return out
