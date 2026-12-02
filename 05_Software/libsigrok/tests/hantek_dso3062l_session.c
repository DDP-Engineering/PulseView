/*
 * REQ-REL-496a6fbf REQ-REL-dbdc159f REQ-FUNC-a27b129e REQ-DATA-13a6df9b
 * REQ-FUNC-cd9b6208: DSO-3062L acquisition start, stop and a whole one-shot
 * session on a fake USB bus. The driver's api.c is compiled into this file
 * so its static driver structure is reachable.
 */

#include "../src/hardware/hantek-dso3062l/api.c"
#include <string.h>
#include "internal.h"
#include "lib.h"

static struct sr_dev_driver *di = &hantek_dso3062l_driver_info;

static void setup(void)
{
	srtest_internal_setup();
	ck_assert_int_eq(sr_driver_init(srtest_ctx, di), SR_OK);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

static struct sr_dev_inst *open_one(void)
{
	static const uint8_t high = DSO3062L_SPEED_HIGH;
	struct sr_dev_inst *sdi;
	GSList *devs;

	usbfake_add_device(1, 5, DSO3062L_VID, DSO3062L_PID, 3);
	devs = sr_driver_scan(di, NULL);
	ck_assert_uint_eq(g_slist_length(devs), 1);
	sdi = devs->data;
	g_slist_free(devs);
	usbfake_push_control_in(&high, 1);
	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);

	return sdi;
}

static int set(struct sr_dev_inst *sdi, struct sr_channel_group *cg,
	uint32_t key, GVariant *v)
{
	return sr_config_set(sdi, cg, key, v);
}

/* REQ-REL-496a6fbf: refused before any command reaches the device. */
START_TEST(test_start_refuses_infeasible)
{
	struct sr_dev_inst *sdi = open_one();
	unsigned n0;

	set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(16000000));
	set(sdi, NULL, SR_CONF_SAMPLERATE, g_variant_new_uint64(SR_MHZ(50)));
	n0 = usbfake_out_count();
	ck_assert_int_eq(di->dev_acquisition_start(sdi), SR_ERR_ARG);
	ck_assert_uint_eq(usbfake_out_count(), n0);
}
END_TEST

/* REQ-FUNC-a27b129e REQ-REL-dbdc159f: roll on before configuring, the
 * free-running writer started, and roll off before the end of the feed. */
START_TEST(test_continuous_start_stop)
{
	struct sr_dev_inst *sdi = open_one();
	struct dev_context *devc = sdi->priv;
	struct sr_session *session;
	const struct usbfake_xfer *x;
	unsigned n0, i;
	int roll_off_seq = -1;

	session = srtest_session_for(sdi);
	set(sdi, NULL, SR_CONF_CONTINUOUS, g_variant_new_boolean(TRUE));
	set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(16000000));
	set(sdi, NULL, SR_CONF_SAMPLERATE, g_variant_new_uint64(SR_MHZ(50)));
	n0 = usbfake_bulk_out_count();
	ck_assert_int_eq(di->dev_acquisition_start(sdi), SR_OK);
	x = usbfake_bulk_out_get(n0);
	ck_assert_uint_eq(x->data->data[0], DSO3062L_CMD_ROLL_MODE);
	ck_assert_uint_eq(x->data->data[2], 1);
	x = usbfake_bulk_out_get(usbfake_bulk_out_count() - 1);
	ck_assert_uint_eq(x->data->data[0], DSO3062L_CMD_START_COLLECT);
	ck_assert_int_eq(devc->state, DSO3062L_ACQ_ROLL_ARM);
	ck_assert_uint_eq(feedcap_count(SR_DF_HEADER), 1);

	ck_assert_int_eq(di->dev_acquisition_stop(sdi), SR_OK);
	for (i = 0; i < usbfake_out_count(); i++) {
		x = usbfake_out_get(i);
		if (!x->control && x->data->data[0] == DSO3062L_CMD_ROLL_MODE
		    && x->data->data[2] == 0)
			roll_off_seq = x->seq;
	}
	ck_assert_int_gt(roll_off_seq, 0);
	ck_assert_int_lt(roll_off_seq, feedcap_seq_of(SR_DF_END));
	ck_assert_int_eq(devc->state, DSO3062L_ACQ_IDLE);
	srtest_session_free(session);
}
END_TEST

static void push_bulk_reply(uint32_t first3)
{
	uint8_t pkt[DSO3062L_EP_PACKET_SIZE] = { 0 };

	pkt[0] = first3 & 0xff;
	pkt[1] = (first3 >> 8) & 0xff;
	pkt[2] = (first3 >> 16) & 0xff;
	usbfake_push_bulk_in(pkt, sizeof(pkt));
}

/* REQ-DATA-13a6df9b REQ-FUNC-cd9b6208: a whole one-shot session. */
START_TEST(test_one_shot_session)
{
	struct sr_dev_inst *sdi = open_one();
	struct sr_session *session;
	GByteArray *s;
	uint8_t g[4] = { 0 };
	uint32_t i;

	push_bulk_reply(DSO3062L_STATE_READY_8BIT);
	push_bulk_reply(0x100123);
	s = g_byte_array_new();
	for (i = 0; i < 0x123 + 0x200 + 10240 + 64; i++) {
		g[2] = i & 0xff;
		g_byte_array_append(s, g, 4);
	}
	usbfake_push_bulk_in(s->data, s->len);
	g_byte_array_unref(s);

	session = srtest_session_for(NULL);
	ck_assert_int_eq(sr_session_dev_add(session, sdi), SR_OK);
	ck_assert_int_eq(sr_session_start(session), SR_OK);
	ck_assert_int_eq(sr_session_run(session), SR_OK);

	ck_assert_uint_eq(feedcap_count(SR_DF_HEADER), 1);
	ck_assert_uint_eq(feedcap_count(SR_DF_END), 1);
	ck_assert_uint_eq(feedcap.logic->len, 10240 * 2);
	ck_assert_uint_eq(feedcap.logic->data[0], (0x123 + 0x200) & 0xff);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_SET_TRIGGER), 1);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_START_COLLECT), 1);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_START_TRIGGER), 1);
	ck_assert_uint_eq(usbfake_count_opcode(DSO3062L_CMD_FORCE_TRIGGER), 0);
	srtest_session_free(session);
}
END_TEST

Suite *suite_hantek_dso3062l_session(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("hantek-dso3062l-session");

	tc = tcase_create("session");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_set_timeout(tc, 30);
	tcase_add_test(tc, test_start_refuses_infeasible);
	tcase_add_test(tc, test_continuous_start_stop);
	tcase_add_test(tc, test_one_shot_session);
	suite_add_tcase(s, tc);

	return s;
}
