/*
 * REQ-DATA-f273b2c4 REQ-FUNC-8f31cd8e REQ-FUNC-f6d22366 REQ-FUNC-98cc2786
 * REQ-DATA-940d45bb REQ-REL-65fa936f REQ-FUNC-3ef224ec REQ-FUNC-9f0dc71f
 * REQ-FUNC-e9bd9d1d: the demo device's layout, limits and patterns, and a
 * running session's datafeed through callbacks and transforms.
 */

#include <config.h>
#include <stdlib.h>
#include <string.h>
#include <check.h>
#include <libsigrok/libsigrok.h>
#include "lib.h"

static struct sr_dev_driver *demo;
static GByteArray *logic[2];
static GString *order;
static int analog_seen;
static float analog_first;
static int stopped;

static void setup(void)
{
	srtest_setup();
	demo = srtest_driver_get("demo");
	srtest_driver_init(srtest_ctx, demo);
	logic[0] = g_byte_array_new();
	logic[1] = g_byte_array_new();
	order = g_string_new(NULL);
	analog_seen = 0;
	stopped = 0;
}

static struct sr_dev_inst *demo_dev(int nlogic, int nanalog)
{
	GSList *opts = NULL, *devs;
	struct sr_dev_inst *sdi;

	if (nlogic >= 0)
		opts = g_slist_append(opts, srtest_config_new(
			SR_CONF_NUM_LOGIC_CHANNELS, g_variant_new_int32(nlogic)));
	if (nanalog >= 0)
		opts = g_slist_append(opts, srtest_config_new(
			SR_CONF_NUM_ANALOG_CHANNELS, g_variant_new_int32(nanalog)));
	devs = sr_driver_scan(demo, opts);
	g_slist_free_full(opts, (GDestroyNotify)srtest_config_free);
	ck_assert_uint_eq(g_slist_length(devs), 1);
	sdi = devs->data;
	g_slist_free(devs);
	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);

	return sdi;
}

/* Two callbacks; each appends its tag and the packet type to `order`. */
static void feed_cb(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	const struct sr_datafeed_logic *l;
	const struct sr_datafeed_analog *a;
	int tag = GPOINTER_TO_INT(cb_data);

	(void)sdi;
	g_string_append_printf(order, "%c%d ", 'a' + tag, packet->type);
	if (packet->type == SR_DF_LOGIC) {
		l = packet->payload;
		g_byte_array_append(logic[tag], l->data, l->length);
	} else if (packet->type == SR_DF_ANALOG && tag == 0) {
		a = packet->payload;
		if (!analog_seen++) {
			float *f = g_malloc(a->num_samples * sizeof(float));

			sr_analog_to_float(a, f);
			analog_first = f[0];
			g_free(f);
		}
	}
}

static void stopped_cb(void *data)
{
	(void)data;
	stopped++;
}

static struct sr_session *session_for(struct sr_dev_inst *sdi)
{
	struct sr_session *session;

	sr_session_new(srtest_ctx, &session);
	sr_session_datafeed_callback_add(session, feed_cb, GINT_TO_POINTER(0));
	sr_session_datafeed_callback_add(session, feed_cb, GINT_TO_POINTER(1));
	sr_session_stopped_callback_set(session, stopped_cb, NULL);
	sr_session_dev_add(session, sdi);

	return session;
}

static void run(struct sr_session *session)
{
	ck_assert_int_eq(sr_session_start(session), SR_OK);
	ck_assert_int_eq(sr_session_run(session), SR_OK);
}

static void set_pattern(struct sr_dev_inst *sdi, const char *pattern)
{
	struct sr_channel_group *cg = sr_dev_inst_channel_groups_get(sdi)->data;

	ck_assert_str_eq(cg->name, "Logic");
	ck_assert_int_eq(sr_config_set(sdi, cg, SR_CONF_PATTERN_MODE,
		g_variant_new_string(pattern)), SR_OK);
}

/* REQ-FUNC-8f31cd8e REQ-FUNC-f6d22366: channels, indices and groups. */
START_TEST(test_layout)
{
	static const char *dflt_groups[] = {
		"Logic", "Analog", "A0", "A1", "A2", "A3", "A4",
	};
	struct sr_dev_inst *sdi;
	struct sr_channel *ch;
	GSList *l;
	int i;

	sdi = demo_dev(-1, -1);
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channels_get(sdi)), 13);
	for (i = 0, l = sr_dev_inst_channels_get(sdi); l; l = l->next, i++) {
		ch = l->data;
		ck_assert_int_eq(ch->index, i);
		ck_assert(ch->enabled);
		ck_assert_int_eq(ch->type, i < 8 ? SR_CHANNEL_LOGIC
			: SR_CHANNEL_ANALOG);
	}
	ch = g_slist_nth_data(sr_dev_inst_channels_get(sdi), 8);
	ck_assert_str_eq(ch->name, "A0");
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channel_groups_get(sdi)), 7);
	for (i = 0, l = sr_dev_inst_channel_groups_get(sdi); l; l = l->next, i++)
		ck_assert_str_eq(((struct sr_channel_group *)l->data)->name,
			dflt_groups[i]);

	sdi = demo_dev(4, 2);
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channels_get(sdi)), 6);
	ch = g_slist_nth_data(sr_dev_inst_channels_get(sdi), 3);
	ck_assert_str_eq(ch->name, "D3");
	ch = g_slist_nth_data(sr_dev_inst_channels_get(sdi), 5);
	ck_assert_str_eq(ch->name, "A1");
	ck_assert_int_eq(ch->index, 5);
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channel_groups_get(sdi)), 4);

	sdi = demo_dev(0, 1);
	ck_assert_str_eq(((struct sr_channel_group *)
		sr_dev_inst_channel_groups_get(sdi)->data)->name, "Analog");
}
END_TEST

/* REQ-DATA-f273b2c4: 1 Hz to 1 GHz in 1 Hz steps. */
START_TEST(test_samplerate_range)
{
	struct sr_dev_inst *sdi = demo_dev(-1, -1);
	GVariant *v, *steps;
	const uint64_t *s;
	gsize n;

	ck_assert_int_eq(sr_config_list(demo, sdi, NULL, SR_CONF_SAMPLERATE,
		&v), SR_OK);
	steps = g_variant_lookup_value(v, "samplerate-steps",
		G_VARIANT_TYPE("at"));
	ck_assert_ptr_nonnull(steps);
	s = g_variant_get_fixed_array(steps, &n, sizeof(uint64_t));
	ck_assert_uint_eq(n, 3);
	ck_assert(s[0] == 1 && s[1] == SR_GHZ(1) && s[2] == 1);
	g_variant_unref(steps);
	g_variant_unref(v);
}
END_TEST

/* REQ-FUNC-98cc2786: setting one limit clears the other. */
START_TEST(test_limits_exclusive)
{
	struct sr_dev_inst *sdi = demo_dev(-1, -1);
	GVariant *v;

	sr_config_set(sdi, NULL, SR_CONF_LIMIT_MSEC, g_variant_new_uint64(200));
	sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(1000));
	sr_config_get(demo, sdi, NULL, SR_CONF_LIMIT_MSEC, &v);
	ck_assert_uint_eq(g_variant_get_uint64(v), 0);
	g_variant_unref(v);
	sr_config_set(sdi, NULL, SR_CONF_LIMIT_MSEC, g_variant_new_uint64(200));
	sr_config_get(demo, sdi, NULL, SR_CONF_LIMIT_SAMPLES, &v);
	ck_assert_uint_eq(g_variant_get_uint64(v), 0);
	g_variant_unref(v);
}
END_TEST

static void capture_pattern(const char *pattern, unsigned n)
{
	struct sr_dev_inst *sdi = demo_dev(4, 0);
	struct sr_session *session = session_for(sdi);

	set_pattern(sdi, pattern);
	sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(n));
	run(session);
	sr_session_destroy(session);
	ck_assert_uint_eq(logic[0]->len, n);
}

/* REQ-DATA-940d45bb: the counter patterns, one byte per sample. */
START_TEST(test_patterns)
{
	static const uint8_t one[] = { 0, 1, 2, 4, 8, 0, 1, 2, 4, 8 };
	static const uint8_t gray[] = { 1, 3, 2, 6, 7, 5, 4, 12, 13, 15 };
	unsigned i;

	capture_pattern("walking-one", 10);
	ck_assert(!memcmp(logic[0]->data, one, 10));
	g_byte_array_set_size(logic[0], 0);
	capture_pattern("walking-zero", 10);
	/* The inverse, masked to the four channels that exist. */
	for (i = 0; i < 10; i++)
		ck_assert_uint_eq(logic[0]->data[i], (uint8_t)~one[i] & 0x0f);
	g_byte_array_set_size(logic[0], 0);
	capture_pattern("graycode", 10);
	ck_assert(!memcmp(logic[0]->data, gray, 10));
	g_byte_array_set_size(logic[0], 0);
	capture_pattern("all-high", 10);
	for (i = 0; i < 10; i++)
		ck_assert_uint_eq(logic[0]->data[i], 0x0f);
}
END_TEST

/* REQ-REL-65fa936f REQ-FUNC-3ef224ec REQ-FUNC-98cc2786: run to the limit;
 * both callbacks see the same packets, in registration order. */
START_TEST(test_run_to_limit)
{
	struct sr_dev_inst *sdi = demo_dev(8, 0);
	struct sr_session *session = session_for(sdi);
	gchar **tok;
	unsigned i;

	set_pattern(sdi, "all-low");
	sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(1000));
	run(session);
	ck_assert_int_eq(stopped, 1);
	ck_assert(!sr_session_is_running(session));
	ck_assert_uint_eq(logic[0]->len, 1000);
	ck_assert(logic[1]->len == 1000
		&& !memcmp(logic[0]->data, logic[1]->data, 1000));
	tok = g_strsplit(g_strstrip(order->str), " ", -1);
	ck_assert_int_eq(atoi(tok[0] + 1), SR_DF_HEADER);
	for (i = 0; tok[i] && tok[i + 1]; i += 2) {
		ck_assert_int_eq(tok[i][0], 'a');
		ck_assert_int_eq(tok[i + 1][0], 'b');
		ck_assert_str_eq(tok[i] + 1, tok[i + 1] + 1);
	}
	ck_assert_int_eq(tok[i - 1][0], 'b');
	ck_assert_int_eq(atoi(tok[i - 1] + 1), SR_DF_END);
	g_strfreev(tok);
	sr_session_destroy(session);
}
END_TEST

/* REQ-FUNC-9f0dc71f REQ-FUNC-e9bd9d1d: invert complements logic; scale
 * multiplies analog. */
START_TEST(test_transforms)
{
	struct sr_dev_inst *sdi = demo_dev(8, 1);
	struct sr_session *session = session_for(sdi);
	struct sr_channel_group *a0;
	GHashTable *opts;
	unsigned i;
	float plain;

	set_pattern(sdi, "all-low");
	a0 = g_slist_nth_data(sr_dev_inst_channel_groups_get(sdi), 2);
	sr_config_set(sdi, a0, SR_CONF_PATTERN_MODE,
		g_variant_new_string("square"));
	sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(100));
	run(session);
	plain = analog_first;
	ck_assert(plain != 0.0);

	g_byte_array_set_size(logic[0], 0);
	analog_seen = 0;
	ck_assert_ptr_nonnull(sr_transform_new(sr_transform_find("invert"),
		NULL, sdi));
	opts = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
		(GDestroyNotify)g_variant_unref);
	g_hash_table_insert(opts, g_strdup("factor"),
		g_variant_ref_sink(g_variant_new("(xt)", (int64_t)-3, (uint64_t)2)));
	ck_assert_ptr_nonnull(sr_transform_new(sr_transform_find("scale"),
		opts, sdi));
	g_hash_table_destroy(opts);
	run(session);
	ck_assert_uint_eq(logic[0]->len, 100);
	for (i = 0; i < 100; i++)
		ck_assert_uint_eq(logic[0]->data[i], 0xff);
	ck_assert(analog_first == plain * -1.5f);
	sr_session_destroy(session);
}
END_TEST

Suite *suite_demo_session(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("demo-session");

	tc = tcase_create("demo");
	tcase_add_checked_fixture(tc, setup, srtest_teardown);
	tcase_set_timeout(tc, 20);
	tcase_add_test(tc, test_layout);
	tcase_add_test(tc, test_samplerate_range);
	tcase_add_test(tc, test_limits_exclusive);
	tcase_add_test(tc, test_patterns);
	tcase_add_test(tc, test_run_to_limit);
	tcase_add_test(tc, test_transforms);
	suite_add_tcase(s, tc);

	return s;
}
