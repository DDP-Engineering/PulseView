"""REQ-FUNC-6cada2b7: characterize the libsigrokdecode engine with probe decoders."""

import ast
import os
import tempfile
from pathlib import Path

import test_networking as net
from harness import (DECODERS, FIXTURES, drive, expect, expect_log, expect_no_errors, expect_seq,
                     expect_texts, run)
from signals import merge

PROBES = FIXTURES / 'decoders'
A = '0011100100001100' + '11110000'
B = '0000111110000111' + '00110011'


def two_lines(a: str = A, b: str = B) -> list:
    return merge({0: [int(c) for c in a], 1: [int(c) for c in b]})


def wait_plan(plan: list, samples: list | None = None, extra: str = 'b=1', **kw):
    spec = 'probe_wait:a=0:%splan=%s' % (extra + ':' if extra else '', repr(plan).encode().hex())
    for k, v in kw.items():
        spec += ':%s=%s' % (k, v)
    return run(spec, samples or two_lines(), path=PROBES)


def test_wait_condition_terms():
    plan = [{0: 'r'}, {0: 'f'}, {0: 'e'}, {0: 'h'}, {0: 'l'}, {1: 'n'}, {'skip': 3},
            {0: 'h', 1: 'h'}, [{0: 'r'}, {1: 'f'}], None, {}]
    res = wait_plan(plan)
    # Level and no-edge terms match the current sample without advancing.
    expect_seq(res, ['2 (True,) (1, 0, 255)', '5 (True,) (0, 1, 255)', '7 (True,) (1, 1, 255)',
                     '7 (True,) (1, 1, 255)', '8 (True,) (0, 1, 255)', '8 (True,) (0, 1, 255)',
                     '11 (True,) (0, 0, 255)', '13 (True,) (1, 1, 255)',
                     '16 (True, True) (1, 0, 255)', '17 (True,) (1, 0, 255)',
                     '18 (True,) (1, 1, 255)'], cls='result')
    expect_no_errors(res)


def test_wait_without_conditions_starts_at_sample_zero():
    res = wait_plan([None, None, {}, {'skip': 0}])
    expect_seq(res, ['0 (True,) (0, 0, 255)', '1 (True,) (0, 0, 255)', '2 (True,) (1, 0, 255)',
                     '2 (True,) (1, 0, 255)'], cls='result')


def test_wait_unmapped_optional_channels_read_0xff():
    res = wait_plan([{0: 'r'}], extra='c=1')
    expect_seq(res, ['2 (True,) (1, 255, 0)'], cls='result')
    res = wait_plan([{0: 'r'}], extra='')
    expect_seq(res, ['2 (True,) (1, 255, 255)'], cls='result')


def test_wait_raises_eof_at_end_of_input():
    for mode in ('catch', 'raise'):
        res = wait_plan([{0: 'r'}], at_eof=mode)
        expect_seq(res, ['EOF 24'], cls='eof')
        expect_no_errors(res)


def test_put_routes_each_output_type():
    samples = [0] * 5 + [1] * 5 + [0] * 5
    res = run('probe_out,probe_top', samples, samplerate=1_000_000, path=PROBES)
    expect_texts(res, ['edge'], inst='probe_out-1', cls='event')
    expect(res.python('probe_out-1') == ["['EDGE', 5]"], 'python output', res)
    expect_texts(res, ["got ['EDGE', 5] rate 1000000"], inst='probe_top-1')
    expect([(i.ss, i.es, i.cls, i.text) for i in res.of('B')] == [(5, 7, 'blob', '0102')],
           'binary output', res)
    expect([(i.ss, i.es, i.cls, i.text) for i in res.of('L')] == [(5, 9, '0', '3 01')],
           'logic output', res)
    expect([(i.cls, i.text) for i in res.of('M')] == [('Count', '7'), ('Ratio', '0.5')],
           'meta output', res)
    expect_texts(res, ['ann class 5 returned', 'ann text int returned', 'binary str returned',
                       'logic empty range returned', 'meta str raised SystemError',
                       'unknown id raised SystemError'], inst='probe_out-1')
    for pattern in (r'invalid output ID 99', r'Ignored SRD_OUTPUT_LOGIC with invalid sample range',
                    r'annotation'):
        expect_log(res, pattern)


def test_register_reuses_matching_outputs():
    res = run('probe_out', [0, 1, 0], path=PROBES)
    expect_texts(res, ['ids [0, 0, 1, 2, 3, 4, 5, 5, 6, 7]',
                       'meta str TypeError: Unsupported type.'], inst='probe_out-1')


def test_sigrokdecode_module_exports():
    res = run('probe_out', [0, 1, 0], path=PROBES)
    expect_texts(res, ['constants 0 1 2 3 4 10000', 'methods True', 'has_channel True',
                       'has_channel 1 IndexError: invalid channel index'],
                 inst='probe_out-1')


def test_decode_runs_in_worker_thread_and_flushes_per_chunk():
    samples = ([0] * 5 + [1] * 5) * 5
    res = run('probe_out,probe_top', samples, chunk=10, path=PROBES)
    expect_texts(res, ['worker thread True'], inst='probe_out-1')
    expect_seq(res, ['flush %d' % i for i in range(1, 6)], inst='probe_out-1', cls='info') \
        if False else None
    flushes = [t for t in res.texts('probe_out-1', 'info') if t.startswith('flush')]
    # One flush() after each of the 5 chunks and one more at end of input.
    expect(flushes == ['flush %d' % i for i in range(1, 7)], f'bottom flushes {flushes}', res)
    tops = [t for t in res.texts('probe_top-1') if t.startswith('top flush')]
    expect(tops == ['top flush %d' % i for i in range(1, 7)], f'top flushes {tops}', res)
    expect(not res.errors, f'errors {res.errors}', res)


def test_send_after_decode_returned_is_term_req():
    samples = ([0] * 5 + [1] * 5) * 5
    res = run('probe_out:stop_after=12', samples, chunk=10, path=PROBES)
    expect_texts(res, ['returning'], inst='probe_out-1')
    expect(res.errors[:1] == ['send unknown error code -7'], f'errors {res.errors}', res)


def test_chunk_size_does_not_change_decoding():
    capture = net.capture(net.frame_bits(net.udp_frame(b'BATCH1OK')))
    whole = run(net.UDP, capture, samplerate=net.RATE)
    expect(len(whole.of('A')) > 100, 'reference run decodes', whole)
    ref = [(i.ss, i.es, i.inst, i.cls, i.text) for i in whole.items]
    for chunk in (1, 7, 333):
        res = run(net.UDP, capture, samplerate=net.RATE, chunk=chunk)
        got = [(i.ss, i.es, i.inst, i.cls, i.text) for i in res.items]
        expect(got == ref, f'chunk {chunk} changes the output', res)


DECODER_TEMPLATE = '''
import sigrokdecode as srd

class Decoder({base}):
    api_version = {api}
    id = '{id}'
    name = 'n'
    longname = '{longname}'
    desc = 'd'
    license = {license}
    inputs = {inputs}
    outputs = []
    tags = ['Debug/trace']
    channels = {channels}
    optional_channels = {optional}
    options = {options}
    annotations = {annotations}
    annotation_rows = {rows}
    binary = {binary}
    def reset(self):
        pass
    def start(self):
        pass
{decode}'''

GOOD = dict(base='srd.Decoder', api=3, longname='good', license="'gplv2+'", inputs="['logic']",
            channels="({'id': 'a', 'name': 'A', 'desc': 'a'},)", optional='()',
            options="({'id': 'o', 'desc': 'o', 'default': 'x', 'values': ('x', 'y')},)",
            annotations="(('c0', 'C0'), ('c1', 'C1'))", rows="(('r0', 'R0', (0, 1)),)",
            binary="(('b0', 'B0'),)",
            decode='    def decode(self):\n        pass\n')

BROKEN = {
    'bad_api2': dict(api=2),
    'bad_not_subclass': dict(base='object'),
    'bad_no_decode': dict(decode=''),
    'bad_license_int': dict(license='3'),
    'bad_inputs_str': dict(inputs="'logic'"),
    'bad_channels_shape': dict(channels="'a'"),
    'bad_dup_channel': dict(optional="({'id': 'a', 'name': 'A2', 'desc': 'a'},)"),
    'bad_opt_values_no_default': dict(options="({'id': 'o', 'desc': 'o', 'values': ('x',)},)"),
    'bad_opt_mixed_types': dict(options="({'id': 'o', 'desc': 'o', 'default': 'x', "
                                        "'values': ('x', 2)},)"),
    'bad_dup_option': dict(options="({'id': 'o', 'desc': 'o', 'default': 1}, "
                                   "{'id': 'o', 'desc': 'p', 'default': 2})"),
    'bad_dup_ann_class': dict(annotations="(('c0', 'C0'), ('c0', 'C1'))"),
    'bad_row_unknown_class': dict(rows="(('r0', 'R0', (0, 5)),)"),
    'bad_row_named_like_class': dict(rows="(('c0', 'R0', (0, 1)),)"),
    'bad_dup_row': dict(rows="(('r0', 'R0', (0,)), ('r0', 'R1', (1,)))"),
    'bad_dup_binary': dict(binary="(('b0', 'B0'), ('b0', 'B1'))"),
}


def write_decoder(root: Path, ident: str, **fields):
    d = root / ident
    d.mkdir(parents=True)
    (d / '__init__.py').write_text(DECODER_TEMPLATE.format(**{**GOOD, 'id': ident, **fields}),
                                   newline='\n')


def test_malformed_decoders_are_rejected():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write_decoder(root, 'good_probe')
        for ident, fields in BROKEN.items():
            write_decoder(root, ident, **fields)
        args = ['--load', 'good_probe']
        for ident in BROKEN:
            args += ['--load', ident]
        res = drive(args, path=root)
    loads = [line.split(' ', 4)[1:] for line in res.lines if line.startswith('D ')]
    expect(loads[0] == ['good_probe', 'SRD_OK', '1', 'good'], f'control {loads[0]}', res)
    accepted = [d[0] for d in loads[1:] if d[1] == 'SRD_OK' or d[2] != '1']
    expect(not accepted, f'malformed decoders accepted: {accepted}', res)
    expect(len(loads) == 1 + len(BROKEN), 'every load reported', res)


def test_search_path_precedence():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        dirs = {}
        for name in ('sys1', 'sys2', 'user', 'arg', 'env', 'list1', 'list2'):
            base = root / name
            dirs[name] = base / 'libsigrokdecode' / 'decoders' if name in (
                'sys1', 'sys2', 'user') else base
            write_decoder(dirs[name], 'shadow', longname='from ' + name)
        env = {'XDG_DATA_DIRS': '%s:%s' % (root / 'sys1', root / 'sys2'),
               'XDG_DATA_HOME': str(root / 'user'), 'SIGROKDECODE_DIR': str(dirs['env']),
               'SIGROKDECODE_PATH': '%s::%s' % (dirs['list1'], dirs['list2'])}
        res = drive(['--searchpaths', '--load', 'shadow'], env=env, path=dirs['arg'])
    paths = [line[2:] for line in res.lines if line.startswith('S ')]
    want = [str(dirs[n]) for n in ('list2', 'list1', 'env', 'arg', 'user')]
    want += ['/usr/local/share/libsigrokdecode/decoders', str(dirs['sys1']), str(dirs['sys2'])]
    expect(paths == want, f'search paths {paths}', res)
    expect(any(line.endswith('from list2') for line in res.lines if line.startswith('D ')),
           'the last SIGROKDECODE_PATH entry wins', res)


def test_linux_build_searches_install_decoders_dir():
    res = drive(['--searchpaths'], env={'XDG_DATA_DIRS': '/nonexistent',
                                         'XDG_DATA_HOME': '/nonexistent'}, path=None)
    paths = [line[2:] for line in res.lines if line.startswith('S ')]
    expect(paths == ['/usr/local/share/libsigrokdecode/decoders'], f'paths {paths}', res)


def test_install_decoders_copies_py_and_extras():
    import subprocess
    tool = DECODERS.parent / 'tools' / 'install-decoders'
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(['python3', str(tool), '-i', str(DECODERS), '-o', tmp], check=True,
                       capture_output=True, env={**os.environ, 'PYTHONDONTWRITEBYTECODE': '1'})
        got = {str(p.relative_to(tmp)) for p in Path(tmp).rglob('*') if p.is_file()}
    want = set()
    for d in [DECODERS / n for n in os.listdir(DECODERS)] + \
            [DECODERS / 'common' / n for n in os.listdir(DECODERS / 'common')]:
        if not d.is_dir() or d.name == '__pycache__':
            continue
        want |= {str(p.relative_to(DECODERS)) for p in d.glob('*.py')}
        cfg = d / 'config'
        if cfg.is_file():
            for line in cfg.read_text().splitlines():
                if line.startswith('extra-install'):
                    want |= {str((d / f).relative_to(DECODERS)) for f in line.split()[1:]}
    want |= {str(p.relative_to(DECODERS)) for p in (DECODERS / 'common').glob('*.py')}
    expect('edid/pnpids.txt' in got, 'edid extra file installed')
    expect(not any(p.endswith('/config') for p in got), 'config files are not installed')
    expect(got == want, f'installed set differs: extra {sorted(got - want)[:5]} '
                        f'missing {sorted(want - got)[:5]}')


def test_srdhelper_helpers():
    import importlib
    import sys
    sys.path.insert(0, str(DECODERS))
    try:
        h = importlib.import_module('common.srdhelper')
    finally:
        sys.path.remove(str(DECODERS))
    expect(h.bcd2int(0x42) == 42 and h.bin2int('1010') == 10, 'bcd2int/bin2int')
    expect(h.bitpack([1, 0, 0]) == 1 and h.bitpack_lsb([1, 0, 0]) == 1, 'bitpack lsb first')
    expect(h.bitpack_msb([1, 0, 0]) == 4, 'bitpack_msb')
    expect(h.bitpack_lsb([(0, 1), (1, 0)], 1) == 1 and h.bitpack_msb([(0, 1), (1, 0)], 0) == 1,
           'bitpack with idx')
    expect(h.bitunpack(5, 4) == (1, 0, 1, 0) and h.bitunpack(0) == (), 'bitunpack')
    e = h.SrdIntEnum.from_str('E', 'A B C_X D_X')
    expect(e.A == 0 and e.B == 1, 'SrdIntEnum values start at 0')
    expect(e.suffixes('_X') == (2, 3) and e.prefixes('C A') == (2, 0), 'prefixes and suffixes')
    s = h.SrdStrEnum.from_list('S', ['ONE', 'TWO'])
    expect(s.ONE.value == 'ONE' and s.TWO.value == 'TWO', 'SrdStrEnum')


ATK_DECODERS = ('nrzi', '4b5b', 'ethernet', 'arp', 'ipv4', 'udp')


def test_atk_logic_decoder_metadata():
    for name in ATK_DECODERS:
        src = (DECODERS / name / 'pd.py').read_text()
        cls = next(n for n in ast.parse(src).body if isinstance(n, ast.ClassDef) and n.name == 'Decoder')
        attrs = {t.id: n.value.value for n in cls.body if isinstance(n, ast.Assign)
                 for t in n.targets if isinstance(t, ast.Name) and isinstance(n.value, ast.Constant)}
        expect(attrs['id'] == name and name == name.lower(), f'{name}: id {attrs["id"]}')
        expect(attrs['license'] == 'gplv2+', f'{name}: license {attrs["license"]}')
        expect('either version 2 of the License, or' in src, f'{name}: header licence')
        expect('Copyright (C) 2021' in src, f'{name}: copyright line')
