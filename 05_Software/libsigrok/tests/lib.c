/*
 * This file is part of the libsigrok project.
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

/* MAP_ANONYMOUS, for srtest_guarded_alloc(). */
#define _DEFAULT_SOURCE

#include <config.h>
#include <stdio.h>
#include <string.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <check.h>
#ifdef HAVE_SYS_MMAN_H
#include <sys/mman.h>
#include <unistd.h>
#endif
#include <libsigrok/libsigrok.h>
#include "lib.h"

struct sr_context *srtest_ctx;

void srtest_setup(void)
{
	int ret;

	ret = sr_init(&srtest_ctx);
	ck_assert_msg(ret == SR_OK, "sr_init() failed: %d.", ret);
}

void srtest_teardown(void)
{
	int ret;

	ret = sr_exit(srtest_ctx);
	ck_assert_msg(ret == SR_OK, "sr_exit() failed: %d.", ret);
}

/* Get a libsigrok driver by name. */
struct sr_dev_driver *srtest_driver_get(const char *drivername)
{
	struct sr_dev_driver **drivers, *driver = NULL;
	int i;

	drivers = sr_driver_list(srtest_ctx);
	ck_assert_msg(drivers != NULL, "No drivers found.");

	for (i = 0; drivers[i]; i++) {
		if (strcmp(drivers[i]->name, drivername))
			continue;
		driver = drivers[i];
	}
	ck_assert_msg(driver != NULL, "Driver '%s' not found.", drivername);

	return driver;
}

/* Initialize a libsigrok driver. */
void srtest_driver_init(struct sr_context *sr_ctx, struct sr_dev_driver *driver)
{
	int ret;

	ret = sr_driver_init(sr_ctx, driver);
	ck_assert_msg(ret == SR_OK, "Failed to init '%s' driver: %d.",
		      driver->name, ret);
}

/* Initialize all libsigrok drivers. */
void srtest_driver_init_all(struct sr_context *sr_ctx)
{
	struct sr_dev_driver **drivers, *driver;
	int i, ret;

	drivers = sr_driver_list(srtest_ctx);
	ck_assert_msg(drivers != NULL, "No drivers found.");

	for (i = 0; drivers[i]; i++) {
		driver = drivers[i];
		ret = sr_driver_init(sr_ctx, driver);
		ck_assert_msg(ret == SR_OK, "Failed to init '%s' driver: %d.",
			      driver->name, ret);
	}
}

/* Set the samplerate for the respective driver to the specified value. */
void srtest_set_samplerate(struct sr_dev_driver *driver, uint64_t samplerate)
{
	int ret;
	struct sr_dev_inst *sdi;
	GVariant *gvar;

	sdi = g_slist_nth_data(driver->context, 0);

	gvar = g_variant_new_uint64(samplerate);
	ret = driver->config_set(SR_CONF_SAMPLERATE, gvar, sdi, NULL);
	g_variant_unref(gvar);

	ck_assert_msg(ret == SR_OK,
		      "%s: Failed to set SR_CONF_SAMPLERATE: %d.",
		      driver->name, ret);
}

/* Get the respective driver's current samplerate. */
uint64_t srtest_get_samplerate(struct sr_dev_driver *driver)
{
	int ret;
	uint64_t samplerate;
	struct sr_dev_inst *sdi;
	GVariant *gvar;

	sdi = g_slist_nth_data(driver->context, 0);

	ret = driver->config_get(SR_CONF_SAMPLERATE, &gvar, sdi, NULL);
	samplerate = g_variant_get_uint64(gvar);
	g_variant_unref(gvar);

	ck_assert_msg(ret == SR_OK,
		      "%s: Failed to get SR_CONF_SAMPLERATE: %d.",
		      driver->name, ret);

	return samplerate;
}

/* Check whether the respective driver can set/get the correct samplerate. */
void srtest_check_samplerate(struct sr_context *sr_ctx, const char *drivername,
			     uint64_t samplerate)
{
	struct sr_dev_driver *driver;
	uint64_t s;

	driver = srtest_driver_get(drivername);
	srtest_driver_init(sr_ctx, driver);;
	srtest_set_samplerate(driver, samplerate);
	s = srtest_get_samplerate(driver);
	ck_assert_msg(s == samplerate,
		      "%s: Incorrect samplerate: %" PRIu64 ".", drivername, s);
}

GArray *srtest_get_enabled_logic_channels(const struct sr_dev_inst *sdi)
{
	struct sr_channel *ch;
	GArray *channels;
	GSList *l;

	channels = g_array_new(FALSE, FALSE, sizeof(int));
	for (l = sr_dev_inst_channels_get(sdi); l; l = l->next) {
		ch = l->data;
		if (ch->type != SR_CHANNEL_LOGIC)
			continue;
		if (ch->enabled != TRUE)
			continue;
		g_array_append_val(channels, ch->index);
	}

	return channels;
}

/* sr_config_new() is private; frontends build these themselves. */
struct sr_config *srtest_config_new(uint32_t key, GVariant *data)
{
	struct sr_config *src = g_malloc0(sizeof(*src));

	src->key = key;
	src->data = g_variant_ref_sink(data);

	return src;
}

void srtest_config_free(struct sr_config *src)
{
	g_variant_unref(src->data);
	g_free(src);
}

#ifdef HAVE_SYS_MMAN_H
static size_t guarded_span(size_t len, size_t *page)
{
	*page = (size_t)sysconf(_SC_PAGESIZE);

	return (len + *page - 1) / *page * *page;
}
#endif

/*
 * `len` writable bytes that end right at an inaccessible page, so a read or
 * write past them faults at once instead of going unnoticed. Without mmap
 * they come from the heap and the guard is lost.
 */
uint8_t *srtest_guarded_alloc(size_t len)
{
#ifdef HAVE_SYS_MMAN_H
	size_t page, span;
	uint8_t *base;

	span = guarded_span(len, &page);
	base = mmap(NULL, span + page, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	ck_assert(base != MAP_FAILED);
	ck_assert_int_eq(mprotect(base + span, page, PROT_NONE), 0);

	return base + span - len;
#else
	return g_malloc0(len ? len : 1);
#endif
}

void srtest_guarded_free(uint8_t *p, size_t len)
{
#ifdef HAVE_SYS_MMAN_H
	size_t page, span;

	span = guarded_span(len, &page);
	munmap(p + len - span, span + page);
#else
	(void)len;
	g_free(p);
#endif
}
