/*
 * REQ-DATA-3ba8c454 REQ-DATA-f6ea6d41 REQ-REL-c9816d3e REQ-FUNC-179cc7f1:
 * the ATK DL16 receive loop on scripted response blocks - transposition,
 * the sample limit, completion by byte count, the arm epoch and RLE.
 */

#include <config.h>
#include <string.h>
#include "../src/hardware/atk-dl16/protocol.h"
#include "internal.h"
#include "lib.h"

static struct dev_context devc;
static struct sr_dev_inst *sdi;
static struct sr_session *session;

static void setup(void)
{
	srtest_internal_setup();
	memset(&devc, 0, sizeof(devc));
	devc.samplerate = SR_MHZ(10);
	devc.limit_samples = 16;
	devc.capture_ratio = 1;
	devc.threshold = 1.6;
	devc.rxbuf = g_malloc0(ATK_DL16_READ_CHUNK);
	devc.pcbuf = g_malloc0(ATK_DL16_READ_CHUNK);
	devc.state = ATK_DL16_ACQ_READ;
	devc.started_us = g_get_monotonic_time();
	sdi = srtest_usb_sdi_new(&devc, 0, 16);
	session = srtest_session_for(sdi);
}

static void teardown(void)
{
	atk_dl16_free_buffers(&devc);
	srtest_session_free(session);
	srtest_internal_teardown();
}

static void push_block(uint8_t order, const uint8_t *payload, size_t len)
{
	uint8_t dev[ATK_DL16_BLOCK_SIZE];

	srtest_dl16_block(dev, order, payload, len);
	usbfake_push_bulk_in(dev, sizeof(dev));
}

static void push_ack(uint8_t status)
{
	const uint8_t p[4] = { 0, 0, ATK_DL16_CMD_TRIGGER, status };

	push_block(ATK_DL16_ORDER_ACK, p, sizeof(p));
}

/* Order 3: trigger position, then each channel's byte count, then flags. */
static void push_trigpos(uint64_t pos, uint64_t bytes, uint8_t flags)
{
	uint8_t p[2 + ATK_DL16_TRIGPOS_LEN] = { 0 };
	int ch, i;

	for (i = 0; i < 5; i++)
		p[2 + i] = (uint8_t)(pos >> (8 * i));
	for (ch = 0; ch < 16; ch++)
		for (i = 0; i < 5; i++)
			p[7 + ch * 5 + i] = (uint8_t)(bytes >> (8 * i));
	p[sizeof(p) - 1] = flags;
	push_block(ATK_DL16_ORDER_TRIGPOS, p, sizeof(p));
}

static void push_data(int ch, const uint8_t *bits, size_t n)
{
	uint8_t p[2 + 64] = { (uint8_t)ch, 0 };

	memcpy(p + 2, bits, n);
	push_block(ATK_DL16_ORDER_DATA, p, 2 + n);
}

static void push_done(uint8_t flag)
{
	const uint8_t p[3] = { 0, 0, flag };

	push_block(ATK_DL16_ORDER_DONE, p, sizeof(p));
}

/* Channel n carries a single 1 at sample n: sample s is then 1 << s. */
static void push_diagonal(void)
{
	uint8_t bits[2];
	int ch;

	for (ch = 0; ch < 16; ch++) {
		bits[0] = ch < 8 ? 1u << ch : 0;
		bits[1] = ch < 8 ? 0 : 1u << (ch - 8);
		push_data(ch, bits, 2);
	}
}

static void poll_n(int n)
{
	while (n--)
		atk_dl16_receive_data(-1, 0, sdi);
}

static uint16_t sample(unsigned s)
{
	return feedcap.logic->data[2 * s] | (feedcap.logic->data[2 * s + 1] << 8);
}

/* REQ-DATA-3ba8c454: LSB first, channel n in bit n, two bytes per sample. */
START_TEST(test_transpose)
{
	unsigned s;

	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 2, 0);
	push_diagonal();
	poll_n(19);
	ck_assert_uint_eq(feedcap.unitsize, 2);
	ck_assert_uint_eq(feedcap.logic->len, 32);
	for (s = 0; s < 16; s++)
		ck_assert_uint_eq(sample(s), 1u << s);
	/* Every channel delivered its announced count: done, no waiting. */
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
}
END_TEST

/* The diagonal, without data for channel `skip`. */
static void push_diagonal_except(int skip)
{
	uint8_t bits[2];
	int ch;

	for (ch = 0; ch < 16; ch++) {
		if (ch == skip)
			continue;
		bits[0] = ch < 8 ? 1u << ch : 0;
		bits[1] = ch < 8 ? 0 : 1u << (ch - 8);
		push_data(ch, bits, 2);
	}
}

static void disable_channel(int index)
{
	struct sr_channel *ch = g_slist_nth_data(sdi->channels, index);

	ch->enabled = FALSE;
}

/*
 * REQ-DATA-3ba8c454: a disabled channel that delivers no data does not
 * hold back the enabled ones; its bit stays clear.
 */
START_TEST(test_disabled_channel_silent)
{
	unsigned s;

	disable_channel(3);
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 2, 0);
	push_diagonal_except(3);
	poll_n(19);
	ck_assert_uint_eq(feedcap.logic->len, 32);
	for (s = 0; s < 16; s++)
		ck_assert_uint_eq(sample(s), s == 3 ? 0 : 1u << s);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
}
END_TEST

/* Data the device sends for a disabled channel is not forwarded. */
START_TEST(test_disabled_channel_ignored)
{
	unsigned s;

	disable_channel(0);
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 2, 0);
	push_diagonal();
	poll_n(19);
	ck_assert_uint_eq(feedcap.logic->len, 32);
	for (s = 0; s < 16; s++)
		ck_assert_uint_eq(sample(s), s == 0 ? 0 : 1u << s);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
}
END_TEST

/* REQ-DATA-f6ea6d41: never more than the limit in buffered mode. */
START_TEST(test_limit_clamps)
{
	devc.limit_samples = 12;
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 2, 0);
	push_diagonal();
	poll_n(19);
	ck_assert_uint_eq(feedcap.logic->len / 2, 12);
	ck_assert_uint_eq(devc.samples_sent, 12);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
}
END_TEST

/* Without a byte count, reaching the limit ends a buffered capture;
 * continuous mode does not clamp and keeps going. */
START_TEST(test_limit_without_count)
{
	push_ack(ATK_DL16_ACK_OK);
	push_diagonal();
	poll_n(17);
	ck_assert_uint_eq(feedcap.logic->len / 2, 16);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);

	feedcap_reset();
	devc.state = ATK_DL16_ACQ_READ;
	devc.samples_sent = 0;
	devc.continuous = TRUE;
	devc.limit_samples = 8;
	push_diagonal();
	poll_n(16);
	ck_assert_uint_eq(feedcap.logic->len / 2, 16);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_READ);
}
END_TEST

/* REQ-REL-c9816d3e: an end with channels short of their count is an
 * error naming both byte counts and both sample counts. */
START_TEST(test_short_capture)
{
	devc.limit_samples = 32;
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 4, 0);
	push_diagonal();
	push_done(0);
	logcap_start(SR_LOG_ERR);
	poll_n(19);
	ck_assert_uint_eq(feedcap.logic->len / 2, 16);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_READ);
	/* Three empty polls are not yet the end; the fourth is. */
	poll_n(3);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_READ);
	poll_n(1);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert(logcap_contains("Short capture: device sent 2 of 4 bytes "
		"per channel (16 samples of 32)."));
}
END_TEST

/* Before the 0x12 ack, frames belong to the previous run - except sample
 * data, which arms by itself. */
START_TEST(test_arm_epoch)
{
	push_done(0);
	push_trigpos(5, 2, 0);
	poll_n(2);
	ck_assert(!devc.armed);
	ck_assert(!devc.done_seen);
	ck_assert(!devc.trigger_pos_known);

	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(5, 2, 0);
	poll_n(2);
	ck_assert(devc.armed);
	ck_assert(devc.trigger_pos_known);
	ck_assert_uint_eq(devc.trigger_pos, 5);
	ck_assert(devc.have_expected);
	ck_assert_uint_eq(devc.expected[15], 2);

	devc.armed = FALSE;
	push_diagonal();
	poll_n(1);
	ck_assert(devc.armed);
}
END_TEST

START_TEST(test_rejected_parameters)
{
	push_ack(1);
	logcap_start(SR_LOG_ERR);
	poll_n(1);
	ck_assert(devc.failed);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert(logcap_contains("rejected the acquisition parameters "
		"(status 1)"));
}
END_TEST

/* [count][value] byte runs; a pair split across frames; zero counts skip. */
START_TEST(test_rle_expansion)
{
	static const uint8_t a[] = { 3, 0x0f, 0, 0x99, 1 };
	static const uint8_t b[] = { 0xf0, 2, 0x81 };
	static const uint8_t exp[] = { 0x0f, 0x0f, 0x0f, 0xf0, 0x81, 0x81 };

	devc.rle = TRUE;
	push_ack(ATK_DL16_ACK_OK);
	push_data(0, a, sizeof(a));
	push_data(0, b, sizeof(b));
	poll_n(3);
	ck_assert_uint_eq(devc.chan_len[0], sizeof(exp));
	ck_assert(!memcmp(devc.chan_buf[0], exp, sizeof(exp)));
	ck_assert_uint_eq(devc.chan_total[0], sizeof(exp));
}
END_TEST

/* Stream mode: the order-3 frame carries no byte counts, and an order-6
 * flag of 1 is an overrun. */
START_TEST(test_stream_mode_frames)
{
	devc.continuous = TRUE;
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(7, 2, 0);
	push_done(1);
	logcap_start(SR_LOG_WARN);
	poll_n(3);
	ck_assert(!devc.have_expected);
	ck_assert(devc.trigger_pos_known);
	ck_assert(devc.overrun);
	ck_assert(logcap_contains("ran out of stream capacity"));
}
END_TEST

/* An end without data: a plain error, or an RLE hint when RLE is on. */
START_TEST(test_end_without_data)
{
	push_ack(ATK_DL16_ACK_OK);
	push_done(0);
	logcap_start(SR_LOG_ERR);
	poll_n(6);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert(logcap_contains("ended the capture without returning any "
		"data"));

	devc.state = ATK_DL16_ACQ_READ;
	devc.empty_polls = 0;
	devc.rle = TRUE;
	poll_n(4);
	ck_assert(logcap_contains("With RLE this means the signal did not "
		"compress"));
}
END_TEST

START_TEST(test_no_data_timeout)
{
	devc.started_us = g_get_monotonic_time() - 11 * G_TIME_SPAN_SECOND;
	logcap_start(SR_LOG_ERR);
	poll_n(1);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert(logcap_contains("No data within 10 s; giving up."));
}
END_TEST

/* REQ-REL-c4189fac: a read error other than a timeout (here an unplug)
 * ends the acquisition at once; it is not an empty poll. */
START_TEST(test_read_error_ends_acquisition)
{
	usbfake_push_bulk_in_error(LIBUSB_ERROR_NO_DEVICE);
	logcap_start(SR_LOG_ERR);
	poll_n(1);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert_int_eq(devc.empty_polls, 0);
	ck_assert(logcap_contains("Bulk read failed: LIBUSB_ERROR_NO_DEVICE."));
}
END_TEST

/* REQ-REL-c4189fac: samples from reads earlier in the same poll reach the
 * session before a read error ends it. One full 64 KiB read keeps the
 * loop reading; the next read fails. */
START_TEST(test_read_error_keeps_earlier_reads)
{
	uint8_t *buf = g_malloc0(ATK_DL16_READ_CHUNK);
	uint8_t p[2 + 2] = { 0 };
	unsigned k;

	devc.limit_samples = 32;
	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 4, 0);
	for (k = 0; k < 32; k++) {
		p[0] = (uint8_t)(k % 16);
		srtest_dl16_block(buf + k * ATK_DL16_BLOCK_SIZE,
			ATK_DL16_ORDER_DATA, p, sizeof(p));
	}
	usbfake_push_bulk_in(buf, ATK_DL16_READ_CHUNK);
	g_free(buf);
	usbfake_push_bulk_in_error(LIBUSB_ERROR_NO_DEVICE);
	poll_n(3);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_DONE);
	ck_assert_uint_eq(feedcap.logic->len / 2, 32);
}
END_TEST

/* REQ-DATA-478375c3: whole blocks that arrived before a read timed out
 * are decoded like those of a completed read. */
START_TEST(test_timed_out_read_is_decoded)
{
	uint8_t *buf = g_malloc0(16 * ATK_DL16_BLOCK_SIZE);
	uint8_t p[2 + 2] = { 0 };
	unsigned s;
	int ch;

	push_ack(ATK_DL16_ACK_OK);
	push_trigpos(0, 2, 0);
	for (ch = 0; ch < 16; ch++) {
		p[0] = (uint8_t)ch;
		p[2] = ch < 8 ? 1u << ch : 0;
		p[3] = ch < 8 ? 0 : 1u << (ch - 8);
		srtest_dl16_block(buf + ch * ATK_DL16_BLOCK_SIZE,
			ATK_DL16_ORDER_DATA, p, sizeof(p));
	}
	usbfake_push_bulk_in_timed_out(buf, 16 * ATK_DL16_BLOCK_SIZE);
	g_free(buf);
	poll_n(3);
	ck_assert_uint_eq(feedcap.logic->len / 2, 16);
	for (s = 0; s < 16; s++)
		ck_assert_uint_eq(sample(s), 1u << s);
}
END_TEST

/* REQ-FUNC-179cc7f1: wake (0x87 01), drain, 0x11, 0x12 - no upload. */
START_TEST(test_arm_sequence)
{
	uint8_t stale[ATK_DL16_BLOCK_SIZE] = { 0 };
	uint8_t logical[ATK_DL16_BLOCK_SIZE];

	devc.state = ATK_DL16_ACQ_ARM;
	usbfake_push_bulk_in(stale, sizeof(stale));
	poll_n(1);
	ck_assert_int_eq(devc.state, ATK_DL16_ACQ_READ);
	ck_assert_uint_eq(usbfake_bulk_in_pending(), 0);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 3);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->len, 512);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[1], 0x87);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[2], 1);
	srtest_dl16_deinterleave(usbfake_bulk_out_get(1)->data->data, logical);
	ck_assert_uint_eq(logical[9], ATK_DL16_CMD_PARAM);
	srtest_dl16_deinterleave(usbfake_bulk_out_get(2)->data->data, logical);
	ck_assert_uint_eq(logical[9], ATK_DL16_CMD_TRIGGER);
	ck_assert_uint_eq(usbfake_out_count(), 3);
}
END_TEST

/* REQ-REL-d03d892b: a timeout is an empty read, so data queued behind
 * one is drained; three empty reads in a row end the drain. */
START_TEST(test_drain_waits_for_three_empty_reads)
{
	uint8_t blk[ATK_DL16_BLOCK_SIZE] = { 0 };

	usbfake_push_bulk_in(blk, sizeof(blk));
	usbfake_push_bulk_in_error(LIBUSB_ERROR_TIMEOUT);
	usbfake_push_bulk_in(blk, sizeof(blk));
	atk_dl16_drain(sdi);
	ck_assert_uint_eq(usbfake_bulk_in_pending(), 0);
	ck_assert_uint_eq(usbfake_bulk_in_calls, 6);
}
END_TEST

/* REQ-REL-d03d892b: any other read error stops the drain. */
START_TEST(test_drain_stops_on_read_error)
{
	uint8_t blk[ATK_DL16_BLOCK_SIZE] = { 0 };

	usbfake_push_bulk_in(blk, sizeof(blk));
	usbfake_push_bulk_in_error(LIBUSB_ERROR_IO);
	usbfake_push_bulk_in(blk, sizeof(blk));
	atk_dl16_drain(sdi);
	ck_assert_uint_eq(usbfake_bulk_in_calls, 2);
	ck_assert_uint_eq(usbfake_bulk_in_pending(), 1);
}
END_TEST

Suite *suite_atk_dl16_capture(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("atk-dl16-capture");

	tc = tcase_create("capture");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_transpose);
	tcase_add_test(tc, test_disabled_channel_silent);
	tcase_add_test(tc, test_disabled_channel_ignored);
	tcase_add_test(tc, test_limit_clamps);
	tcase_add_test(tc, test_limit_without_count);
	tcase_add_test(tc, test_short_capture);
	tcase_add_test(tc, test_arm_epoch);
	tcase_add_test(tc, test_rejected_parameters);
	tcase_add_test(tc, test_rle_expansion);
	tcase_add_test(tc, test_stream_mode_frames);
	tcase_add_test(tc, test_end_without_data);
	tcase_add_test(tc, test_no_data_timeout);
	tcase_add_test(tc, test_read_error_ends_acquisition);
	tcase_add_test(tc, test_read_error_keeps_earlier_reads);
	tcase_add_test(tc, test_timed_out_read_is_decoded);
	tcase_add_test(tc, test_arm_sequence);
	tcase_add_test(tc, test_drain_waits_for_three_empty_reads);
	tcase_add_test(tc, test_drain_stops_on_read_error);
	suite_add_tcase(s, tc);

	return s;
}
