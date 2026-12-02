"""REQ-FUNC-59d182c9: decoders that need a samplerate, run without one."""

import re

from harness import expect, expect_samplerate_error, run

TOGGLE = ([0x00] * 7 + [0xFF] * 5) * 40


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


def test_other_decoders_fail_differently_without_samplerate():
    # Pinned defects: these decoders never set self.samplerate before
    # metadata() or raise an undefined name, so the error is not
    # SamplerateError.
    want = {'cec': 'NameError', 'spdif': 'AttributeError', 'swim': 'AttributeError',
            'caliper': 'AttributeError', 'guess_bitrate': 'AttributeError',
            'miller': 'TypeError', 'ir_nec': 'AttributeError', 'ir_sirc': 'AttributeError',
            'pjdl': 'AttributeError'}
    got = {}
    for stack in want:
        m = re.search(r'(\w+Error): Protocol decoder instance', run(stack, TOGGLE).log_text())
        got[stack] = m.group(1) if m else None
    expect(got == want, f'errors without samplerate: {got}')
