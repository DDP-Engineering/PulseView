/*
 * REQ-FUNC-4a87bdfa REQ-FUNC-c517e6ad REQ-FUNC-492a5cdf REQ-FUNC-936096fa
 * REQ-FUNC-47828854 REQ-FUNC-d3dc4e70 REQ-REL-ff7453f7 REQ-FUNC-179cc7f1
 * REQ-DATA-f6ea6d41 REQ-DATA-3ba8c454: the ATK DL16 driver through the
 * libsigrok API, on a fake USB bus. The driver's api.c is compiled into this
 * file so its static driver structure is reachable.
 */

#include "../src/hardware/atk-dl16/api.c"
#include <string.h>
#include "internal.h"
#include "lib.h"

static struct sr_dev_driver *di = &atk_dl16_driver_info;

static void setup(void)
{
	srtest_internal_setup();
	ck_assert_int_eq(sr_driver_init(srtest_ctx, di), SR_OK);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

static GSList *scan_conn(const char *conn)
{
	struct sr_config *src;
	GSList *opts, *devs;

	if (!conn)
		return sr_driver_scan(di, NULL);
	src = sr_config_new(SR_CONF_CONN, g_variant_new_string(conn));
	opts = g_slist_append(NULL, src);
	devs = sr_driver_scan(di, opts);
	g_slist_free_full(opts, (GDestroyNotify)sr_config_free);

	return devs;
}

static struct sr_dev_inst *scan_one(void)
{
	GSList *devs;
	struct sr_dev_inst *sdi;

	usbfake_add_device(3, 9, ATK_DL16_VID, ATK_DL16_PID, 2);
	devs = scan_conn(NULL);
	ck_assert_uint_eq(g_slist_length(devs), 1);
	sdi = devs->data;
	g_slist_free(devs);

	return sdi;
}

static struct sr_dev_inst *open_one(void)
{
	struct sr_dev_inst *sdi = scan_one();

	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);

	return sdi;
}

static struct sr_channel_group *group(const struct sr_dev_inst *sdi, int n)
{
	return g_slist_nth_data(sdi->channel_groups, n);
}

static int set(struct sr_dev_inst *sdi, struct sr_channel_group *cg,
	uint32_t key, GVariant *v)
{
	return sr_config_set(sdi, cg, key, v);
}

static GVariant *get(struct sr_dev_inst *sdi, struct sr_channel_group *cg,
	uint32_t key)
{
	GVariant *v = NULL;

	ck_assert_int_eq(sr_config_get(di, sdi, cg, key, &v), SR_OK);

	return v;
}

static uint64_t get_u64(struct sr_dev_inst *sdi, uint32_t key)
{
	GVariant *v = get(sdi, NULL, key);
	uint64_t r = g_variant_get_uint64(v);

	g_variant_unref(v);

	return r;
}

static uint32_t le32(const struct usbfake_xfer *x, int at)
{
	const uint8_t *d = x->data->data;

	return d[at] | (d[at + 1] << 8) | (d[at + 2] << 16)
		| ((uint32_t)d[at + 3] << 24);
}

/* REQ-FUNC-4a87bdfa REQ-FUNC-c517e6ad: identity, channels and groups. */
START_TEST(test_scan)
{
	static const char *groups[] = { "Logic", "PWM0", "PWM1" };
	struct sr_dev_inst *sdi;
	struct sr_channel *ch;
	struct sr_channel_group *cg;
	GSList *devs, *l;
	char name[8];
	int i;

	usbfake_add_device(3, 9, ATK_DL16_VID, ATK_DL16_PID, 2);
	usbfake_add_device(3, 10, ATK_DL16_VID, 0xffcd, 3);
	usbfake_add_device(4, 2, ATK_DL16_VID, ATK_DL16_PID, 1);
	devs = scan_conn(NULL);
	ck_assert_uint_eq(g_slist_length(devs), 2);
	sdi = devs->data;
	g_slist_free(devs);
	ck_assert_str_eq(sr_dev_inst_vendor_get(sdi), "ALIENTEK");
	ck_assert_str_eq(sr_dev_inst_model_get(sdi), "ATK DL16");
	ck_assert_str_eq(sr_dev_inst_connid_get(sdi), "usb/3-2");
	ck_assert_uint_eq(g_slist_length(sdi->channels), 18);
	for (i = 0, l = sdi->channels; l; l = l->next, i++) {
		ch = l->data;
		ck_assert_int_eq(ch->index, i);
		if (i < 16) {
			g_snprintf(name, sizeof(name), "D%d", i);
			ck_assert_int_eq(ch->type, SR_CHANNEL_LOGIC);
			ck_assert(ch->enabled);
		} else {
			g_snprintf(name, sizeof(name), "PWM%d", i - 16);
			ck_assert_int_eq(ch->type, SR_CHANNEL_ANALOG);
			ck_assert(!ch->enabled);
		}
		ck_assert_str_eq(ch->name, name);
	}
	ck_assert_uint_eq(g_slist_length(sdi->channel_groups), 3);
	for (i = 0; i < 3; i++) {
		cg = group(sdi, i);
		ck_assert_str_eq(cg->name, groups[i]);
		ck_assert_uint_eq(g_slist_length(cg->channels), i ? 1 : 16);
	}

	devs = scan_conn("4.2");
	ck_assert_uint_eq(g_slist_length(devs), 1);
	g_slist_free(devs);
	ck_assert_uint_eq(g_slist_length(scan_conn("3.10")), 0);
}
END_TEST

START_TEST(test_defaults_and_lists)
{
	struct sr_dev_inst *sdi = scan_one();
	GVariant *v, *a;
	gsize n;
	uint64_t lo, hi;
	const uint64_t *rates;

	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_MHZ(10));
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_LIMIT_SAMPLES), 1000000);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_CAPTURE_RATIO), 1);
	v = get(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM);
	ck_assert(g_variant_get_double(v) == 1.6);
	g_variant_unref(v);
	v = get(sdi, group(sdi, 1), SR_CONF_OUTPUT_FREQUENCY);
	ck_assert(g_variant_get_double(v) == 1000.0);
	g_variant_unref(v);
	v = get(sdi, group(sdi, 2), SR_CONF_DUTY_CYCLE);
	ck_assert(g_variant_get_double(v) == 50.0);
	g_variant_unref(v);

	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_SAMPLERATE,
		&v), SR_OK);
	a = g_variant_lookup_value(v, "samplerates", G_VARIANT_TYPE("at"));
	rates = g_variant_get_fixed_array(a, &n, sizeof(uint64_t));
	ck_assert_uint_eq(n, 13);
	ck_assert_uint_eq(rates[0], SR_MHZ(1));
	ck_assert_uint_eq(rates[12], SR_MHZ(500));
	g_variant_unref(a);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		&v), SR_OK);
	g_variant_get(v, "(tt)", &lo, &hi);
	ck_assert(lo == 1024 && hi == 256000000);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, NULL,
		SR_CONF_VOLTAGE_THRESHOLD, &v), SR_OK);
	ck_assert_uint_eq(g_variant_n_children(v), 7);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, group(sdi, 0),
		SR_CONF_TRIGGER_MATCH, &v), SR_OK);
	ck_assert_uint_eq(g_variant_n_children(v), 5);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, group(sdi, 1),
		SR_CONF_DEVICE_OPTIONS, &v), SR_OK);
	ck_assert_uint_eq(g_variant_n_children(v), 3);
	g_variant_unref(v);
}
END_TEST

/* REQ-FUNC-492a5cdf REQ-FUNC-936096fa REQ-FUNC-47828854: setters. */
START_TEST(test_setters)
{
	static const uint64_t rates[] = {
		SR_MHZ(1), SR_MHZ(2), SR_MHZ(4), SR_MHZ(5), SR_MHZ(10),
		SR_MHZ(20), SR_MHZ(25), SR_MHZ(40), SR_MHZ(50), SR_MHZ(100),
		SR_MHZ(200), SR_MHZ(250), SR_MHZ(500),
	};
	struct sr_dev_inst *sdi = open_one();
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(rates); i++)
		ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
			g_variant_new_uint64(rates[i])), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(3))), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_GHZ(1))), SR_ERR_ARG);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_MHZ(500));

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(1023)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(256000001)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(1024)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(256000000)), SR_OK);

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_CAPTURE_RATIO,
		g_variant_new_uint64(0)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_CAPTURE_RATIO,
		g_variant_new_uint64(91)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_CAPTURE_RATIO,
		g_variant_new_uint64(90)), SR_OK);

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 2.5, 2.5)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 4.0, 4.0)), SR_ERR_ARG);
	/* REQ-FUNC-12f1fe0d: 1.0 V no longer snaps to the 0.9 V preset. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 1.0, 1.0)), SR_ERR_ARG);
	ck_assert(((struct dev_context *)sdi->priv)->threshold == 2.5);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 0.9, 0.9)), SR_OK);
	ck_assert(((struct dev_context *)sdi->priv)->threshold == 0.9);
	/* REQ-DATA-e8cacfab: the wire byte carries at most 12.7 V. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(12.7)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(-12.7)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(12.75)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(13.0)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(-13.0)), SR_ERR_ARG);
	ck_assert(((struct dev_context *)sdi->priv)->threshold == -12.7);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_RLE,
		g_variant_new_boolean(TRUE)), SR_OK);
	/* None of this touches the device. */
	ck_assert_uint_eq(usbfake_out_count(), 0);
}
END_TEST

/* REQ-FUNC-d3dc4e70: open generators are reprogrammed on every change;
 * out-of-range values are refused. */
START_TEST(test_pwm_config)
{
	struct sr_dev_inst *sdi = open_one();
	struct sr_channel_group *pwm0 = group(sdi, 1);

	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_ENABLED,
		g_variant_new_boolean(TRUE)), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(1), 4), 200000);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(1), 8), 100000);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(1e6)), SR_OK);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_DUTY_CYCLE,
		g_variant_new_double(25.0)), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_get(5)->data->data[3], 0x11);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(5), 4), 200);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(5), 8), 50);

	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(30e6)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(0.0)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_DUTY_CYCLE,
		g_variant_new_double(100.0)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_DUTY_CYCLE,
		g_variant_new_double(0.0)), SR_ERR_ARG);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 6);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(20e6)), SR_OK);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(7), 4), 10);

	/* A period beyond 32 bits and NaN are refused before they are
	 * stored, so a closed device cannot keep them either. */
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(0.04)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(NAN)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_DUTY_CYCLE,
		g_variant_new_double(NAN)), SR_ERR_ARG);
	ck_assert(((struct dev_context *)sdi->priv)->pwm[0].freq == 20e6);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 8);
	ck_assert_int_eq(set(sdi, pwm0, SR_CONF_OUTPUT_FREQUENCY,
		g_variant_new_double(0.05)), SR_OK);
	ck_assert_uint_eq(le32(usbfake_bulk_out_get(9), 4), 4000000000u);
}
END_TEST

/* Set while closed: stored; applied (FPGA woken first) when opened. */
START_TEST(test_pwm_applied_on_open)
{
	struct sr_dev_inst *sdi = scan_one();
	struct dev_context *devc = sdi->priv;

	devc->pwm[1].enabled = TRUE;
	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);
	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[1], 0x87);
	ck_assert_uint_eq(usbfake_bulk_out_get(1)->data->data[3], 0x21);
}
END_TEST

START_TEST(test_open_claim_failure)
{
	struct sr_dev_inst *sdi = scan_one();

	usbfake_claim_result = LIBUSB_ERROR_ACCESS;
	ck_assert_int_eq(sr_dev_open(sdi), SR_ERR);
	ck_assert_uint_eq(usbfake_close_count, 1);
	ck_assert_int_ne(sdi->status, SR_ST_ACTIVE);
}
END_TEST

/* REQ-REL-ff7453f7: 0x15, drain, then 0x87 00 - unless a PWM runs. */
START_TEST(test_stop_parks_fpga)
{
	struct sr_dev_inst *sdi = open_one();
	struct dev_context *devc = sdi->priv;
	struct sr_session *session = srtest_session_for(sdi);
	uint8_t logical[ATK_DL16_BLOCK_SIZE];
	uint8_t stale[ATK_DL16_BLOCK_SIZE] = { 0 };

	ck_assert_int_eq(di->dev_acquisition_start(sdi), SR_OK);
	usbfake_push_bulk_in(stale, sizeof(stale));
	ck_assert_int_eq(di->dev_acquisition_stop(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 2);
	srtest_dl16_deinterleave(usbfake_bulk_out_get(0)->data->data, logical);
	ck_assert_uint_eq(logical[9], ATK_DL16_CMD_STOP);
	ck_assert_uint_eq(usbfake_bulk_in_pending(), 0);
	ck_assert_uint_eq(usbfake_bulk_out_get(1)->data->data[1], 0x87);
	ck_assert_uint_eq(usbfake_bulk_out_get(1)->data->data[2], 0);
	ck_assert_uint_eq(feedcap_count(SR_DF_END), 1);

	devc->pwm[0].enabled = TRUE;
	ck_assert_int_eq(di->dev_acquisition_start(sdi), SR_OK);
	ck_assert_int_eq(di->dev_acquisition_stop(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 3);
	srtest_session_free(session);
}
END_TEST

static void push_block(uint8_t order, const uint8_t *payload, size_t len)
{
	uint8_t dev[ATK_DL16_BLOCK_SIZE];

	srtest_dl16_block(dev, order, payload, len);
	usbfake_push_bulk_in(dev, sizeof(dev));
}

/* REQ-FUNC-179cc7f1 REQ-DATA-f6ea6d41 REQ-FUNC-47828854: a whole buffered
 * session with a hardware trigger on D8 at a 25 % capture ratio. */
START_TEST(test_buffered_session)
{
	static const uint8_t ack[4] = { 0, 0, ATK_DL16_CMD_TRIGGER, 3 };
	struct sr_dev_inst *sdi = open_one();
	struct sr_session *session;
	struct sr_trigger *trig;
	uint8_t trigpos[2 + ATK_DL16_TRIGPOS_LEN] = { 0 };
	uint8_t data[2 + 128] = { 0 };
	uint8_t logical[ATK_DL16_BLOCK_SIZE];
	unsigned ch, s;

	set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(1024));
	set(sdi, NULL, SR_CONF_CAPTURE_RATIO, g_variant_new_uint64(25));
	push_block(ATK_DL16_ORDER_ACK, ack, sizeof(ack));
	for (ch = 0; ch < 16; ch++)
		trigpos[7 + ch * 5] = 128;
	push_block(ATK_DL16_ORDER_TRIGPOS, trigpos, sizeof(trigpos));
	/* D8 toggles every sample (0x55: LSB first), the rest stay low. */
	for (ch = 0; ch < 16; ch++) {
		data[0] = ch;
		memset(data + 2, ch == 8 ? 0x55 : 0x00, 128);
		push_block(ATK_DL16_ORDER_DATA, data, sizeof(data));
	}
	usbfake_bulk_in_gate = 3;

	session = srtest_session_for(NULL);
	trig = sr_trigger_new(NULL);
	sr_trigger_match_add(sr_trigger_stage_add(trig),
		g_slist_nth_data(sdi->channels, 8), SR_TRIGGER_RISING, 0);
	sr_session_trigger_set(session, trig);
	ck_assert_int_eq(sr_session_dev_add(session, sdi), SR_OK);
	ck_assert_int_eq(sr_session_start(session), SR_OK);
	ck_assert_int_eq(sr_session_run(session), SR_OK);

	ck_assert_uint_eq(feedcap.logic->len / 2, 1024);
	for (s = 0; s < 1024; s++)
		ck_assert_uint_eq(feedcap.logic->data[2 * s + 1],
			(s & 1) ? 0x00 : 0x01);
	ck_assert_uint_eq(feedcap_count(SR_DF_END), 1);

	ck_assert_uint_eq(usbfake_bulk_out_get(0)->data->data[1], 0x87);
	srtest_dl16_deinterleave(usbfake_bulk_out_get(1)->data->data, logical);
	ck_assert_uint_eq(logical[9], ATK_DL16_CMD_PARAM);
	ck_assert_uint_eq(logical[19] | (logical[20] << 8), 256);
	srtest_dl16_deinterleave(usbfake_bulk_out_get(2)->data->data, logical);
	ck_assert_uint_eq(logical[9], ATK_DL16_CMD_TRIGGER);
	ck_assert_uint_eq(logical[11 + 4], 0x9f);
	ck_assert_uint_eq(logical[19], 0);
	srtest_session_free(session);
	sr_trigger_free(trig);
}
END_TEST

Suite *suite_atk_dl16_api(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("atk-dl16-api");

	tc = tcase_create("api");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_set_timeout(tc, 30);
	tcase_add_test(tc, test_scan);
	tcase_add_test(tc, test_defaults_and_lists);
	tcase_add_test(tc, test_setters);
	tcase_add_test(tc, test_pwm_config);
	tcase_add_test(tc, test_pwm_applied_on_open);
	tcase_add_test(tc, test_open_claim_failure);
	tcase_add_test(tc, test_stop_parks_fpga);
	tcase_add_test(tc, test_buffered_session);
	suite_add_tcase(s, tc);

	return s;
}
