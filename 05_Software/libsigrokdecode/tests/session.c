/*
 * This file is part of the libsigrokdecode project.
 *
 * Copyright (C) 2013 Uwe Hermann <uwe@hermann-uwe.de>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#include <config.h>
#include <libsigrokdecode-internal.h> /* First, to avoid compiler warning. */
#include <libsigrokdecode.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <check.h>
#include "lib.h"

/*
 * Check whether srd_session_new() works.
 * If it returns != SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_new)
{
	int ret;
	struct srd_session *sess;

	srd_init(NULL);
	ret = srd_session_new(&sess);
	fail_unless(ret == SRD_OK, "srd_session_new() failed: %d.", ret);
	srd_exit();
}
END_TEST

/*
 * Check whether srd_session_new() fails for bogus parameters.
 * If it returns SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_new_bogus)
{
	int ret;

	srd_init(NULL);
	ret = srd_session_new(NULL);
	fail_unless(ret != SRD_OK, "srd_session_new(NULL) worked.");
	srd_exit();
}
END_TEST

/*
 * Check whether multiple srd_session_new() calls work.
 * If any call returns != SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_new_multiple)
{
	int ret;
	struct srd_session *sess1, *sess2, *sess3;

	sess1 = sess2 = sess3 = NULL;

	srd_init(NULL);

	/* Multiple srd_session_new() calls must work. */
	ret = srd_session_new(&sess1);
	fail_unless(ret == SRD_OK, "srd_session_new() 1 failed: %d.", ret);
	ret = srd_session_new(&sess2);
	fail_unless(ret == SRD_OK, "srd_session_new() 2 failed: %d.", ret);
	ret = srd_session_new(&sess3);
	fail_unless(ret == SRD_OK, "srd_session_new() 3 failed: %d.", ret);

	/* The returned session pointers must all be non-NULL. */
	fail_unless(sess1 != NULL);
	fail_unless(sess2 != NULL);
	fail_unless(sess3 != NULL);

	/* The returned session pointers must not be the same. */
	fail_unless(sess1 != sess2);
	fail_unless(sess1 != sess3);
	fail_unless(sess2 != sess3);

	/* Each session must have another ID than any other session. */
	fail_unless(sess1->session_id != sess2->session_id);
	fail_unless(sess1->session_id != sess3->session_id);
	fail_unless(sess2->session_id != sess3->session_id);

	/* Destroying any of the sessions must work. */
	ret = srd_session_destroy(sess1);
	fail_unless(ret == SRD_OK, "srd_session_destroy() 1 failed: %d.", ret);
	ret = srd_session_destroy(sess2);
	fail_unless(ret == SRD_OK, "srd_session_destroy() 2 failed: %d.", ret);
	ret = srd_session_destroy(sess3);
	fail_unless(ret == SRD_OK, "srd_session_destroy() 3 failed: %d.", ret);

	srd_exit();
}
END_TEST

/*
 * Check whether srd_session_destroy() works.
 * If it returns != SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_destroy)
{
	int ret;
	struct srd_session *sess;

	srd_init(NULL);
	srd_session_new(&sess);
	ret = srd_session_destroy(sess);
	fail_unless(ret == SRD_OK, "srd_session_destroy() failed: %d.", ret);
	srd_exit();
}
END_TEST

/*
 * Check whether srd_session_destroy() fails for bogus sessions.
 * If it returns SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_destroy_bogus)
{
	int ret;

	srd_init(NULL);
	ret = srd_session_destroy(NULL);
	fail_unless(ret != SRD_OK, "srd_session_destroy() failed: %d.", ret);
	srd_exit();
}
END_TEST

static void conf_check_ok(struct srd_session *sess, int key, uint64_t x)
{
	int ret;

	ret = srd_session_metadata_set(sess, key, g_variant_new_uint64(x));
	fail_unless(ret == SRD_OK, "srd_session_metadata_set(%p, %d, %"
		PRIu64 ") failed: %d.", sess, key, x, ret);
}

static void conf_check_fail(struct srd_session *sess, int key, uint64_t x)
{
	int ret;
	GVariant *value = g_variant_new_uint64(x);

	ret = srd_session_metadata_set(sess, key, value);
	fail_unless(ret != SRD_OK, "srd_session_metadata_set(%p, %d, %"
		PRIu64 ") worked.", sess, key, x);
	if (ret != SRD_OK)
		g_variant_unref(value);
}

static void conf_check_fail_null(struct srd_session *sess, int key)
{
	int ret;

	ret = srd_session_metadata_set(sess, key, NULL);
	fail_unless(ret != SRD_OK,
		"srd_session_metadata_set(NULL) for key %d worked.", key);
}

static void conf_check_fail_str(struct srd_session *sess, int key, const char *s)
{
	int ret;
	GVariant *value = g_variant_new_string(s);

	ret = srd_session_metadata_set(sess, key, value);
	fail_unless(ret != SRD_OK, "srd_session_metadata_set() for key %d "
		"failed: %d.", key, ret);
	if (ret != SRD_OK)
		g_variant_unref(value);
}

/*
 * Check whether srd_session_metadata_set() works.
 * If it returns != SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_metadata_set)
{
	uint64_t i;
	struct srd_session *sess;

	srd_init(NULL);
	srd_session_new(&sess);
	/* Try a bunch of values. */
	for (i = 0; i < 1000; i++)
		conf_check_ok(sess, SRD_CONF_SAMPLERATE, i);
	/* Try the max. possible value. */
	conf_check_ok(sess, SRD_CONF_SAMPLERATE, UINT64_MAX);
	srd_session_destroy(sess);
	srd_exit();
}
END_TEST

/*
 * Check whether srd_session_metadata_set() fails with invalid input.
 * If it returns SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_session_metadata_set_bogus)
{
	struct srd_session *sess;

	srd_init(NULL);
	srd_session_new(&sess);

	/* Incorrect GVariant type (currently only uint64 is used). */
	conf_check_fail_str(sess, SRD_CONF_SAMPLERATE, "");
	conf_check_fail_str(sess, SRD_CONF_SAMPLERATE, "Foo");

	/* NULL data pointer. */
	conf_check_fail_null(sess, SRD_CONF_SAMPLERATE);

	/* NULL session. */
	conf_check_fail(NULL, SRD_CONF_SAMPLERATE, 0);

	/* Invalid keys. */
	conf_check_fail(sess, -1, 0);
	conf_check_fail(sess, 9, 0);
	conf_check_fail(sess, 123, 0);

	srd_session_destroy(sess);
	srd_exit();
}
END_TEST

/*
 * Check whether srd_session_terminate_reset() succeeds on newly created
 * sessions, as well as after calling start() and meta(). No data is fed
 * to decoders here.
 */
START_TEST(test_session_reset_nodata)
{
	struct srd_session *sess;
	int ret;
	GVariant *data;

	srd_init(NULL);
	srd_session_new(&sess);
	ret = srd_session_terminate_reset(sess);
	fail_unless(ret == SRD_OK, "srd_session_terminate_reset() failed: %d.", ret);
	ret = srd_session_start(sess);
	fail_unless(ret == SRD_OK, "srd_session_start() failed: %d.", ret);
	ret = srd_session_terminate_reset(sess);
	fail_unless(ret == SRD_OK, "srd_session_terminate_reset() failed: %d.", ret);
	data = g_variant_new_uint64(1000000);
	ret = srd_session_metadata_set(sess, SRD_CONF_SAMPLERATE, data);
	fail_unless(ret == SRD_OK, "srd_session_metadata_set() failed: %d.", ret);
	ret = srd_session_terminate_reset(sess);
	fail_unless(ret == SRD_OK, "srd_session_terminate_reset() failed: %d.", ret);
	ret = srd_session_destroy(sess);
	fail_unless(ret == SRD_OK, "srd_session_destroy() failed: %d.", ret);
	srd_exit();
}
END_TEST

static void count_output(struct srd_proto_data *pdata, void *cb_data)
{
	(void)pdata;
	(*(int *)cb_data)++;
}

/*
 * A started session with one uart instance whose rx is input channel 0.
 * With NULL options the instance keeps no option defaults at all.
 */
static struct srd_session *uart_session(int *outputs, gboolean null_options)
{
	struct srd_session *sess;
	struct srd_decoder_inst *inst;
	GHashTable *channels, *options;

	srd_init(DECODERS_TESTDIR);
	srd_decoder_load("uart");
	srd_session_new(&sess);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_ANN, count_output, outputs);
	options = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
			(GDestroyNotify)g_variant_unref);
	inst = srd_inst_new(sess, "uart", null_options ? NULL : options);
	g_hash_table_destroy(options);
	channels = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
			(GDestroyNotify)g_variant_unref);
	g_hash_table_insert(channels, g_strdup("rx"),
			g_variant_ref_sink(g_variant_new_int32(0)));
	srd_inst_channel_set_all(inst, channels);
	g_hash_table_destroy(channels);
	srd_session_metadata_set(sess, SRD_CONF_SAMPLERATE,
			g_variant_new_uint64(1000000));
	srd_session_start(sess);
	return sess;
}

/*
 * REQ-FUNC-22b86682: srd_session_send() rejects unusable chunks with
 * SRD_ERR_ARG and keeps accepting the next contiguous chunk.
 */
START_TEST(test_session_send_bogus)
{
	struct srd_session *sess;
	uint8_t idle[16];
	int ret, outputs = 0;

	memset(idle, 0xff, sizeof(idle));
	sess = uart_session(&outputs, FALSE);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_OK, "valid chunk failed: %d.", ret);
	ret = srd_session_send(sess, 8, 16, NULL, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "NULL buffer: %d.", ret);
	ret = srd_session_send(sess, 8, 16, idle, 0, 1);
	fail_unless(ret == SRD_ERR_ARG, "empty buffer: %d.", ret);
	ret = srd_session_send(sess, 8, 16, idle, 8, 0);
	fail_unless(ret == SRD_ERR_ARG, "unit size 0: %d.", ret);
	ret = srd_session_send(sess, 9, 17, idle, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "start skips ahead: %d.", ret);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "start goes back: %d.", ret);
	ret = srd_session_send(sess, 8, 7, idle, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "end below start: %d.", ret);
	ret = srd_session_send(NULL, 8, 16, idle, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "NULL session: %d.", ret);
	ret = srd_session_send(sess, 8, 16, idle, 8, 1);
	fail_unless(ret == SRD_OK, "next contiguous chunk failed: %d.", ret);
	fail_unless(outputs == 0, "idle input produced %d annotations.", outputs);
	srd_session_destroy(sess);
	srd_exit();
}
END_TEST

/*
 * REQ-FUNC-8f7ec57d: after srd_session_terminate_reset() a session that
 * already decoded samples accepts a new acquisition from sample 0.
 */
START_TEST(test_session_reset_after_data)
{
	struct srd_session *sess;
	uint8_t idle[8];
	int ret, outputs = 0;

	memset(idle, 0xff, sizeof(idle));
	sess = uart_session(&outputs, FALSE);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_OK, "first chunk failed: %d.", ret);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_ERR_ARG, "restart without reset: %d.", ret);
	ret = srd_session_terminate_reset(sess);
	fail_unless(ret == SRD_OK, "terminate_reset failed: %d.", ret);
	/* uart's reset() clears its samplerate, as PulseView expects. */
	ret = srd_session_metadata_set(sess, SRD_CONF_SAMPLERATE,
			g_variant_new_uint64(1000000));
	fail_unless(ret == SRD_OK, "metadata after reset failed: %d.", ret);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_OK, "restart after reset failed: %d.", ret);
	ret = srd_session_terminate_reset(sess);
	fail_unless(ret == SRD_OK, "second terminate_reset failed: %d.", ret);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_ERR_TERM_REQ,
		"restart without samplerate: %d.", ret);
	srd_session_destroy(sess);
	srd_exit();
}
END_TEST

/*
 * Pinned defect: srd_inst_new() with NULL options never calls
 * srd_inst_option_set(), so the decoder's self.options stays the class
 * tuple and uart's decode() fails on its first chunk.
 */
START_TEST(test_session_null_options_terminate)
{
	struct srd_session *sess;
	uint8_t idle[8];
	int ret, outputs = 0;

	memset(idle, 0xff, sizeof(idle));
	sess = uart_session(&outputs, TRUE);
	ret = srd_session_send(sess, 0, 8, idle, 8, 1);
	fail_unless(ret == SRD_ERR_TERM_REQ, "NULL options decoded: %d.", ret);
	srd_session_destroy(sess);
	srd_exit();
}
END_TEST

Suite *suite_session(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("session");

	tc = tcase_create("new_destroy");
	tcase_add_checked_fixture(tc, srdtest_setup, srdtest_teardown);
	tcase_add_test(tc, test_session_new);
	tcase_add_test(tc, test_session_new_bogus);
	tcase_add_test(tc, test_session_new_multiple);
	tcase_add_test(tc, test_session_destroy);
	tcase_add_test(tc, test_session_destroy_bogus);
	suite_add_tcase(s, tc);

	tc = tcase_create("config");
	tcase_add_checked_fixture(tc, srdtest_setup, srdtest_teardown);
	tcase_add_test(tc, test_session_metadata_set);
	tcase_add_test(tc, test_session_metadata_set_bogus);
	suite_add_tcase(s, tc);

	tc = tcase_create("reset");
	tcase_add_test(tc, test_session_reset_nodata);
	tcase_add_test(tc, test_session_reset_after_data);
	suite_add_tcase(s, tc);

	tc = tcase_create("send");
	tcase_add_checked_fixture(tc, srdtest_setup, srdtest_teardown);
	tcase_add_test(tc, test_session_send_bogus);
	tcase_add_test(tc, test_session_null_options_terminate);
	suite_add_tcase(s, tc);

	return s;
}
