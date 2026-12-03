/*
 * REQ-DATA-dc104bf8 REQ-FUNC-47828854 REQ-FUNC-d3dc4e70 REQ-FUNC-492a5cdf:
 * the ATK DL16 frame format, parameter and trigger encoding, and the PWM
 * generator commands, pinned byte for byte against the fake bus.
 */

#include <config.h>
#include <math.h>
#include <string.h>
#include "../src/hardware/atk-dl16/protocol.h"
#include "internal.h"
#include "lib.h"

static struct dev_context devc;
static struct sr_dev_inst *sdi;

static void setup(void)
{
	srtest_internal_setup();
	memset(&devc, 0, sizeof(devc));
	devc.samplerate = SR_MHZ(10);
	devc.limit_samples = 1000000;
	devc.capture_ratio = 1;
	devc.threshold = 1.6;
	sdi = srtest_usb_sdi_new(&devc, 0, 16);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

/* The logical content of an interleaved 2048-byte command block. */
static void logical_of(unsigned n, uint8_t *logical)
{
	const struct usbfake_xfer *x = usbfake_bulk_out_get(n);

	ck_assert(x != NULL);
	ck_assert_uint_eq(x->data->len, ATK_DL16_BLOCK_SIZE);
	srtest_dl16_deinterleave(x->data->data, logical);
}

static void assert_frame_at(unsigned n, const uint8_t *frame, size_t len)
{
	uint8_t logical[ATK_DL16_BLOCK_SIZE], zero[8] = { 0 };
	size_t i;

	logical_of(n, logical);
	ck_assert(!memcmp(logical, zero, 8));
	ck_assert(!memcmp(logical + 8, frame, len));
	for (i = 8 + len; i < sizeof(logical); i++)
		ck_assert_uint_eq(logical[i], 0);
}

/* CRC-32, reflected, xorout 0xffffffff, but initial value zero. */
START_TEST(test_crc32)
{
	ck_assert_uint_eq(atk_dl16_crc32((const uint8_t *)"123456789", 9),
		0xd202d277);
	ck_assert_uint_eq(atk_dl16_crc32(NULL, 0), 0xffffffff);
}
END_TEST

START_TEST(test_raw_frame)
{
	static const uint8_t data[] = { 0x20 };
	static const uint8_t exp[] = {
		0x0a, 0x17, 0x02, 0x20, 0x0b, 0x40, 0x08, 0xce, 0xef,
	};
	uint8_t big[60] = { 0 };

	ck_assert_int_eq(atk_dl16_send_frame(sdi, 0x17, data, 1, FALSE), SR_OK);
	srtest_assert_bulk(0, ATK_DL16_EP_OUT, exp, sizeof(exp));
	ck_assert_int_eq(atk_dl16_send_frame(sdi, 0x17, big, sizeof(big),
		FALSE), SR_ERR_ARG);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 1);
	usbfake_bulk_out_result = LIBUSB_ERROR_IO;
	ck_assert_int_eq(atk_dl16_send_frame(sdi, 0x17, data, 1, FALSE), SR_ERR);
}
END_TEST

START_TEST(test_deinterleave)
{
	uint8_t logical[ATK_DL16_BLOCK_SIZE * 2], dev[ATK_DL16_BLOCK_SIZE * 2];
	uint8_t back[ATK_DL16_BLOCK_SIZE * 2];
	unsigned i;

	for (i = 0; i < sizeof(logical); i++)
		logical[i] = (uint8_t)(i * 13 + (i >> 8));
	srtest_dl16_interleave(logical, dev);
	srtest_dl16_interleave(logical + ATK_DL16_BLOCK_SIZE,
		dev + ATK_DL16_BLOCK_SIZE);
	/* Word 5 is the second word of segment 1. */
	ck_assert_uint_eq(dev[512 + 2], logical[10]);
	atk_dl16_deinterleave(dev, back, 2);
	ck_assert(!memcmp(back, logical, sizeof(logical)));
}
END_TEST

/* 0x87 goes out raw: a fixed 512-byte MCU write, three bytes meaningful. */
START_TEST(test_set_reset)
{
	const struct usbfake_xfer *x;
	unsigned i;

	atk_dl16_set_reset(sdi, TRUE);
	atk_dl16_set_reset(sdi, FALSE);
	x = usbfake_bulk_out_get(0);
	ck_assert_uint_eq(x->data->len, 512);
	ck_assert_uint_eq(x->data->data[0], 0x0a);
	ck_assert_uint_eq(x->data->data[1], 0x87);
	ck_assert_uint_eq(x->data->data[2], 1);
	for (i = 3; i < 512; i++)
		ck_assert_uint_eq(x->data->data[i], 0);
	ck_assert_uint_eq(usbfake_bulk_out_get(1)->data->data[2], 0);
}
END_TEST

/* REQ-FUNC-492a5cdf REQ-FUNC-47828854: the 0x11 parameter frame. */
START_TEST(test_param_frame)
{
	static const uint8_t exp[] = {
		0x0a, 0x11, 0x0e, 0x80, 0x10, 0x05, 0x40, 0x42, 0x0f, 0x00,
		0x00, 0x10, 0x27, 0x00, 0x00, 0x00, 0x0b, 0xf9, 0xb4, 0x23,
		0xfe,
	};
	uint8_t logical[ATK_DL16_BLOCK_SIZE];

	ck_assert_int_eq(atk_dl16_send_param(sdi), SR_OK);
	assert_frame_at(0, exp, sizeof(exp));

	/* Rate index is 1-based; depth and trigger depth are 5-byte LE. */
	devc.samplerate = SR_MHZ(500);
	devc.limit_samples = 20000;
	devc.capture_ratio = 25;
	devc.rle = TRUE;
	atk_dl16_send_param(sdi);
	logical_of(1, logical);
	ck_assert_uint_eq(logical[11], 0x80 | 0x40);
	ck_assert_uint_eq(logical[13], 13);
	ck_assert_uint_eq(logical[14] | (logical[15] << 8), 20000);
	ck_assert_uint_eq(logical[19] | (logical[20] << 8), 5000);

	devc.continuous = TRUE;
	atk_dl16_send_param(sdi);
	logical_of(2, logical);
	ck_assert_uint_eq(logical[11], 0x40);

	devc.samplerate = SR_MHZ(3);
	ck_assert_int_eq(atk_dl16_send_param(sdi), SR_ERR_ARG);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 3);
}
END_TEST

/* REQ-DATA-dc104bf8: tenths of a volt, sign in bit 7, seven bits of
 * magnitude; config_set refuses anything beyond 12.7 V. */
START_TEST(test_threshold_encoding)
{
	static const double volts[] = { 1.6, 1.2, 0.6, 1.25, -1.25, -0.04,
		12.7, -12.7 };
	static const uint8_t code[] = { 0x10, 0x0c, 0x06, 0x0d, 0x8d, 0x00,
		0x7f, 0xff };
	uint8_t logical[ATK_DL16_BLOCK_SIZE];
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(volts); i++) {
		devc.threshold = volts[i];
		atk_dl16_send_param(sdi);
		logical_of(i, logical);
		ck_assert_msg(logical[12] == code[i], "%g V: 0x%02x", volts[i],
			logical[12]);
	}
}
END_TEST

/* REQ-FUNC-47828854: per-channel nibbles, even channel high, instant flag. */
START_TEST(test_trigger_frame)
{
	struct sr_session *session;
	struct sr_trigger *trig;
	struct sr_trigger_stage *stage;
	struct sr_channel *ch[16];
	uint8_t logical[ATK_DL16_BLOCK_SIZE];
	GSList *l;
	int i;

	for (i = 0, l = sdi->channels; l; l = l->next)
		ch[i++] = l->data;
	ch[15]->enabled = FALSE;
	session = srtest_session_for(sdi);

	atk_dl16_parse_trigger(sdi);
	ck_assert(!devc.trigger_set);
	atk_dl16_send_trigger(sdi);
	logical_of(0, logical);
	ck_assert_uint_eq(logical[9], 0x12);
	ck_assert_uint_eq(logical[10], 10);
	for (i = 0; i < 7; i++)
		ck_assert_uint_eq(logical[11 + i], 0xff);
	ck_assert_uint_eq(logical[18], 0xf0);
	ck_assert_uint_eq(logical[19], 1);

	trig = sr_trigger_new(NULL);
	stage = sr_trigger_stage_add(trig);
	sr_trigger_match_add(stage, ch[0], SR_TRIGGER_ONE, 0);
	sr_trigger_match_add(stage, ch[1], SR_TRIGGER_ZERO, 0);
	sr_trigger_match_add(stage, ch[2], SR_TRIGGER_RISING, 0);
	sr_trigger_match_add(stage, ch[3], SR_TRIGGER_FALLING, 0);
	sr_trigger_match_add(stage, ch[4], SR_TRIGGER_EDGE, 0);
	sr_session_trigger_set(session, trig);
	atk_dl16_parse_trigger(sdi);
	ck_assert(devc.trigger_set);
	ck_assert_uint_eq(devc.trigger_bytes[0], 0xc8);
	ck_assert_uint_eq(devc.trigger_bytes[1], 0x9a);
	ck_assert_uint_eq(devc.trigger_bytes[2], 0xbf);
	ck_assert_uint_eq(devc.trigger_bytes[7], 0xf0);
	atk_dl16_send_trigger(sdi);
	logical_of(1, logical);
	ck_assert_uint_eq(logical[19], 0);
	srtest_session_free(session);
	sr_trigger_free(trig);
}
END_TEST

START_TEST(test_stop_frame)
{
	static const uint8_t exp[] = {
		0x0a, 0x15, 0x01, 0x0b, 0x7d, 0x29, 0x4d, 0xbf,
	};

	atk_dl16_stop(sdi);
	assert_frame_at(0, exp, sizeof(exp));
}
END_TEST

static uint32_t pwm_word(unsigned n, int at)
{
	const uint8_t *d = usbfake_bulk_out_get(n)->data->data;

	return d[at] | (d[at + 1] << 8) | (d[at + 2] << 16)
		| ((uint32_t)d[at + 3] << 24);
}

/* REQ-FUNC-d3dc4e70: period = 200 MHz / f, high = period * duty / 100,
 * both rounded; disable is a one-byte stop code. */
START_TEST(test_pwm_frames)
{
	static const uint8_t on0[] = {
		0x0a, 0x17, 0x0a, 0x11, 0xc8, 0x00, 0x00, 0x00, 0x32, 0x00,
		0x00, 0x00, 0x0b, 0xe4, 0x84, 0xca, 0x27,
	};
	static const uint8_t off1[] = {
		0x0a, 0x17, 0x02, 0x20, 0x0b, 0x40, 0x08, 0xce, 0xef,
	};
	static const uint8_t on1[] = {
		0x0a, 0x17, 0x0a, 0x21, 0x43, 0x00, 0x00, 0x00, 0x22, 0x00,
		0x00, 0x00, 0x0b, 0x25, 0x8a, 0xb3, 0x57,
	};

	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, SR_MHZ(1), 25), SR_OK);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 1, FALSE, 0, 0), SR_OK);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 1, TRUE, SR_MHZ(3), 50), SR_OK);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, 0, 50), SR_ERR_ARG);
	/* The period field holds 32 bits: 0.05 Hz (4e9 ticks) fits, which the
	 * old whole-Hz arithmetic refused; 0.04 Hz (5e9 ticks) does not. */
	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, 0.05, 50), SR_OK);
	ck_assert_uint_eq(pwm_word(3, 4), 4000000000u);
	ck_assert_uint_eq(pwm_word(3, 8), 2000000000u);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, 0.04, 50), SR_ERR_ARG);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, NAN, 50), SR_ERR_ARG);
	ck_assert_int_eq(atk_dl16_pwm(sdi, 0, TRUE, SR_MHZ(1), NAN), SR_ERR_ARG);
	srtest_assert_bulk(0, ATK_DL16_EP_OUT, on0, sizeof(on0));
	srtest_assert_bulk(1, ATK_DL16_EP_OUT, off1, sizeof(off1));
	srtest_assert_bulk(2, ATK_DL16_EP_OUT, on1, sizeof(on1));
	ck_assert_uint_eq(usbfake_bulk_out_count(), 4);
}
END_TEST

/* REQ-REL-b7fcbe3e: a command the device took only in part is an error,
 * for interleaved frames and for the raw MCU write alike. */
START_TEST(test_short_write)
{
	ck_assert_int_eq(atk_dl16_send_param(sdi), SR_OK);
	ck_assert_int_eq(atk_dl16_set_reset(sdi, TRUE), SR_OK);
	usbfake_short_write = TRUE;
	logcap_start(SR_LOG_ERR);
	ck_assert_int_eq(atk_dl16_send_param(sdi), SR_ERR);
	ck_assert_int_eq(atk_dl16_set_reset(sdi, TRUE), SR_ERR);
	ck_assert(logcap_contains("sent 2047 of 2048 bytes"));
	ck_assert(logcap_contains("sent 511 of 512 bytes"));
}
END_TEST

/* Stored until open; when applied, wake the FPGA first. REQ-FUNC-d3dc4e70:
 * ticks come from the unrounded frequency and duty. */
START_TEST(test_pwm_apply)
{
	sdi->status = SR_ST_INACTIVE;
	devc.pwm[0].enabled = TRUE;
	devc.pwm[0].freq = SR_MHZ(1);
	devc.pwm[0].duty = 33.3;
	ck_assert_int_eq(atk_dl16_pwm_apply(sdi, 0), SR_OK);
	ck_assert_uint_eq(usbfake_out_count(), 0);
	ck_assert_int_eq(atk_dl16_pwm_apply(sdi, 2), SR_ERR_ARG);

	sdi->status = SR_ST_ACTIVE;
	ck_assert_int_eq(atk_dl16_pwm_apply(sdi, 0), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[1], 0x87);
	ck_assert_uint_eq(pwm_word(1, 4), 200);
	ck_assert_uint_eq(pwm_word(1, 8), 67);

	devc.pwm[0].freq = 1000.7;
	devc.pwm[0].duty = 50.0;
	atk_dl16_pwm_apply(sdi, 0);
	ck_assert_uint_eq(pwm_word(3, 4), 199860);
	ck_assert_uint_eq(pwm_word(3, 8), 99930);

	devc.pwm[0].enabled = FALSE;
	atk_dl16_pwm_apply(sdi, 0);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 5);
	ck_assert_uint_eq(usbfake_bulk_out_get(4)->data->data[3], 0x10);
}
END_TEST

Suite *suite_atk_dl16_proto(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("atk-dl16-protocol");

	tc = tcase_create("wire");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_crc32);
	tcase_add_test(tc, test_raw_frame);
	tcase_add_test(tc, test_deinterleave);
	tcase_add_test(tc, test_set_reset);
	tcase_add_test(tc, test_param_frame);
	tcase_add_test(tc, test_threshold_encoding);
	tcase_add_test(tc, test_trigger_frame);
	tcase_add_test(tc, test_stop_frame);
	tcase_add_test(tc, test_pwm_frames);
	tcase_add_test(tc, test_pwm_apply);
	tcase_add_test(tc, test_short_write);
	suite_add_tcase(s, tc);

	return s;
}
