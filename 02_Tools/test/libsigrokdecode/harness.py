"""Run captures through srd_drive and collect what the real decoders emit."""

import os
import re
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
DECODERS = REPO / '05_Software' / 'libsigrokdecode' / 'decoders'
FIXTURES = HERE / 'fixtures'
OUT = Path(os.environ.get('SRD_TEST_OUT', REPO / '.work' / 'char-tests' / 'libsigrokdecode'))
DRIVER = OUT / 'srd_drive'
LIBDIR = OUT / 'src' / '.libs'


class Failure(AssertionError):
    pass


@dataclass
class Item:
    kind: str
    ss: int
    es: int
    inst: str
    cls: str
    text: str


@dataclass
class Result:
    lines: list
    items: list = field(default_factory=list)
    logs: list = field(default_factory=list)
    errors: list = field(default_factory=list)

    def of(self, kind: str, inst: str | None = None, cls: str | None = None) -> list:
        return [i for i in self.items if i.kind == kind
                and (inst is None or i.inst == inst)
                and (cls is None or i.cls == cls)]

    def texts(self, inst: str | None = None, cls: str | None = None) -> list:
        """First (longest) text of each annotation."""
        return [i.text.split(' | ')[0] for i in self.of('A', inst, cls)]

    def python(self, inst: str | None = None, proto: str | None = None) -> list:
        return [i.text for i in self.of('P', inst, proto)]

    def log_text(self) -> str:
        return '\n'.join(msg for _, msg in self.logs)

    def dump(self) -> str:
        return '\n'.join(self.lines)


def parse(stdout: str) -> Result:
    res = Result(lines=stdout.splitlines())
    for line in res.lines:
        kind = line[:1]
        if kind == 'G':
            _, level, msg = (line.split(' ', 2) + [''])[:3]
            res.logs.append((int(level), msg))
        elif kind == 'R':
            res.errors.append(line[2:])
        elif kind == 'A':
            _, ss, es, inst, cls, *rest = line.split(' ', 5)
            res.items.append(Item('A', int(ss), int(es), inst, cls, rest[0] if rest else ''))
        elif kind in 'BLM':
            parts = line.split(' ', 5)
            res.items.append(Item(kind, int(parts[1]), int(parts[2]), parts[3], parts[4],
                                  parts[5] if len(parts) > 5 else ''))
        elif kind == 'P':
            _, ss, es, inst, proto, text = line.split(' ', 5)
            res.items.append(Item('P', int(ss), int(es), inst, proto, text))
    return res


def driver_env(extra: dict | None = None) -> dict:
    env = {k: v for k, v in os.environ.items()
           if k not in ('SIGROKDECODE_DIR', 'SIGROKDECODE_PATH')}
    env['PYTHONDONTWRITEBYTECODE'] = '1'
    env['LD_LIBRARY_PATH'] = str(LIBDIR)
    env.update(extra or {})
    return env


def drive(args: list, env: dict | None = None, path: Path | None = DECODERS) -> Result:
    cmd = [str(DRIVER)] + (['--path', str(path)] if path else []) + [str(a) for a in args]
    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=300, env=driver_env(env))
    if proc.returncode not in (0, 1):
        raise Failure(f'srd_drive exited {proc.returncode}: {proc.stderr.strip()}')
    return parse(proc.stdout)


def run(stacks, samples, samplerate: int | None = None, unitsize: int = 1, chunk: int | None = None,
        args: tuple = (), env: dict | None = None, path: Path | None = DECODERS) -> Result:
    """Decode samples (bytes, or a list of ints per sample) through one or more stacks."""
    if isinstance(stacks, str):
        stacks = [stacks]
    data = samples if isinstance(samples, (bytes, bytearray)) else pack(samples, unitsize)
    with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as f:
        f.write(data)
        name = f.name
    try:
        cli = ['--input', name, '--unitsize', unitsize, *args]
        if samplerate:
            cli += ['--samplerate', samplerate]
        if chunk:
            cli += ['--chunk', chunk]
        for s in stacks:
            cli += ['-P', s]
        return drive(cli, env=env, path=path)
    finally:
        os.unlink(name)


def pack(samples: list, unitsize: int) -> bytes:
    return b''.join(int(s).to_bytes(unitsize, 'little') for s in samples)


def expect(cond: bool, msg: str, res: Result | None = None):
    if not cond:
        raise Failure(msg + ('\n--- driver output ---\n' + res.dump()[-4000:] if res else ''))


def expect_texts(res: Result, wanted: list, inst: str | None = None, cls: str | None = None):
    """Each wanted string appears among the annotation texts (any of a class's texts)."""
    have = [t for i in res.of('A', inst, cls) for t in i.text.split(' | ')]
    missing = [w for w in wanted if w not in have]
    expect(not missing, f'missing annotations {missing}', res)


def expect_contains(res: Result, inst: str, *parts: str):
    """Each part occurs inside at least one annotation text of inst."""
    have = [t for i in res.of('A', inst) for t in i.text.split(' | ')]
    missing = [p for p in parts if not any(p in t for t in have)]
    expect(not missing, f'{inst}: no annotation contains {missing}', res)


def expect_seq(res: Result, wanted: list, inst: str | None = None, cls: str | None = None):
    got = res.texts(inst, cls)
    expect(got == wanted, f'annotation sequence {got!r} != {wanted!r}', res)


def expect_log(res: Result, pattern: str):
    expect(re.search(pattern, res.log_text()) is not None, f'no log line matches {pattern!r}', res)


def expect_no_errors(res: Result):
    bad = [m for lvl, m in res.logs if lvl <= 2]
    expect(not bad and not res.errors, f'unexpected errors {bad} {res.errors}', res)


def expect_samplerate_error(stack: str, samples: list, unitsize: int = 1):
    res = run(stack, samples, unitsize=unitsize)
    expect_log(res, r'SamplerateError: Cannot decode without samplerate')
    expect(not res.of('A'), f'{stack}: annotations without samplerate', res)
    return res
