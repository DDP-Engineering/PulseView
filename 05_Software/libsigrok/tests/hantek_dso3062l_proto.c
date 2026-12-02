/*
 * REQ-FUNC-7dc7e00c REQ-FUNC-8d29b60d REQ-FUNC-cd9b6208 REQ-FUNC-d05167b7
 * REQ-DATA-3f4722c2 REQ-REL-4406c8a6 REQ-REL-496a6fbf REQ-FUNC-bd1d63df:
 * the DSO-3062L wire encoding, pinned byte for byte against the fake bus.
 */

#include <config.h>
#include <string.h>
#include "../src/hardware/hantek-dso3062l/protocol.h"
#include "internal.h"
#include "lib.h"

#define EP_OUT DSO3062L_EP_OUT

static struct dev_context devc;
static struct sr_dev_inst *sdi;

static void setup(void)
{
	srtest_internal_setup();
	memset(&devc, 0, sizeof(devc));
	devc.samplerate = SR_KHZ(200);
	devc.limit_samples = 10240;
	devc.logic_threshold = 1.4;
	devc.vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.ch2_vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.trigger_level = 1.0;
	devc.capture_ratio = 50;
	sdi = srtest_usb_sdi_new(&devc, 2, 16);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

START_TEST(test_ticks_for_rate)
{
	static const uint64_t rates[] = {
		SR_KHZ(100), SR_KHZ(200), SR_KHZ(500), SR_MHZ(1), SR_MHZ(2),
		SR_MHZ(5), SR_MHZ(10), SR_MHZ(20), SR_MHZ(50),
	};
	static const uint32_t ticks[] = { 999, 499, 199, 99, 49, 19, 9, 4, 1 };
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(rates); i++)
		ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(rates[i]),
			ticks[i]);
	/* 100 MHz and anything that divides to one tick give zero. */
	ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(SR_MHZ(100)), 0);
	ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(SR_MHZ(60)), 0);
	ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(0), 0);
	ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(SR_MHZ(200)), 0);
	/* A non-dividing rate truncates: 100 MHz / 300 kHz = 333.3. */
	ck_assert_uint_eq(hantek_dso3062l_ticks_for_rate(SR_KHZ(300)), 332);
}
END_TEST

/* Every command is a vendor control preamble, then the bulk opcode buffer. */
START_TEST(test_samplerate_command)
{
	static const uint8_t preamble[] = {
		0x0f, 0x03, 0x03, 0x03, 0x68, 0xac, 0xfe, 0x00, 0x01, 0x00,
	};
	static const uint8_t exp[] = {
		0x0e, 0x00, 0x03, 0x00, 0x0d, 0xfe, 0xff, 0xff, 0, 0, 0, 0,
	};
	const struct usbfake_xfer *x;

	ck_assert_int_eq(hantek_dso3062l_set_samplerate(sdi, SR_KHZ(200)),
		SR_OK);
	ck_assert_uint_eq(usbfake_out_count(), 2);
	x = usbfake_out_get(0);
	ck_assert(x->control);
	ck_assert_uint_eq(x->request_type, 0x40);
	ck_assert_uint_eq(x->request, DSO3062L_CTRL_BEGINCOMMAND);
	ck_assert_uint_eq(x->data->len, sizeof(preamble));
	ck_assert(!memcmp(x->data->data, preamble, sizeof(preamble)));
	srtest_assert_bulk(0, EP_OUT, exp, sizeof(exp));
}
END_TEST

START_TEST(test_send_cmd_errors)
{
	static const uint8_t cmd[] = { DSO3062L_CMD_GET_STATE, 0x00 };

	usbfake_control_out_result = LIBUSB_ERROR_IO;
	ck_assert_int_eq(hantek_dso3062l_send_cmd(sdi, cmd, 2), SR_ERR);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 0);

	usbfake_control_out_result = 0;
	usbfake_bulk_out_result = LIBUSB_ERROR_PIPE;
	ck_assert_int_eq(hantek_dso3062l_send_cmd(sdi, cmd, 2), SR_ERR);

	usbfake_bulk_out_result = 0;
	usbfake_short_write = TRUE;
	ck_assert_int_eq(hantek_dso3062l_send_cmd(sdi, cmd, 2), SR_ERR);
}
END_TEST

START_TEST(test_htrigger_length)
{
	static const uint8_t mid[] = {
		0x0f, 0x00, 0xff, 0xe7, 0xff, 0x00, 0xff, 0xe7, 0xff, 0x00, 0, 0,
	};
	static const uint8_t end[] = {
		0x0f, 0x00, 0xff, 0xd3, 0xff, 0x00, 0xff, 0xfb, 0xff, 0x00, 0, 0,
	};
	static const uint8_t start[] = {
		0x0f, 0x00, 0xff, 0xfb, 0xff, 0x00, 0xff, 0xd3, 0xff, 0x00, 0, 0,
	};
	static const uint8_t clamped[] = {
		0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xfb, 0xff, 0x00, 0, 0,
	};

	hantek_dso3062l_set_htrigger_length(sdi, 10240, 50);
	hantek_dso3062l_set_htrigger_length(sdi, 10240, 100);
	hantek_dso3062l_set_htrigger_length(sdi, 10240, 0);
	hantek_dso3062l_set_htrigger_length(sdi, 1u << 25, 100);
	srtest_assert_bulk(0, EP_OUT, mid, sizeof(mid));
	srtest_assert_bulk(1, EP_OUT, end, sizeof(end));
	srtest_assert_bulk(2, EP_OUT, start, sizeof(start));
	srtest_assert_bulk(3, EP_OUT, clamped, sizeof(clamped));
}
END_TEST

START_TEST(test_offset_dac)
{
	static const uint8_t ch1[] = { 0x16, 0, 0, 0, 0x34, 0x12, 0, 0 };
	static const uint8_t ch4[] = { 0x16, 0, 0, 0, 0xbc, 0xda, 0, 0 };

	ck_assert_int_eq(hantek_dso3062l_set_dac(sdi, 0, 512), SR_ERR_ARG);
	ck_assert_int_eq(hantek_dso3062l_set_dac(sdi, 5, 512), SR_ERR_ARG);
	ck_assert_uint_eq(usbfake_out_count(), 0);
	/* The word is masked to 12 bits; the selector rides the top nibble. */
	ck_assert_int_eq(hantek_dso3062l_set_dac(sdi, 1, 0x1234), SR_OK);
	ck_assert_int_eq(hantek_dso3062l_set_dac(sdi, 4, 0x0abc), SR_OK);
	srtest_assert_bulk(0, EP_OUT, ch1, sizeof(ch1));
	srtest_assert_bulk(1, EP_OUT, ch4, sizeof(ch4));
}
END_TEST

/* REQ-FUNC-8d29b60d: both comparator DACs from one clamped voltage. */
START_TEST(test_logic_threshold)
{
	static const double volts[] = { 1.4, 0.0, 2.5, 10.0, -10.0 };
	static const uint8_t dac[] = { 0x71, 0x5f, 0x7e, 0xaa, 0x14 };
	uint8_t exp[4] = { DSO3062L_CMD_SET_LOGIC_THRESH, 0x00 };
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(volts); i++) {
		ck_assert_int_eq(hantek_dso3062l_set_logic_threshold(sdi,
			volts[i]), SR_OK);
		exp[2] = exp[3] = dac[i];
		srtest_assert_bulk(i, EP_OUT, exp, sizeof(exp));
	}
}
END_TEST

/* Sixteen single-bit clears, then one set per wanted bit, in bit order. */
START_TEST(test_relay_word)
{
	static const uint8_t clear0[] = {
		0x12, 0x00, 0xf7, 0xff, 0xf7, 0xff, 0xff, 0x00, 0x00, 0x00,
	};
	static const uint8_t clear15[] = {
		0x12, 0x00, 0xff, 0xff, 0xff, 0xff, 0xfb, 0x00, 0x00, 0x00,
	};
	static const uint8_t set10[] = {
		0x12, 0x00, 0x00, 0x20, 0x00, 0x20, 0x00, 0x00, 0x00, 0x14,
	};
	static const uint8_t set12[] = {
		0x12, 0x00, 0x00, 0x80, 0x00, 0x80, 0x00, 0x00, 0x00, 0x14,
	};

	ck_assert_int_eq(hantek_dso3062l_set_relays(sdi, 0x1400), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 18);
	srtest_assert_bulk(0, EP_OUT, clear0, sizeof(clear0));
	srtest_assert_bulk(15, EP_OUT, clear15, sizeof(clear15));
	srtest_assert_bulk(16, EP_OUT, set10, sizeof(set10));
	srtest_assert_bulk(17, EP_OUT, set12, sizeof(set12));
}
END_TEST

/* REQ-FUNC-cd9b6208: the 0x0c packing for edge slopes and other modes. */
START_TEST(test_trigger_command)
{
	static const uint8_t falling[] = {
		0x0c, 0x00, 0x02, 0x00, 0, 0, 0, 0, 0x01, 0x00,
	};
	static const uint8_t rising[] = {
		0x0c, 0x00, 0x00, 0x00, 0, 0, 0, 0, 0x01, 0x00,
	};
	static const uint8_t logic_pulse[] = {
		0x0c, 0x00, 0x08, 0x50, 0, 0, 0, 0, 0x01, 0x08,
	};

	hantek_dso3062l_set_trigger(sdi, DSO3062L_SYNMODE_ANALOG,
		DSO3062L_TRIGMODE_EDGE, DSO3062L_SLOPE_FALLING);
	hantek_dso3062l_set_trigger(sdi, DSO3062L_SYNMODE_ANALOG,
		DSO3062L_TRIGMODE_EDGE, DSO3062L_SLOPE_RISING);
	hantek_dso3062l_set_trigger(sdi, DSO3062L_SYNMODE_LOGIC,
		DSO3062L_TRIGMODE_PULSE, DSO3062L_SLOPE_RISING);
	srtest_assert_bulk(0, EP_OUT, falling, sizeof(falling));
	srtest_assert_bulk(1, EP_OUT, rising, sizeof(rising));
	srtest_assert_bulk(2, EP_OUT, logic_pulse, sizeof(logic_pulse));
}
END_TEST

static void assert_level_dac(unsigned n, uint16_t v)
{
	uint8_t exp[8] = { 0x16, 0x00, 0x01, 0x00 };

	exp[4] = v & 0xff;
	exp[5] = ((v >> 8) & 0x0f) | 0x10;
	srtest_assert_bulk(n, EP_OUT, exp, sizeof(exp));
}

/* REQ-FUNC-cd9b6208: volts through the source channel's range to a DAC. */
START_TEST(test_trigger_level)
{
	hantek_dso3062l_set_trigger_level(sdi, 1.0);
	devc.ch1_coupling = DSO3062L_COUPLING_AC;
	hantek_dso3062l_set_trigger_level(sdi, 1.0);
	devc.ch1_coupling = DSO3062L_COUPLING_DC;
	devc.cal_valid = TRUE;
	hantek_dso3062l_set_trigger_level(sdi, 1.0);
	devc.cal_valid = FALSE;
	devc.trigger_source = 1;
	devc.ch2_vdiv_index = 2;
	hantek_dso3062l_set_trigger_level(sdi, 0.1);
	/* EXT reuses CH1's conversion. */
	devc.trigger_source = 2;
	hantek_dso3062l_set_trigger_level(sdi, -0.5);
	hantek_dso3062l_set_trigger_level(sdi, 100.0);
	hantek_dso3062l_set_trigger_level(sdi, -100.0);

	assert_level_dac(0, 724);
	assert_level_dac(1, 758);
	assert_level_dac(2, 755);
	assert_level_dac(3, 457);
	assert_level_dac(4, 396);
	assert_level_dac(5, 0xfff);
	assert_level_dac(6, 0);
}
END_TEST

/* REQ-DATA-3f4722c2: the factory calibration read and its centre DAC. */
START_TEST(test_read_calibration)
{
	uint8_t reply[144];
	const struct usbfake_xfer *x;
	int i;

	for (i = 0; i < 72; i++) {
		reply[2 * i] = (uint8_t)(1000 + i);
		reply[2 * i + 1] = (uint8_t)((1000 + i) >> 8);
	}
	reply[20] = 500 & 0xff;
	reply[21] = 500 >> 8;
	reply[22] = 755 & 0xff;
	reply[23] = 755 >> 8;
	usbfake_push_control_in(reply, sizeof(reply));
	ck_assert_int_eq(hantek_dso3062l_read_calibration(sdi), SR_OK);
	ck_assert(devc.cal_valid);
	x = usbfake_out_get(0);
	ck_assert_uint_eq(x->request_type, 0xc0);
	ck_assert_uint_eq(x->request, 0xa2);
	ck_assert_uint_eq(x->value, 0x1900);
	ck_assert_uint_eq(x->index, 1);
	ck_assert_uint_eq(devc.cal[0], 1000);
	ck_assert_uint_eq(devc.cal[71], 1071);
	/* CH1, range 5: word0 + 128 * (word1 - word0) / 255. */
	ck_assert(hantek_dso3062l_cal_dac(&devc, 0, 5) == 628.0);
	ck_assert(hantek_dso3062l_cal_zero(&devc) == 128.0);

	/* A short reply and a blank (0xffff) table both leave it invalid. */
	usbfake_push_control_in(reply, 100);
	ck_assert_int_eq(hantek_dso3062l_read_calibration(sdi), SR_ERR);
	ck_assert(!devc.cal_valid);
	memset(reply, 0xff, sizeof(reply));
	usbfake_push_control_in(reply, sizeof(reply));
	ck_assert_int_eq(hantek_dso3062l_read_calibration(sdi), SR_ERR);
	ck_assert(!devc.cal_valid);
}
END_TEST

/* REQ-REL-4406c8a6: the 0xb2 speed request must return exactly one byte. */
START_TEST(test_get_speed)
{
	static const uint8_t one = DSO3062L_SPEED_HIGH;
	uint8_t speed = 0;

	usbfake_push_control_in(&one, 1);
	ck_assert_int_eq(hantek_dso3062l_get_speed(sdi, &speed), SR_OK);
	ck_assert_uint_eq(speed, DSO3062L_SPEED_HIGH);
	ck_assert_uint_eq(usbfake_out_get(0)->request, DSO3062L_CTRL_GETSPEED);
	usbfake_push_control_in(&one, 0);
	ck_assert_int_eq(hantek_dso3062l_get_speed(sdi, &speed), SR_ERR);
	usbfake_push_control_in(NULL, LIBUSB_ERROR_NO_DEVICE);
	ck_assert_int_eq(hantek_dso3062l_get_speed(sdi, &speed), SR_ERR);
}
END_TEST

START_TEST(test_depth_feasible)
{
	ck_assert(hantek_dso3062l_depth_feasible(&devc));
	devc.limit_samples = 16000000;
	devc.samplerate = SR_MHZ(50);
	ck_assert(!hantek_dso3062l_depth_feasible(&devc));
	devc.samplerate = SR_MHZ(20);
	ck_assert(hantek_dso3062l_depth_feasible(&devc));
	devc.samplerate = SR_MHZ(10);
	ck_assert(hantek_dso3062l_depth_feasible(&devc));
	devc.samplerate = SR_KHZ(200);
	devc.capture_ratio = 100;
	ck_assert(hantek_dso3062l_depth_feasible(&devc));
}
END_TEST

/* REQ-FUNC-bd1d63df: one stage of logic matches becomes bit masks. */
START_TEST(test_parse_trigger)
{
	struct sr_session *session;
	struct sr_trigger *trig;
	struct sr_trigger_stage *stage;
	struct sr_channel *ch[18];
	GSList *l;
	int i;

	for (i = 0, l = sdi->channels; l; l = l->next)
		ch[i++] = l->data;
	session = srtest_session_for(sdi);
	hantek_dso3062l_parse_trigger(sdi);
	ck_assert(!devc.sw_trig);

	trig = sr_trigger_new(NULL);
	stage = sr_trigger_stage_add(trig);
	sr_trigger_match_add(stage, ch[2], SR_TRIGGER_ONE, 0);
	sr_trigger_match_add(stage, ch[3], SR_TRIGGER_ZERO, 0);
	sr_trigger_match_add(stage, ch[4], SR_TRIGGER_RISING, 0);
	sr_trigger_match_add(stage, ch[5], SR_TRIGGER_FALLING, 0);
	sr_trigger_match_add(stage, ch[17], SR_TRIGGER_EDGE, 0);
	sr_trigger_match_add(stage, ch[0], SR_TRIGGER_OVER, 1.0);
	sr_session_trigger_set(session, trig);
	hantek_dso3062l_parse_trigger(sdi);
	ck_assert(devc.sw_trig);
	ck_assert_uint_eq(devc.sw_level_mask, 0x0003);
	ck_assert_uint_eq(devc.sw_level_value, 0x0001);
	ck_assert_uint_eq(devc.sw_rise_mask, 0x0004);
	ck_assert_uint_eq(devc.sw_fall_mask, 0x0008);
	ck_assert_uint_eq(devc.sw_edge_mask, 0x8000);
	srtest_session_free(session);
	sr_trigger_free(trig);
}
END_TEST

START_TEST(test_roll_mode_command)
{
	static const uint8_t on[] = { 0x19, 0x00, 0x01, 0x00 };
	static const uint8_t off[] = { 0x19, 0x00, 0x00, 0x00 };

	hantek_dso3062l_roll_mode(sdi, TRUE);
	hantek_dso3062l_roll_mode(sdi, FALSE);
	srtest_assert_bulk(0, EP_OUT, on, sizeof(on));
	srtest_assert_bulk(1, EP_OUT, off, sizeof(off));
}
END_TEST

Suite *suite_hantek_dso3062l_proto(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("hantek-dso3062l-protocol");

	tc = tcase_create("wire");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_ticks_for_rate);
	tcase_add_test(tc, test_samplerate_command);
	tcase_add_test(tc, test_send_cmd_errors);
	tcase_add_test(tc, test_htrigger_length);
	tcase_add_test(tc, test_offset_dac);
	tcase_add_test(tc, test_logic_threshold);
	tcase_add_test(tc, test_relay_word);
	tcase_add_test(tc, test_trigger_command);
	tcase_add_test(tc, test_trigger_level);
	tcase_add_test(tc, test_read_calibration);
	tcase_add_test(tc, test_get_speed);
	tcase_add_test(tc, test_depth_feasible);
	tcase_add_test(tc, test_parse_trigger);
	tcase_add_test(tc, test_roll_mode_command);
	suite_add_tcase(s, tc);

	return s;
}
