"""Decoders that need a samplerate, run without one (REQ-FUNC-59d182c9 and others)."""

from harness import expect, expect_log, expect_no_errors, expect_samplerate_error, expect_texts, run

TOGGLE = ([0x00] * 7 + [0xFF] * 5) * 40
RATE = 1_000_000


def refuse(*stacks: str):
    for stack in stacks:
        expect_samplerate_error(stack, TOGGLE)


def test_serial_decoders_refuse_without_samplerate():
    refuse('uart:rx=0', 'onewire_link', 'sdq')


def test_usb_decoders_refuse_without_samplerate():
    refuse('usb_signalling', 'usb_power_delivery')


def test_vehicle_and_lighting_decoders_refuse_without_samplerate():
    refuse('can', 'flexray', 'sae_j1850_vpw', 'dali', 'dsi')


def test_timing_decoders_refuse_without_samplerate():
    refuse('timing', 'pwm', 'jitter', 'dcf77', 'rgb_led_ws281x')


def test_rfid_decoders_refuse_without_samplerate():
    refuse('em4100', 'em4305', 't55xx', 'wiegand')


def test_ir_rc5_rc6_refuse_without_samplerate():
    refuse('ir_rc5', 'ir_rc6')


def test_qi_refuses_without_samplerate():
    refuse('qi')


def test_remaining_timing_decoders_refuse_without_samplerate():
    # cec, swim, guess_bitrate, ir_nec and ir_sirc each meant to raise
    # SamplerateError but failed first with NameError or AttributeError;
    # miller had no check and failed with TypeError.
    refuse('cec', 'swim', 'guess_bitrate', 'miller', 'ir_nec', 'ir_sirc')


def test_pjdl_refuses_below_one_megahertz():
    for rate in (None, 500_000):
        res = run('pjdl', TOGGLE, samplerate=rate)
        expect_log(res, r'SamplerateError: Need a samplerate of at least 1MSa/s')
        expect(not res.of('A'), f'pjdl at {rate}: annotations', res)


def caliper_frame(number: int, flags: int = 0) -> list:
    """24 bits, LSB first, data stable around each rising CLK (bit 0) edge."""
    bits = [(number >> i) & 1 for i in range(16)] + [(flags >> i) & 1 for i in range(8)]
    out = [0] * 8
    for d in bits:
        out += [d << 1] * 4 + [1 | d << 1] * 4
    return out + [0] * 8


def test_caliper_needs_samplerate_only_for_its_timeout():
    # The default 10 ms timeout is measured in samples, so it needs a rate.
    expect_samplerate_error('caliper', caliper_frame(1234))
    for opts, rate in ((':timeout_ms=0', None), ('', RATE)):
        res = run('caliper' + opts, caliper_frame(1234), samplerate=rate)
        expect_no_errors(res)
        expect_texts(res, ['12.34mm'])


def test_spdif_decodes_without_samplerate():
    # Two skipped edges, then pulse widths 8, 16 and 24 recover the clock.
    widths = [10, 10, 8, 16, 24, 8, 8, 8, 16, 10]
    samples = [0xFF * (i % 2) for i, n in enumerate(widths) for _ in range(n)]
    with_rate = run('spdif', samples, samplerate=RATE)
    without = run('spdif', samples)
    expect_no_errors(without)
    expect_texts(without, ['Synchronisation'])
    expect(without.texts() == with_rate.texts(),
           f'spdif without samplerate {without.texts()} != {with_rate.texts()}', without)
