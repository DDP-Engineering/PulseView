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
#include <libsigrokdecode.h> /* First, to avoid compiler warning. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <check.h>
#include "lib.h"

/*
 * Check various basic init related things.
 *
 *  - Check whether an srd_init() call with path == NULL works.
 *    If it returns != SRD_OK (or segfaults) this test will fail.
 *
 *  - Check whether a subsequent srd_exit() works.
 *    If it returns != SRD_OK (or segfaults) this test will fail.
 */
START_TEST(test_init_exit)
{
	int ret;

	ret = srd_init(NULL);
	fail_unless(ret == SRD_OK, "srd_init() failed: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() failed: %d.", ret);
}
END_TEST

/*
 * Check whether nested srd_init()/srd_exit() calls work/fail correctly.
 * Two consecutive srd_init() calls without any srd_exit() inbetween are
 * not allowed and should fail. However, two consecutive srd_exit() calls
 * are currently allowed, the second one will just be a NOP basically.
 */
START_TEST(test_init_exit_2)
{
	int ret;

	ret = srd_init(NULL);
	fail_unless(ret == SRD_OK, "srd_init() 1 failed: %d.", ret);
	ret = srd_init(NULL);
	fail_unless(ret != SRD_OK, "srd_init() 2 didn't fail: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() 2 failed: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() 1 failed: %d.", ret);
}
END_TEST

/*
 * Check whether three nested srd_init()/srd_exit() calls work/fail correctly.
 */
START_TEST(test_init_exit_3)
{
	int ret;

	ret = srd_init(NULL);
	fail_unless(ret == SRD_OK, "srd_init() 1 failed: %d.", ret);
	ret = srd_init(NULL);
	fail_unless(ret != SRD_OK, "srd_init() 2 didn't fail: %d.", ret);
	ret = srd_init(NULL);
	fail_unless(ret != SRD_OK, "srd_init() 3 didn't fail: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() 3 failed: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() 2 failed: %d.", ret);
	ret = srd_exit();
	fail_unless(ret == SRD_OK, "srd_exit() 1 failed: %d.", ret);
}
END_TEST

static int count_log(void *cb_data, int loglevel, const char *format,
		va_list args)
{
	(void)format;
	(void)args;
	((int *)cb_data)[loglevel]++;
	return SRD_OK;
}

static int count_sum(const int *counts, int from, int to)
{
	int sum = 0;

	for (; from <= to; from++)
		sum += counts[from];
	return sum;
}

/*
 * REQ-FUNC-6294f821: the default level is SRD_LOG_WARN, and the callback
 * only receives messages at or below the current level.
 */
START_TEST(test_log_level_filter)
{
	int counts[SRD_LOG_SPEW + 1];
	srd_log_callback cb;
	void *cb_data;

	fail_unless(srd_log_loglevel_get() == SRD_LOG_WARN,
		"default log level is %d.", srd_log_loglevel_get());
	memset(counts, 0, sizeof(counts));
	srd_log_callback_set(count_log, counts);
	srd_log_callback_get(&cb, &cb_data);
	fail_unless(cb == count_log && cb_data == counts, "callback not stored.");

	srd_log_loglevel_set(SRD_LOG_ERR);
	srd_init(DECODERS_TESTDIR);
	srd_decoder_load("nonexisting");
	fail_unless(counts[SRD_LOG_ERR] > 0, "no error message delivered.");
	fail_unless(count_sum(counts, SRD_LOG_WARN, SRD_LOG_SPEW) == 0,
		"messages above SRD_LOG_ERR delivered.");

	memset(counts, 0, sizeof(counts));
	srd_log_loglevel_set(SRD_LOG_NONE);
	srd_decoder_load("nonexisting");
	fail_unless(count_sum(counts, SRD_LOG_ERR, SRD_LOG_SPEW) == 0,
		"messages delivered at SRD_LOG_NONE.");

	srd_log_loglevel_set(SRD_LOG_SPEW);
	srd_decoder_load("uart");
	fail_unless(counts[SRD_LOG_DBG] > 0, "no debug message at SRD_LOG_SPEW.");
	fail_unless(srd_log_loglevel_set(SRD_LOG_SPEW + 1) == SRD_ERR_ARG,
		"invalid level accepted.");
	srd_exit();
}
END_TEST

/*
 * REQ-FUNC-6294f821: the default callback writes 'srd: '-prefixed lines to
 * stderr.
 */
START_TEST(test_log_default_stderr)
{
	char buf[256];
	FILE *capture;
	int saved, n;

	capture = tmpfile();
	fflush(stderr);
	saved = dup(STDERR_FILENO);
	dup2(fileno(capture), STDERR_FILENO);
	srd_log_callback_set_default();
	srd_log_loglevel_set(SRD_LOG_ERR);
	srd_init(DECODERS_TESTDIR);
	srd_decoder_load("nonexisting");
	srd_exit();
	fflush(stderr);
	dup2(saved, STDERR_FILENO);
	close(saved);
	rewind(capture);
	n = fread(buf, 1, sizeof(buf) - 1, capture);
	buf[n] = '\0';
	fclose(capture);
	fail_unless(n > 5 && strncmp(buf, "srd: ", 5) == 0,
		"stderr output '%s' lacks the 'srd: ' prefix.", buf);
}
END_TEST

/* Every error code, including SRD_ERR_TERM_REQ, has a name and a text. */
START_TEST(test_strerror_term_req)
{
	fail_unless(!strcmp(srd_strerror_name(SRD_ERR_TERM_REQ),
		"SRD_ERR_TERM_REQ"), "no name for SRD_ERR_TERM_REQ.");
	fail_unless(!strcmp(srd_strerror(SRD_ERR_TERM_REQ),
		"termination requested"), "no text for SRD_ERR_TERM_REQ.");
}
END_TEST

Suite *suite_core(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("core");

	tc = tcase_create("init_exit");
	tcase_add_checked_fixture(tc, srdtest_setup, srdtest_teardown);
	tcase_add_test(tc, test_init_exit);
	tcase_add_test(tc, test_init_exit_2);
	tcase_add_test(tc, test_init_exit_3);
	suite_add_tcase(s, tc);

	tc = tcase_create("log");
	tcase_add_test(tc, test_log_level_filter);
	tcase_add_test(tc, test_log_default_stderr);
	tcase_add_test(tc, test_strerror_term_req);
	suite_add_tcase(s, tc);

	return s;
}
