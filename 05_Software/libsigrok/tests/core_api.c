/*
 * REQ-DATA-27a75c31 REQ-FUNC-58ec1150 REQ-DATA-06fedcc9 REQ-FUNC-42cc892f
 * REQ-REL-83d7515a REQ-REL-057042e1: error strings, the log level, and the
 * argument and state checks of the config, scan and session entry points,
 * exercised on the demo driver.
 */

#include <config.h>
#include <string.h>
#include <check.h>
#include <libsigrok/libsigrok.h>
#include "lib.h"

static struct sr_dev_driver *demo;

static void setup(void)
{
	srtest_setup();
	demo = srtest_driver_get("demo");
	srtest_driver_init(srtest_ctx, demo);
}

static GSList *demo_scan(int logic, int analog)
{
	GSList *opts = NULL, *devs;

	if (logic >= 0)
		opts = g_slist_append(opts, srtest_config_new(
			SR_CONF_NUM_LOGIC_CHANNELS, g_variant_new_int32(logic)));
	if (analog >= 0)
		opts = g_slist_append(opts, srtest_config_new(
			SR_CONF_NUM_ANALOG_CHANNELS, g_variant_new_int32(analog)));
	devs = sr_driver_scan(demo, opts);
	g_slist_free_full(opts, (GDestroyNotify)srtest_config_free);

	return devs;
}

static struct sr_dev_inst *demo_dev(int logic, int analog)
{
	GSList *devs = demo_scan(logic, analog);
	struct sr_dev_inst *sdi;

	ck_assert_uint_eq(g_slist_length(devs), 1);
	sdi = devs->data;
	g_slist_free(devs);

	return sdi;
}

/* REQ-DATA-27a75c31: every code has its own text and name. */
START_TEST(test_strerror)
{
	static const char *names[] = {
		"SR_OK", "SR_ERR", "SR_ERR_MALLOC", "SR_ERR_ARG", "SR_ERR_BUG",
		"SR_ERR_SAMPLERATE", "SR_ERR_NA", "SR_ERR_DEV_CLOSED",
		"SR_ERR_TIMEOUT", "SR_ERR_CHANNEL_GROUP", "SR_ERR_DATA",
		"SR_ERR_IO",
	};
	int code, other;

	for (code = SR_OK; code >= SR_ERR_IO; code--) {
		ck_assert_str_eq(sr_strerror_name(code), names[-code]);
		ck_assert_str_ne(sr_strerror(code), "unknown error");
		for (other = SR_OK; other > code; other--)
			ck_assert_str_ne(sr_strerror(code), sr_strerror(other));
	}
	ck_assert_str_eq(sr_strerror(SR_ERR_ARG), "invalid argument");
	ck_assert_str_eq(sr_strerror(SR_ERR_IO - 1), "unknown error");
	ck_assert_str_eq(sr_strerror(1), "unknown error");
	ck_assert_str_eq(sr_strerror_name(-100), "unknown error code");
}
END_TEST

/* REQ-FUNC-58ec1150: levels NONE..SPEW apply, anything else is refused. */
START_TEST(test_loglevel)
{
	int level, saved = sr_log_loglevel_get();

	for (level = SR_LOG_NONE; level <= SR_LOG_SPEW; level++) {
		ck_assert_int_eq(sr_log_loglevel_set(level), SR_OK);
		ck_assert_int_eq(sr_log_loglevel_get(), level);
	}
	ck_assert_int_eq(sr_log_loglevel_set(SR_LOG_INFO), SR_OK);
	ck_assert_int_eq(sr_log_loglevel_set(-1), SR_ERR_ARG);
	ck_assert_int_eq(sr_log_loglevel_set(SR_LOG_SPEW + 1), SR_ERR_ARG);
	ck_assert_int_eq(sr_log_loglevel_get(), SR_LOG_INFO);
	sr_log_loglevel_set(saved);
}
END_TEST

/* REQ-DATA-06fedcc9: only published keys with the matching bit pass. */
START_TEST(test_config_key_checks)
{
	struct sr_dev_inst *sdi = demo_dev(-1, -1);
	GVariant *v;

	ck_assert_int_eq(sr_config_get(demo, sdi, NULL, 0x7fffffff, &v),
		SR_ERR_ARG);
	ck_assert_int_eq(sr_config_get(demo, sdi, NULL, SR_CONF_VDIV, &v),
		SR_ERR_ARG);
	/* TRIGGER_MATCH is LIST only; LIMIT_SAMPLES is GET and SET only. */
	ck_assert_int_eq(sr_config_get(demo, sdi, NULL,
		SR_CONF_TRIGGER_MATCH, &v), SR_ERR_ARG);
	ck_assert_int_eq(sr_config_list(demo, sdi, NULL,
		SR_CONF_LIMIT_SAMPLES, &v), SR_ERR_ARG);
	ck_assert_int_eq(sr_config_list(demo, sdi, NULL,
		SR_CONF_TRIGGER_MATCH, &v), SR_OK);
	g_variant_unref(v);
	ck_assert_int_eq(sr_config_get(demo, sdi, NULL, SR_CONF_SAMPLERATE,
		&v), SR_OK);
	ck_assert_uint_eq(g_variant_get_uint64(v), SR_KHZ(200));
	g_variant_unref(v);
}
END_TEST

/* REQ-FUNC-42cc892f: set and close need an open device. */
START_TEST(test_closed_device)
{
	struct sr_dev_inst *sdi = demo_dev(-1, -1);

	ck_assert_int_eq(sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(10)), SR_ERR_DEV_CLOSED);
	ck_assert_int_eq(sr_dev_close(sdi), SR_ERR_DEV_CLOSED);
	/* The demo driver has no config_commit, so commit has nothing to
	 * refuse. */
	ck_assert_int_eq(sr_config_commit(sdi), SR_OK);
	ck_assert_int_eq(sr_dev_open(sdi), SR_OK);
	ck_assert_int_eq(sr_config_set(sdi, NULL, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(10)), SR_OK);
	ck_assert_int_eq(sr_dev_close(sdi), SR_OK);
}
END_TEST

/* REQ-REL-83d7515a: uninitialized driver, unpublished or mistyped option. */
START_TEST(test_scan_refusals)
{
	struct sr_dev_driver *uninit = srtest_driver_get("demo");
	struct sr_dev_driver copy = *uninit;
	GSList *opts;

	copy.context = NULL;
	ck_assert_ptr_null(sr_driver_scan(&copy, NULL));
	opts = g_slist_append(NULL, srtest_config_new(SR_CONF_CONN,
		g_variant_new_string("1.2")));
	ck_assert_ptr_null(sr_driver_scan(demo, opts));
	g_slist_free_full(opts, (GDestroyNotify)srtest_config_free);
	opts = g_slist_append(NULL, srtest_config_new(SR_CONF_NUM_LOGIC_CHANNELS,
		g_variant_new_uint64(4)));
	ck_assert_ptr_null(sr_driver_scan(demo, opts));
	g_slist_free_full(opts, (GDestroyNotify)srtest_config_free);
	ck_assert_uint_eq(g_slist_length(demo_scan(4, 0)), 1);
}
END_TEST

static int fired;

static void count_cb(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	(void)sdi;
	(void)packet;
	(void)cb_data;
	fired++;
}

/* REQ-REL-057042e1: each invalid session refuses to start, and nothing
 * reaches the datafeed. */
START_TEST(test_session_start_refusals)
{
	struct sr_session *session;
	struct sr_dev_inst *sdi;
	struct sr_trigger *trig;
	GSList *l;

	sr_session_new(srtest_ctx, &session);
	sr_session_datafeed_callback_add(session, count_cb, NULL);
	ck_assert_int_eq(sr_session_start(session), SR_ERR_ARG);

	sdi = demo_dev(2, 0);
	sr_dev_open(sdi);
	sr_session_dev_add(session, sdi);
	trig = sr_trigger_new(NULL);
	sr_session_trigger_set(session, trig);
	ck_assert_int_ne(sr_session_start(session), SR_OK);
	sr_trigger_stage_add(trig);
	ck_assert_int_ne(sr_session_start(session), SR_OK);
	sr_session_trigger_set(session, NULL);
	sr_trigger_free(trig);

	for (l = sr_dev_inst_channels_get(sdi); l; l = l->next)
		sr_dev_channel_enable(l->data, FALSE);
	ck_assert_int_eq(sr_session_start(session), SR_ERR);
	ck_assert(!sr_session_is_running(session));
	ck_assert_int_eq(fired, 0);
	sr_session_destroy(session);
}
END_TEST

Suite *suite_core_api(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("core-api");

	tc = tcase_create("checks");
	tcase_add_checked_fixture(tc, setup, srtest_teardown);
	tcase_add_test(tc, test_strerror);
	tcase_add_test(tc, test_loglevel);
	tcase_add_test(tc, test_config_key_checks);
	tcase_add_test(tc, test_closed_device);
	tcase_add_test(tc, test_scan_refusals);
	tcase_add_test(tc, test_session_start_refusals);
	suite_add_tcase(s, tc);

	return s;
}
