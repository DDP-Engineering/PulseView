/*
 * REQ-FUNC-89ee1d64 REQ-FUNC-7dc7e00c REQ-FUNC-d05167b7 REQ-DATA-c80b016d
 * REQ-REL-4406c8a6 REQ-REL-83d7515a: DSO-3062L scan, configuration and
 * open through the libsigrok API, on a fake USB bus. The driver's api.c is compiled into this
 * file so its static driver structure is reachable.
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

	usbfake_add_device(1, 5, DSO3062L_VID, DSO3062L_PID, 3);
	devs = scan_conn(NULL);
	ck_assert_uint_eq(g_slist_length(devs), 1);
	sdi = devs->data;
	g_slist_free(devs);

	return sdi;
}

static struct sr_dev_inst *open_one(void)
{
	static const uint8_t high = DSO3062L_SPEED_HIGH;
	struct sr_dev_inst *sdi;

	sdi = scan_one();
	usbfake_push_control_in(&high, 1);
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

static void assert_str(GVariant *v, const char *s)
{
	ck_assert_str_eq(g_variant_get_string(v, NULL), s);
	g_variant_unref(v);
}

START_TEST(test_scan_uninitialized)
{
	struct sr_dev_driver copy = hantek_dso3062l_driver_info;

	copy.context = NULL;
	usbfake_add_device(1, 5, DSO3062L_VID, DSO3062L_PID, 3);
	ck_assert_ptr_null(sr_driver_scan(&copy, NULL));
}
END_TEST

/* REQ-FUNC-89ee1d64: one device per 04b5:3062, CH1/CH2 grouped, D0-D15. */
START_TEST(test_scan_identity)
{
	static const char *names[] = { "CH1", "CH2" };
	struct sr_dev_inst *sdi;
	struct sr_channel *ch;
	struct sr_channel_group *cg;
	GSList *devs, *l;
	char name[8];
	int i;

	usbfake_add_device(1, 5, DSO3062L_VID, DSO3062L_PID, 3);
	usbfake_add_device(1, 6, 0x1234, 0x5678, 4);
	usbfake_add_device(2, 7, DSO3062L_VID, DSO3062L_PID, 1);
	devs = scan_conn(NULL);
	ck_assert_uint_eq(g_slist_length(devs), 2);
	sdi = devs->data;
	ck_assert_str_eq(sr_dev_inst_vendor_get(sdi), "Hantek");
	ck_assert_str_eq(sr_dev_inst_model_get(sdi), "DSO-3062L");
	ck_assert_str_eq(sr_dev_inst_connid_get(sdi), "usb/1-3");
	ck_assert_uint_eq(g_slist_length(sdi->channels), 18);
	for (i = 0, l = sdi->channels; l; l = l->next, i++) {
		ch = l->data;
		ck_assert(ch->enabled);
		if (i < 2) {
			ck_assert_int_eq(ch->type, SR_CHANNEL_ANALOG);
			ck_assert_int_eq(ch->index, i);
			ck_assert_str_eq(ch->name, names[i]);
			continue;
		}
		g_snprintf(name, sizeof(name), "D%d", i - 2);
		ck_assert_int_eq(ch->type, SR_CHANNEL_LOGIC);
		ck_assert_int_eq(ch->index, i - 2);
		ck_assert_str_eq(ch->name, name);
	}
	ck_assert_uint_eq(g_slist_length(sdi->channel_groups), 2);
	for (i = 0; i < 2; i++) {
		cg = group(sdi, i);
		ck_assert_str_eq(cg->name, names[i]);
		ck_assert_uint_eq(g_slist_length(cg->channels), 1);
		ch = cg->channels->data;
		ck_assert_str_eq(ch->name, names[i]);
	}
	g_slist_free(devs);
}
END_TEST

START_TEST(test_scan_conn)
{
	GSList *devs;

	usbfake_add_device(1, 5, DSO3062L_VID, DSO3062L_PID, 3);
	usbfake_add_device(1, 6, 0x1234, 0x5678, 4);
	usbfake_add_device(2, 7, DSO3062L_VID, DSO3062L_PID, 1);
	devs = scan_conn("2.7");
	ck_assert_uint_eq(g_slist_length(devs), 1);
	assert_str(get(devs->data, NULL, SR_CONF_CONN), "2.7");
	g_slist_free(devs);
	ck_assert_uint_eq(g_slist_length(scan_conn("1.6")), 0);
}
END_TEST

START_TEST(test_defaults)
{
	struct sr_dev_inst *sdi = scan_one();
	GVariant *v;
	uint64_t p, q;
	double lo, hi;

	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_KHZ(200));
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_LIMIT_SAMPLES), 10240);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_CAPTURE_RATIO), 50);
	assert_str(get(sdi, NULL, SR_CONF_TRIGGER_SLOPE), "r");
	assert_str(get(sdi, NULL, SR_CONF_TRIGGER_SOURCE), "CH1");
	v = get(sdi, NULL, SR_CONF_TRIGGER_LEVEL);
	ck_assert(g_variant_get_double(v) == 1.0);
	g_variant_unref(v);
	v = get(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD);
	g_variant_get(v, "(dd)", &lo, &hi);
	ck_assert(lo == 1.4 && hi == 1.4);
	g_variant_unref(v);
	v = get(sdi, group(sdi, 1), SR_CONF_VDIV);
	g_variant_get(v, "(tt)", &p, &q);
	ck_assert(p == 500 && q == 1000);
	g_variant_unref(v);
	assert_str(get(sdi, group(sdi, 0), SR_CONF_COUPLING), "DC");
}
END_TEST

/* REQ-FUNC-7dc7e00c REQ-FUNC-d05167b7 REQ-DATA-c80b016d: the lists. */
START_TEST(test_lists)
{
	static const uint64_t rates[] = {
		SR_KHZ(100), SR_KHZ(200), SR_KHZ(500), SR_MHZ(1), SR_MHZ(2),
		SR_MHZ(5), SR_MHZ(10), SR_MHZ(20), SR_MHZ(50),
	};
	static const uint64_t vdiv[9][2] = {
		{ 10, 1000 }, { 20, 1000 }, { 50, 1000 }, { 100, 1000 },
		{ 200, 1000 }, { 500, 1000 }, { 1, 1 }, { 2, 1 }, { 5, 1 },
	};
	struct sr_dev_inst *sdi = scan_one();
	GVariant *v, *a;
	const uint64_t *u;
	const char **strv;
	gsize n, i;
	uint64_t p, q;

	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_SAMPLERATE,
		&v), SR_OK);
	a = g_variant_lookup_value(v, "samplerates", G_VARIANT_TYPE("at"));
	u = g_variant_get_fixed_array(a, &n, sizeof(uint64_t));
	ck_assert_uint_eq(n, ARRAY_SIZE(rates));
	ck_assert(!memcmp(u, rates, sizeof(rates)));
	g_variant_unref(a);
	g_variant_unref(v);

	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		&v), SR_OK);
	g_variant_get(v, "(tt)", &p, &q);
	ck_assert(p == 10240 && q == 16000000);
	g_variant_unref(v);

	for (i = 0; i < 2; i++) {
		ck_assert_int_eq(sr_config_list(di, sdi, group(sdi, i),
			SR_CONF_VDIV, &v), SR_OK);
		ck_assert_uint_eq(g_variant_n_children(v), 9);
		for (n = 0; n < 9; n++) {
			g_variant_get_child(v, n, "(tt)", &p, &q);
			ck_assert(p == vdiv[n][0] && q == vdiv[n][1]);
		}
		g_variant_unref(v);
		ck_assert_int_eq(sr_config_list(di, sdi, group(sdi, i),
			SR_CONF_COUPLING, &v), SR_OK);
		strv = g_variant_get_strv(v, &n);
		ck_assert_uint_eq(n, 3);
		ck_assert_str_eq(strv[0], "DC");
		ck_assert_str_eq(strv[1], "AC");
		ck_assert_str_eq(strv[2], "GND");
		g_free(strv);
		g_variant_unref(v);
	}

	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_TRIGGER_SOURCE,
		&v), SR_OK);
	strv = g_variant_get_strv(v, &n);
	ck_assert(n == 3 && !strcmp(strv[2], "EXT"));
	g_free(strv);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, NULL, SR_CONF_TRIGGER_MATCH,
		&v), SR_OK);
	ck_assert_uint_eq(g_variant_n_children(v), 5);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_list(di, sdi, NULL,
		SR_CONF_VOLTAGE_THRESHOLD, &v), SR_OK);
	ck_assert_uint_eq(g_variant_n_children(v), 9);
	g_variant_unref(v);
}
END_TEST

/* REQ-FUNC-7dc7e00c: what the samplerate setter accepts today. */
START_TEST(test_set_samplerate)
{
	static const uint64_t listed[] = {
		SR_KHZ(100), SR_KHZ(200), SR_KHZ(500), SR_MHZ(1), SR_MHZ(2),
		SR_MHZ(5), SR_MHZ(10), SR_MHZ(20), SR_MHZ(50),
	};
	struct sr_dev_inst *sdi = open_one();
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(listed); i++) {
		ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
			g_variant_new_uint64(listed[i])), SR_OK);
		ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), listed[i]);
	}

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(50))), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(60))), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(0)), SR_ERR_ARG);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_MHZ(50));
	/* REQ-FUNC-8b9f730a: only the listed rates. 300 kHz would truncate
	 * to 300.3 kHz; 25 MHz and 100 MHz divide exactly but are unlisted. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_KHZ(300))), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(25))), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(100))), SR_ERR_ARG);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_MHZ(50));
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_KHZ(100))), SR_OK);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_SAMPLERATE), SR_KHZ(100));
}
END_TEST

/* REQ-DATA-c80b016d: out-of-range depths are refused and not stored. */
START_TEST(test_set_limit)
{
	struct sr_dev_inst *sdi = open_one();

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(20000)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(10239)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(16000001)), SR_ERR_ARG);
	ck_assert_uint_eq(get_u64(sdi, SR_CONF_LIMIT_SAMPLES), 20000);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(10240)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(16000000)), SR_OK);
}
END_TEST

/* REQ-FUNC-d05167b7: ranges and couplings per group. */
START_TEST(test_set_vertical)
{
	struct sr_dev_inst *sdi = open_one();
	struct dev_context *devc = sdi->priv;
	GVariant *v;

	ck_assert_int_eq(set(sdi, group(sdi, 0), SR_CONF_VDIV,
		g_variant_new("(tt)", (uint64_t)100, (uint64_t)100)), SR_OK);
	ck_assert_int_eq(devc->vdiv_index, 6);
	ck_assert_int_eq(set(sdi, group(sdi, 0), SR_CONF_VDIV,
		g_variant_new("(tt)", (uint64_t)18, (uint64_t)1000)),
		SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, group(sdi, 1), SR_CONF_VDIV,
		g_variant_new("(tt)", (uint64_t)10, (uint64_t)1000)), SR_OK);
	ck_assert_int_eq(devc->ch2_vdiv_index, 0);
	ck_assert_int_eq(devc->vdiv_index, 6);
	/* Group keys need a group, both in the core and in the driver. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VDIV,
		g_variant_new("(tt)", (uint64_t)1, (uint64_t)1)), SR_ERR_ARG);
	v = g_variant_ref_sink(g_variant_new("(tt)", (uint64_t)1, (uint64_t)1));
	ck_assert_int_eq(di->config_set(SR_CONF_VDIV, v, sdi, NULL), SR_ERR_NA);
	g_variant_unref(v);

	ck_assert_int_eq(set(sdi, group(sdi, 0), SR_CONF_COUPLING,
		g_variant_new_string("AC")), SR_OK);
	ck_assert_int_eq(set(sdi, group(sdi, 1), SR_CONF_COUPLING,
		g_variant_new_string("GND")), SR_OK);
	ck_assert_int_eq(set(sdi, group(sdi, 1), SR_CONF_COUPLING,
		g_variant_new_string("XX")), SR_ERR_ARG);
	assert_str(get(sdi, group(sdi, 0), SR_CONF_COUPLING), "AC");
	assert_str(get(sdi, group(sdi, 1), SR_CONF_COUPLING), "GND");
	/* A device key under a group is refused by the core's key check. */
	ck_assert_int_eq(set(sdi, group(sdi, 0), SR_CONF_SAMPLERATE,
		g_variant_new_uint64(SR_MHZ(1))), SR_ERR_ARG);
}
END_TEST

START_TEST(test_set_trigger_and_threshold)
{
	struct sr_dev_inst *sdi = open_one();
	GVariant *v;

	ck_assert_int_eq(set(sdi, NULL, SR_CONF_TRIGGER_SLOPE,
		g_variant_new_string("f")), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_TRIGGER_SLOPE,
		g_variant_new_string("x")), SR_ERR_ARG);
	assert_str(get(sdi, NULL, SR_CONF_TRIGGER_SLOPE), "f");
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_TRIGGER_SOURCE,
		g_variant_new_string("EXT")), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_TRIGGER_SOURCE,
		g_variant_new_string("D0")), SR_ERR_ARG);
	assert_str(get(sdi, NULL, SR_CONF_TRIGGER_SOURCE), "EXT");
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_CAPTURE_RATIO,
		g_variant_new_uint64(100)), SR_OK);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_CAPTURE_RATIO,
		g_variant_new_uint64(101)), SR_ERR_ARG);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 1.65, 1.65)), SR_OK);
	v = get(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM);
	ck_assert(g_variant_get_double(v) == 1.65);
	g_variant_unref(v);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 5.0, 5.0)), SR_ERR_ARG);
	/* REQ-FUNC-12f1fe0d: 1.0 V is 0.1 V from the 0.9 V preset and no
	 * longer snaps to it; the previous threshold stays. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 1.0, 1.0)), SR_ERR_ARG);
	v = get(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM);
	ck_assert(g_variant_get_double(v) == 1.65);
	g_variant_unref(v);
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_VOLTAGE_THRESHOLD,
		g_variant_new("(dd)", 0.9, 0.9)), SR_OK);
	v = get(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM);
	ck_assert(g_variant_get_double(v) == 0.9);
	g_variant_unref(v);
	/* The custom threshold is stored unclamped; 0x41 clamps it later. */
	ck_assert_int_eq(set(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM,
		g_variant_new_double(42.0)), SR_OK);
	v = get(sdi, NULL, SR_CONF_LOGIC_THRESHOLD_CUSTOM);
	ck_assert(g_variant_get_double(v) == 42.0);
	g_variant_unref(v);
}
END_TEST

/* REQ-REL-4406c8a6: claim, then one byte of 0xb2; calibration optional. */
START_TEST(test_open)
{
	struct sr_dev_inst *sdi = scan_one();
	struct dev_context *devc = sdi->priv;
	static const uint8_t full = 0x00;
	uint8_t cal[144];

	memset(cal, 0x02, sizeof(cal));
	usbfake_push_control_in(&full, 1);
	usbfake_push_control_in(cal, sizeof(cal));
	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);
	ck_assert_int_eq(sdi->status, SR_ST_ACTIVE);
	ck_assert(devc->speed_verified);
	ck_assert(devc->cal_valid);
	ck_assert_uint_eq(usbfake_out_get(0)->request, DSO3062L_CTRL_GETSPEED);
	ck_assert_uint_eq(usbfake_out_get(1)->request, 0xa2);
	ck_assert_int_eq(sr_dev_close(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_release_count, 1);
	ck_assert_uint_eq(usbfake_close_count, 1);
}
END_TEST

START_TEST(test_open_failures)
{
	struct sr_dev_inst *sdi = scan_one();
	static const uint8_t high = DSO3062L_SPEED_HIGH;

	usbfake_claim_result = LIBUSB_ERROR_BUSY;
	ck_assert_int_eq(sr_dev_open(sdi), SR_ERR);
	ck_assert_uint_eq(usbfake_close_count, 1);
	ck_assert_int_ne(sdi->status, SR_ST_ACTIVE);

	usbfake_claim_result = 0;
	usbfake_push_control_in(&high, 0);
	ck_assert_int_eq(sr_dev_open(sdi), SR_ERR);
	ck_assert_uint_eq(usbfake_release_count, 1);
	ck_assert_uint_eq(usbfake_close_count, 2);

	usbfake_push_control_in(NULL, LIBUSB_ERROR_TIMEOUT);
	ck_assert_int_eq(sr_dev_open(sdi), SR_ERR);

	usbfake_open_result = LIBUSB_ERROR_ACCESS;
	ck_assert_int_ne(sr_dev_open(sdi), SR_OK);
	ck_assert_int_ne(sdi->status, SR_ST_ACTIVE);
}
END_TEST

Suite *suite_hantek_dso3062l_api(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("hantek-dso3062l-api");

	tc = tcase_create("api");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_scan_uninitialized);
	tcase_add_test(tc, test_scan_identity);
	tcase_add_test(tc, test_scan_conn);
	tcase_add_test(tc, test_defaults);
	tcase_add_test(tc, test_lists);
	tcase_add_test(tc, test_set_samplerate);
	tcase_add_test(tc, test_set_limit);
	tcase_add_test(tc, test_set_vertical);
	tcase_add_test(tc, test_set_trigger_and_threshold);
	tcase_add_test(tc, test_open);
	tcase_add_test(tc, test_open_failures);
	suite_add_tcase(s, tc);

	return s;
}
