/*
 * REQ-DATA-13a6df9b REQ-DATA-3f4722c2 REQ-FUNC-8d29b60d REQ-FUNC-bd1d63df
 * REQ-FUNC-a27b129e REQ-REL-7ebab736: DSO-3062L record reads, software
 * trigger, roll streaming and the arming state machine on a scripted bus.
 */

#include <config.h>
#include <math.h>
#include <string.h>
#include "../src/hardware/hantek-dso3062l/protocol.h"
#include "internal.h"
#include "lib.h"

static struct dev_context devc;
static struct sr_dev_inst *sdi;
static struct sr_session *session;

static void setup(void)
{
	srtest_internal_setup();
	memset(&devc, 0, sizeof(devc));
	devc.samplerate = SR_KHZ(200);
	devc.limit_samples = 10240;
	devc.vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.ch2_vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.capture_ratio = 50;
	devc.cal_valid = TRUE;
	sdi = srtest_usb_sdi_new(&devc, 2, 16);
	session = srtest_session_for(sdi);
}

static void teardown(void)
{
	srtest_session_free(session);
	srtest_internal_teardown();
}

/* A 0x17 reply: the 24-bit ring address in one 512-byte packet. */
static void push_address(uint32_t addr)
{
	uint8_t pkt[DSO3062L_EP_PACKET_SIZE] = { 0 };

	pkt[0] = addr & 0xff;
	pkt[1] = (addr >> 8) & 0xff;
	pkt[2] = (addr >> 16) & 0xff;
	usbfake_push_bulk_in(pkt, sizeof(pkt));
}

static void push_state(uint8_t state)
{
	uint8_t pkt[DSO3062L_EP_PACKET_SIZE] = { 0 };

	pkt[0] = state;
	usbfake_push_bulk_in(pkt, sizeof(pkt));
}

/*
 * A read stream: `skip_points` points of preamble, then `points` four-byte
 * groups [CH1 core A][CH1 core B or CH2][D0-D7][D8-D15], then a tail.
 * The logic word of point i is `logic(i)`.
 */
static void push_stream(uint32_t skip_points, uint32_t points,
	uint16_t (*logic)(uint32_t))
{
	GByteArray *s;
	uint8_t g[4];
	uint16_t w;
	uint32_t i;

	s = g_byte_array_sized_new((skip_points + points) * 4 + 4096);
	memset(g, 0xee, sizeof(g));
	for (i = 0; i < skip_points; i++)
		g_byte_array_append(s, g, 4);
	for (i = 0; i < points; i++) {
		w = logic(i);
		g[0] = (uint8_t)(i * 7);
		g[1] = (uint8_t)(255 - (i & 0xff));
		g[2] = w & 0xff;
		g[3] = w >> 8;
		g_byte_array_append(s, g, 4);
	}
	memset(g, 0x55, sizeof(g));
	for (i = 0; i < 1024; i++)
		g_byte_array_append(s, g, 4);
	usbfake_push_bulk_in(s->data, s->len);
	g_byte_array_unref(s);
}

static uint16_t counter(uint32_t i)
{
	return (uint16_t)i;
}

static uint16_t logic_at(uint32_t n)
{
	return feedcap.logic->data[2 * n] | (feedcap.logic->data[2 * n + 1] << 8);
}

/* REQ-DATA-13a6df9b: the read setup for one record, then its points. */
START_TEST(test_read_record)
{
	static const uint8_t start[] = {
		0x13, 0x00, 0xff, 0xeb, 0x0f, 0x00, 0xff, 0x80,
	};
	static const uint8_t len[] = {
		0x1b, 0x00, 0x46, 0x5a, 0x00, 0x00, 0x46, 0x00,
	};
	uint32_t i;

	/* Trigger 0x100123, half post-trigger: start 0xfed23, rem 0x123. */
	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, counter);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_OK);

	ck_assert_uint_eq(usbfake_bulk_out_count(), 4);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[0], 0x17);
	srtest_assert_bulk(1, DSO3062L_EP_OUT, start, sizeof(start));
	srtest_assert_bulk(2, DSO3062L_EP_OUT, len, sizeof(len));
	ck_assert_uint_eq(usbfake_bulk_out_get(3)->data->data[0], 0x05);
	ck_assert_uint_eq(usbfake_bulk_in_pending(), 0);

	ck_assert_uint_eq(feedcap.unitsize, 2);
	ck_assert_uint_eq(feedcap.logic->len, 10240 * 2);
	for (i = 0; i < 10240; i++)
		ck_assert_uint_eq(logic_at(i), (uint16_t)i);
}
END_TEST

/*
 * REQ-DATA-13a6df9b: the post-trigger length programmed with 0x0f is the
 * one the read path assumes, so the record read back ends where the
 * instrument stopped writing. 33 % of 10240 does not divide evenly.
 */
START_TEST(test_read_matches_htrigger_length)
{
	const uint32_t trig = 0x100123;
	const uint8_t *d;
	uint32_t pre, post, start, rem, words, v;

	devc.capture_ratio = 33;
	ck_assert_int_eq(hantek_dso3062l_set_htrigger_length(sdi, 10240, 33),
		SR_OK);
	d = usbfake_bulk_out_get(0)->data->data;
	pre = DSO3062L_RING_LIMIT - (d[2] | (d[3] << 8) | (d[4] << 16));
	post = DSO3062L_RING_LIMIT - (d[6] | (d[7] << 8) | (d[8] << 16));
	ck_assert_uint_eq(pre + post, 10240);

	start = trig + post - 10240;
	rem = start & 0x1ff;
	words = 2 * (10240 + rem) + 0x800;
	push_address(trig);
	push_stream(rem + 0x200, 10240, counter);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_OK);

	d = usbfake_bulk_out_get(2)->data->data;
	ck_assert_uint_eq(d[0], DSO3062L_CMD_SET_READ_START);
	v = d[2] | (d[3] << 8) | (d[4] << 16);
	ck_assert_uint_eq(v, start - rem - 1);
	d = usbfake_bulk_out_get(3)->data->data;
	ck_assert_uint_eq(d[0], DSO3062L_CMD_SET_READ_LEN);
	v = d[2] | (d[3] << 8) | (d[4] << 16);
	ck_assert_uint_eq(v, words);
	ck_assert_uint_eq(feedcap.logic->len, 10240 * 2);
}
END_TEST

/* REQ-DATA-3f4722c2: (count - 128) * volts/count with valid calibration. */
START_TEST(test_read_record_analog_volts)
{
	const double vpc = dso3062l_ranges_ch1[DSO3062L_RANGE_DEFAULT]
		.volts_per_count;
	float v;
	uint32_t i;

	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, counter);
	hantek_dso3062l_read_samples(sdi);

	ck_assert_uint_eq(feedcap.analog[0]->len, 10240);
	ck_assert_uint_eq(feedcap.analog[1]->len, 10240);
	ck_assert_int_eq(feedcap.analog_mq, SR_MQ_VOLTAGE);
	ck_assert_int_eq(feedcap.analog_unit, SR_UNIT_VOLT);
	ck_assert_int_eq(feedcap.analog_digits, 3);
	for (i = 0; i < 10240; i += 97) {
		v = g_array_index(feedcap.analog[0], float, i);
		ck_assert(fabs(v - ((uint8_t)(i * 7) - 128.0) * vpc) < 1e-5);
		v = g_array_index(feedcap.analog[1], float, i);
		ck_assert(fabs(v - ((255 - (i & 0xff)) - 128.0) * vpc) < 1e-5);
	}
}
END_TEST

/* Without calibration the range's measured zero applies; AC centres on
 * 129; a disabled CH2 emits nothing (slot 1 is CH1's second core). */
START_TEST(test_read_record_zero_and_ch2)
{
	const struct dso3062l_range *r = &dso3062l_ranges_ch1[5];
	struct sr_channel *ch2;
	float v;

	devc.cal_valid = FALSE;
	ch2 = g_slist_nth_data(sdi->channels, 1);
	ch2->enabled = FALSE;
	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, counter);
	hantek_dso3062l_read_samples(sdi);
	v = g_array_index(feedcap.analog[0], float, 10);
	ck_assert(fabs(v - (70.0 - r->zero_count) * r->volts_per_count) < 1e-5);
	ck_assert_uint_eq(feedcap.analog[1]->len, 0);

	feedcap_reset();
	devc.ch1_coupling = DSO3062L_COUPLING_AC;
	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, counter);
	hantek_dso3062l_read_samples(sdi);
	v = g_array_index(feedcap.analog[0], float, 10);
	ck_assert(fabs(v - (70.0 - 129.0) * r->volts_per_count) < 1e-5);
}
END_TEST

/* REQ-DATA-13a6df9b: a record deeper than one chunk is one read setup. */
START_TEST(test_read_deep_record)
{
	uint32_t trig = 0x400000, post, start, rem, i;

	devc.limit_samples = 1500000;
	post = 1500000 - 750000;
	start = trig + post - 1500000;
	rem = start & 0x1ff;
	push_address(trig);
	push_stream(rem + 0x200, 1500000, counter);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_count_opcode(0x13), 1);
	ck_assert_uint_eq(usbfake_count_opcode(0x1b), 1);
	ck_assert_uint_eq(usbfake_count_opcode(0x05), 1);
	ck_assert_uint_eq(feedcap.logic_packets, 2);
	ck_assert_uint_eq(feedcap.logic->len, 1500000 * 2);
	for (i = 0; i < 1500000; i += 4099)
		ck_assert_uint_eq(logic_at(i), (uint16_t)i);
}
END_TEST

START_TEST(test_read_short_stream)
{
	push_address(0x100123);
	push_stream(0x123 + 0x200, 5000, counter);
	logcap_start(SR_LOG_ERR);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_ERR);
	ck_assert(logcap_contains("Stream ended early: 0 of 10240 samples."));
	/* Nothing is forwarded until the whole record is in. */
	ck_assert_uint_eq(feedcap.logic->len, 0);
}
END_TEST

/* A record that would run past the ring limit, or start before zero,
 * is a placement miss (SR_ERR_NA) reported before any read setup. */
START_TEST(test_read_geometry_miss)
{
	push_address(0xfff000);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_ERR_NA);
	push_address(0x000100);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_ERR_NA);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);
	ck_assert_uint_eq(usbfake_count_opcode(0x17), 2);
	/* No 0x17 reply at all is a plain error. */
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_ERR);
}
END_TEST

static uint16_t d9_rises_at_3000(uint32_t i)
{
	return (uint16_t)((i & 0xff) | (i >= 3000 ? 0x0200 : 0));
}

/* REQ-FUNC-bd1d63df: trigger packet at the first match, capture-ratio
 * share of the record before it. */
START_TEST(test_soft_trigger)
{
	devc.capture_ratio = 10;
	devc.sw_trig = TRUE;
	devc.sw_rise_mask = 1u << 9;
	push_address(0x100000);
	push_stream(0x200, 10240, d9_rises_at_3000);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_OK);
	ck_assert_uint_eq(feedcap_count(SR_DF_TRIGGER), 1);
	ck_assert_int_eq(feedcap.trigger_at, 1024);
	ck_assert_uint_eq(feedcap.logic->len / 2, 1024 + 7240);
	ck_assert_uint_eq(logic_at(0), d9_rises_at_3000(1976));
	ck_assert_uint_eq(logic_at(1024), d9_rises_at_3000(3000));
}
END_TEST

START_TEST(test_soft_trigger_level_and_miss)
{
	devc.sw_trig = TRUE;
	devc.sw_level_mask = 0x0001;
	devc.sw_level_value = 0x0001;
	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, counter);
	hantek_dso3062l_read_samples(sdi);
	/* A level-only condition needs no previous sample: point 1. */
	ck_assert_int_eq(feedcap.trigger_at, 1);
	ck_assert_uint_eq(feedcap.logic->len / 2, 10240);

	feedcap_reset();
	devc.sw_level_mask = 0;
	devc.sw_level_value = 0;
	devc.sw_rise_mask = 1u << 10;
	push_address(0x100123);
	push_stream(0x123 + 0x200, 10240, d9_rises_at_3000);
	ck_assert_int_eq(hantek_dso3062l_read_samples(sdi), SR_OK);
	ck_assert_uint_eq(feedcap_count(SR_DF_TRIGGER), 0);
	ck_assert_uint_eq(feedcap.logic->len / 2, 10240);
}
END_TEST

/* REQ-FUNC-a27b129e: one roll tick reads up to a guard behind the writer
 * and advances the cursor by exactly what it forwarded. */
START_TEST(test_roll_read)
{
	static const uint8_t start[] = {
		0x13, 0x00, 0xff, 0x0f, 0x00, 0x00, 0xff, 0x80,
	};
	static const uint8_t len[] = {
		0x1b, 0x00, 0xd0, 0x0b, 0x00, 0x00, 0xd0, 0x00,
	};

	devc.roll_addr = 0x1000;
	push_address(0x1000 + DSO3062L_ROLL_GUARD_POINTS + 1000);
	push_stream(0x200, 1000, counter);
	ck_assert_int_eq(hantek_dso3062l_roll_read(sdi), SR_OK);
	srtest_assert_bulk(1, DSO3062L_EP_OUT, start, sizeof(start));
	srtest_assert_bulk(2, DSO3062L_EP_OUT, len, sizeof(len));
	ck_assert_uint_eq(feedcap.logic->len / 2, 1000);
	ck_assert_uint_eq(logic_at(999), 999);
	ck_assert_uint_eq(devc.roll_addr, 0x1000 + 1000);
	ck_assert_uint_eq(devc.roll_forwarded, 1000);
}
END_TEST

START_TEST(test_roll_read_wrap)
{
	devc.roll_addr = 0xffff00;
	push_address((0xffff00 + DSO3062L_ROLL_GUARD_POINTS + 1000)
		& (DSO3062L_RING_SIZE - 1));
	push_stream(0x100 + 0x200, 1000, counter);
	ck_assert_int_eq(hantek_dso3062l_roll_read(sdi), SR_OK);
	ck_assert_uint_eq(feedcap.logic->len / 2, 1000);
	ck_assert_uint_eq(devc.roll_addr, (0xffff00 + 1000) & 0xffffff);
}
END_TEST

/* Under the guard nothing is read; an overrun resyncs; a failed 0x17 is
 * a skipped tick, not an error. */
START_TEST(test_roll_read_idle_overrun_error)
{
	devc.roll_addr = 0x1000;
	push_address(0x1000 + DSO3062L_ROLL_GUARD_POINTS);
	ck_assert_int_eq(hantek_dso3062l_roll_read(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 1);

	push_address(0x1000 + DSO3062L_RING_SIZE / 2 + 1);
	ck_assert_int_eq(hantek_dso3062l_roll_read(sdi), SR_OK);
	ck_assert_uint_eq(devc.roll_addr, 0x1000 + DSO3062L_RING_SIZE / 2 + 1);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);

	ck_assert_int_eq(hantek_dso3062l_roll_read(sdi), SR_OK);
	ck_assert_uint_eq(feedcap.logic->len, 0);
}
END_TEST

/* REQ-REL-7ebab736: after 20 unanswered polls, force once in the window. */
START_TEST(test_force_trigger)
{
	devc.state = DSO3062L_ACQ_POLL;
	devc.collect_us = g_get_monotonic_time() - G_TIME_SPAN_SECOND;
	devc.poll_ticks = 10;
	push_state(0);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_FORCE_TRIGGER), 0);

	devc.poll_ticks = 19;
	push_state(0);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_FORCE_TRIGGER), 1);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_POLL);
	ck_assert_int_eq(devc.poll_ticks, 20);

	push_state(DSO3062L_STATE_READY_9BIT);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_READ);
}
END_TEST

/* The poll gives up after 160 + 40 * depth / rate ticks. */
START_TEST(test_poll_timeout)
{
	devc.state = DSO3062L_ACQ_POLL;
	devc.collect_us = g_get_monotonic_time() - G_TIME_SPAN_SECOND;
	devc.poll_ticks = 162;
	push_state(0);
	logcap_start(SR_LOG_ERR);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_DONE);
	ck_assert(logcap_contains("Timed out waiting for the capture"));
}
END_TEST

/* Arming: settle ticks cost nothing; an infeasible depth never sends 0x03;
 * a feasible one does and moves on; a placement miss re-arms three times. */
START_TEST(test_arming_states)
{
	devc.state = DSO3062L_ACQ_START_COLLECT;
	devc.settle_ticks = 2;
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.settle_ticks, 1);
	ck_assert_uint_eq(usbfake_out_count(), 0);

	devc.settle_ticks = 0;
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_START_COLLECT), 1);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_START_TRIGGER);
	ck_assert_int_eq(devc.settle_ticks, 5);

	devc.state = DSO3062L_ACQ_READ;
	devc.settle_ticks = 0;
	push_address(0xfff000);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_START_COLLECT);
	ck_assert_int_eq(devc.retries, 1);
	devc.retries = 3;
	devc.state = DSO3062L_ACQ_READ;
	push_address(0xfff000);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_DONE);

	devc.state = DSO3062L_ACQ_START_COLLECT;
	devc.limit_samples = 16000000;
	devc.samplerate = SR_MHZ(50);
	hantek_dso3062l_receive_data(-1, 0, sdi);
	ck_assert_int_eq(devc.state, DSO3062L_ACQ_DONE);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_START_COLLECT), 1);
}
END_TEST

Suite *suite_hantek_dso3062l_capture(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("hantek-dso3062l-capture");

	tc = tcase_create("capture");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_set_timeout(tc, 30);
	tcase_add_test(tc, test_read_record);
	tcase_add_test(tc, test_read_matches_htrigger_length);
	tcase_add_test(tc, test_read_record_analog_volts);
	tcase_add_test(tc, test_read_record_zero_and_ch2);
	tcase_add_test(tc, test_read_deep_record);
	tcase_add_test(tc, test_read_short_stream);
	tcase_add_test(tc, test_read_geometry_miss);
	tcase_add_test(tc, test_soft_trigger);
	tcase_add_test(tc, test_soft_trigger_level_and_miss);
	tcase_add_test(tc, test_roll_read);
	tcase_add_test(tc, test_roll_read_wrap);
	tcase_add_test(tc, test_roll_read_idle_overrun_error);
	tcase_add_test(tc, test_force_trigger);
	tcase_add_test(tc, test_poll_timeout);
	tcase_add_test(tc, test_arming_states);
	suite_add_tcase(s, tc);

	return s;
}
