"""REQ-FUNC-5ce4f942: the engine's EOF ordering and Python exception handling."""

from harness import FIXTURES, expect, expect_log, run

PROBES_DIR = FIXTURES / 'decoders'

SAMPLES = ([0] * 5 + [1] * 5) * 3


def events(res) -> list:
    return res.texts('probe_eof-1')


def test_send_eof_flushes_after_decode_handled_eof():
    # The EOF handler sleeps, releasing the GIL: flush() must still wait for it.
    res = run('probe_eof:eof_delay_ms=300', SAMPLES, path=PROBES_DIR)
    expect(events(res) == ['start 0', 'flush 1', 'eof handled', 'flush 2'],
           f'events {events(res)}', res)
    expect(not res.errors, f'errors {res.errors}', res)


def test_metadata_exception_is_logged_and_cleared():
    res = run('probe_eof:raise_in=metadata', SAMPLES, samplerate=1000, path=PROBES_DIR)
    expect_log(res, r'ValueError: probe metadata failed')
    expect(events(res) == ['start 0', 'flush 1', 'eof handled', 'flush 2'],
           f'events {events(res)}', res)
    expect(not res.errors, f'errors {res.errors}', res)
    expect('SystemError' not in res.log_text(), 'pending exception leaked', res)


def test_flush_exception_is_logged_and_cleared():
    res = run('probe_eof:raise_in=flush', SAMPLES, chunk=10, path=PROBES_DIR)
    expect_log(res, r'ValueError: probe flush failed')
    expect(events(res) == ['start 0', 'flush 1', 'flush 2', 'flush 3', 'eof handled',
                           'flush 4'], f'events {events(res)}', res)
    expect(not res.errors, f'errors {res.errors}', res)
    expect('SystemError' not in res.log_text(), 'pending exception leaked', res)


def test_reset_exception_is_logged_and_cleared():
    res = run('probe_eof:raise_in=reset', SAMPLES, args=('--rounds', 2), path=PROBES_DIR)
    expect_log(res, r'ValueError: probe reset failed')
    expect(events(res) == ['start 0', 'flush 1', 'eof handled', 'flush 2',
                           'start 1', 'flush 3', 'eof handled', 'flush 4'],
           f'events {events(res)}', res)
    expect(not res.errors, f'errors {res.errors}', res)
    expect('SystemError' not in res.log_text(), 'pending exception leaked', res)
