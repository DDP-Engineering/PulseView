"""Check one logic channel of a sigrok .sr capture against the expected signal."""

import argparse
import bisect
import configparser
import re
import sys
import zipfile

UNITS = {'': 1, 'k': 10**3, 'm': 10**6, 'g': 10**9}


def parse_rate(text: str) -> int:
    match = re.fullmatch(r'\s*([0-9.]+)\s*([kKmMgG]?)Hz\s*', text)
    if not match:
        raise ValueError(f'unreadable samplerate {text!r}')
    return round(float(match.group(1)) * UNITS[match.group(2).lower()])


def load(path: str) -> tuple[int, dict[str, int], int, bytes]:
    """Return samplerate, channel name -> bit, unitsize and the raw samples."""
    with zipfile.ZipFile(path) as archive:
        meta = configparser.ConfigParser(interpolation=None)
        meta.read_string(archive.read('metadata').decode())
        device = meta['device 1']
        chunks = sorted((n for n in archive.namelist() if n.startswith('logic-1')),
                        key=lambda n: int(n.rsplit('-', 1)[1]) if n.count('-') == 2 else 0)
        data = b''.join(archive.read(n) for n in chunks)
    bits = {value: int(key[5:]) - 1 for key, value in device.items()
            if re.fullmatch(r'probe\d+', key)}
    unitsize = int(device.get('unitsize', '1'))
    if len(data) % unitsize:
        raise ValueError(f'{len(data)} bytes is not a whole number of {unitsize}-byte samples')
    return parse_rate(device['samplerate']), bits, unitsize, data


def channel(data: bytes, unitsize: int, bit: int) -> list[int]:
    byte, mask = bit // 8, 1 << (bit % 8)
    if byte >= unitsize:
        raise ValueError(f'bit {bit} is outside a {unitsize}-byte sample')
    return [1 if data[i + byte] & mask else 0 for i in range(0, len(data), unitsize)]


def edges(level: list[int]) -> list[tuple[int, int]]:
    """(sample index, new level) for every transition."""
    return [(i, level[i]) for i in range(1, len(level)) if level[i] != level[i - 1]]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture')
    parser.add_argument('--channel', required=True)
    parser.add_argument('--samples', type=int, help='exact sample count expected')
    parser.add_argument('--samplerate', type=int, help='samplerate in Hz expected in the file')
    parser.add_argument('--period', type=float, help='mean period in samples')
    parser.add_argument('--high', type=float, help='mean high time in samples, within 1')
    parser.add_argument('--edge-at', type=int, help='sample nearest to which an edge must lie')
    parser.add_argument('--edge', choices=('rising', 'falling'))
    parser.add_argument('--constant', action='store_true', help='the channel must not toggle')
    parser.add_argument('--unique', action='store_true',
                        help='no other channel may carry the same waveform')
    args = parser.parse_args()

    rate, bits, unitsize, data = load(args.capture)
    if args.channel not in bits:
        print(f'FAIL: {args.channel} is not in the capture ({", ".join(sorted(bits))})')
        return 1
    level = channel(data, unitsize, bits[args.channel])
    found = edges(level)
    failures = []
    facts = [f'{len(level)} samples at {rate} Hz', f'{len(found)} edges on {args.channel}']

    if args.samples is not None and len(level) != args.samples:
        failures.append(f'{len(level)} samples, expected {args.samples}')
    if args.samplerate is not None and rate != args.samplerate:
        failures.append(f'samplerate {rate} Hz, expected {args.samplerate}')
    if args.constant and found:
        failures.append(f'{args.channel} toggles {len(found)} times, expected constant')
    if args.period is not None or args.high is not None:
        rising = [i for i, new in found if new == 1]
        falling = [i for i, new in found if new == 0]
        if len(rising) < 3:
            failures.append(f'only {len(rising)} rising edges, cannot measure a period')
        else:
            period = (rising[-1] - rising[0]) / (len(rising) - 1)
            facts.append(f'mean period {period:.3f}')
            if args.period is not None and abs(period - args.period) > 0.002 * args.period:
                failures.append(f'mean period {period:.3f} samples, expected {args.period:g}')
            highs = []
            for r in rising[:-1]:
                k = bisect.bisect_right(falling, r)
                if k < len(falling):
                    highs.append(falling[k] - r)
            if args.high is not None and highs:
                high = sum(highs) / len(highs)
                facts.append(f'mean high {high:.3f}')
                if abs(high - args.high) > 1:
                    failures.append(f'mean high time {high:.3f} samples, expected {args.high:g}')
    if args.edge_at is not None:
        if not found:
            failures.append('no edge at all')
        else:
            index, new = min(found, key=lambda e: abs(e[0] - args.edge_at))
            kind = 'rising' if new == 1 else 'falling'
            facts.append(f'edge nearest {args.edge_at}: {kind} at {index}')
            if abs(index - args.edge_at) > 3 or (args.edge and kind != args.edge):
                failures.append(f'nearest edge to {args.edge_at} is {kind} at {index}, '
                                f'expected {args.edge or "an edge"} within 3 samples')
    if args.unique:
        copies = [name for name, bit in bits.items() if name != args.channel
                  and found and channel(data, unitsize, bit) == level]
        if copies:
            failures.append(f'{args.channel} waveform also appears on {", ".join(copies)}')

    print(('FAIL: ' + '; '.join(failures)) if failures else 'ok', '(' + ', '.join(facts) + ')')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
