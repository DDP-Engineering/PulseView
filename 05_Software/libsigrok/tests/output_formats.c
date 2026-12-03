/*
 * REQ-FUNC-b6e1d313 REQ-FUNC-0c1cd3a6 REQ-DATA-b3867f4a REQ-DATA-bb10358d
 * REQ-DATA-fc97e338 REQ-REL-ecb66af1 REQ-DATA-820ab4f1 REQ-DATA-bf4a993d:
 * output modules turn a datafeed into text and files, and an srzip file
 * loads back into a session.
 */

#include <config.h>
#include <string.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include <check.h>
#include <libsigrok/libsigrok.h>
#include "lib.h"

static struct sr_dev_inst *sdi;
static GString *text;

static void setup(void)
{
	srtest_setup();
	text = g_string_new(NULL);
}

static void teardown(void)
{
	g_string_free(text, TRUE);
	srtest_teardown();
}

static void make_dev(int nlogic, int nanalog)
{
	char name[8];
	int i;

	sdi = sr_dev_inst_user_new("Test", "Output", "1");
	for (i = 0; i < nlogic; i++) {
		g_snprintf(name, sizeof(name), "D%d", i);
		sr_dev_inst_channel_add(sdi, i, SR_CHANNEL_LOGIC, name);
	}
	for (i = 0; i < nanalog; i++) {
		g_snprintf(name, sizeof(name), "A%d", i);
		sr_dev_inst_channel_add(sdi, nlogic + i, SR_CHANNEL_ANALOG, name);
	}
}

static const struct sr_output *output(const char *id, GHashTable *o,
	const char *filename)
{
	const struct sr_output *out;

	out = sr_output_new(sr_output_find((char *)id), o, sdi, filename);
	if (o)
		g_hash_table_destroy(o);

	return out;
}

static GHashTable *one_opt(const char *key, GVariant *v)
{
	GHashTable *o = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
		(GDestroyNotify)g_variant_unref);

	g_hash_table_insert(o, g_strdup(key), g_variant_ref_sink(v));

	return o;
}

static void send(const struct sr_output *o, int type, const void *payload)
{
	struct sr_datafeed_packet p = { .type = type, .payload = payload };
	GString *out = NULL;

	ck_assert_int_eq(sr_output_send(o, &p, &out), SR_OK);
	if (out) {
		g_string_append_len(text, out->str, out->len);
		g_string_free(out, TRUE);
	}
}

static void send_header(const struct sr_output *o)
{
	struct sr_datafeed_header header = { .feed_version = 1 };

	send(o, SR_DF_HEADER, &header);
}

static void send_rate(const struct sr_output *o, uint64_t rate)
{
	struct sr_datafeed_meta meta;
	struct sr_config *src;

	src = srtest_config_new(SR_CONF_SAMPLERATE, g_variant_new_uint64(rate));
	meta.config = g_slist_append(NULL, src);
	send(o, SR_DF_META, &meta);
	g_slist_free_full(meta.config, (GDestroyNotify)srtest_config_free);
}

static void send_logic(const struct sr_output *o, const uint8_t *data,
	uint64_t len, uint16_t unitsize)
{
	struct sr_datafeed_logic l = {
		.length = len, .unitsize = unitsize, .data = (void *)data,
	};

	send(o, SR_DF_LOGIC, &l);
}

/* Sample i: D0 = bit 0 of i, D1 = bit 1 of i. */
static const uint8_t counting[20] = {
	0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3,
};

/* REQ-FUNC-b6e1d313: width-sample lines, trigger marker, end flush. */
START_TEST(test_bits)
{
	const struct sr_output *o;
	const char *body;

	make_dev(2, 0);
	o = output("bits", one_opt("width", g_variant_new_uint32(8)), NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, 1000);
	send_logic(o, counting, 3, 1);
	send(o, SR_DF_TRIGGER, NULL);
	send_logic(o, counting + 3, 17, 1);
	send(o, SR_DF_END, NULL);
	ck_assert_msg(strstr(text->str,
		"Acquisition with 2/2 channels at 1 kHz\n") != NULL, "%s",
		text->str);
	body = strstr(text->str, "D0:");
	ck_assert_ptr_nonnull(body);
	ck_assert_str_eq(body,
		"D0:01010101\nD1:00110011\nT:   ^ 3\n"
		"D0:01010101\nD1:00110011\n"
		"D0:0101\nD1:0011\n");
	sr_output_free(o);
}
END_TEST

/* REQ-REL-ecb66af1: mistyped or undeclared options yield no instance. */
START_TEST(test_output_options)
{
	make_dev(2, 0);
	ck_assert_ptr_null(output("bits",
		one_opt("width", g_variant_new_string("8")), NULL));
	ck_assert_ptr_null(output("bits",
		one_opt("bogus", g_variant_new_uint32(8)), NULL));
}
END_TEST

/* REQ-FUNC-0c1cd3a6: comma, newline, ';' comments, a units label row,
 * no time or trigger column, every sample kept. */
START_TEST(test_csv_defaults)
{
	const struct sr_output *o;
	gchar **lines;
	int i, n, first;

	make_dev(2, 0);
	o = output("csv", NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, 1000);
	send_logic(o, counting, 16, 1);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);

	lines = g_strsplit(text->str, "\n", -1);
	n = g_strv_length(lines);
	ck_assert_msg(lines[0][0] == ';', "%s", text->str);
	for (first = 0; lines[first][0] == ';'; first++)
		;
	ck_assert_msg(!strcmp(lines[first], "logic,logic"), "%s", text->str);
	ck_assert_str_eq(lines[first + 1], "0,0");
	ck_assert_str_eq(lines[first + 2], "1,0");
	ck_assert_str_eq(lines[first + 4], "1,1");
	ck_assert_str_eq(lines[n - 1], "");
	ck_assert_int_eq(n - 2 - first, 16);
	for (i = first; i < n; i++)
		ck_assert(!strstr(lines[i], "Time") && !strstr(lines[i], "T"));
	g_strfreev(lines);
}
END_TEST

/* REQ-DATA-b3867f4a: header lines, then MSB-first hex and a counter. */
START_TEST(test_ols)
{
	static const uint8_t sample[] = { 0x01, 0x80, 0x02, 0x00 };
	const struct sr_output *o;

	make_dev(9, 0);
	o = output("ols", NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, 1000);
	send_logic(o, sample, 4, 2);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);
	ck_assert_msg(strstr(text->str, ";Rate: 1000\n") != NULL, "%s",
		text->str);
	ck_assert(strstr(text->str, ";Channels: ") != NULL);
	ck_assert(strstr(text->str, ";EnabledChannels: -1\n") != NULL);
	ck_assert(strstr(text->str, ";Compressed: true\n") != NULL);
	ck_assert(strstr(text->str, ";CursorEnabled: false\n") != NULL);
	ck_assert_msg(strstr(text->str, "8001@0\n0002@1\n") != NULL, "%s",
		text->str);
}
END_TEST

/* REQ-DATA-bb10358d: 1 MHz gives a 1 us timescale; one var per channel;
 * changes only; the final timestamp is the sample count. */
START_TEST(test_vcd)
{
	const struct sr_output *o;
	const char *p;
	int vars = 0;

	make_dev(2, 0);
	o = output("vcd", NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, SR_MHZ(1));
	send_logic(o, counting, 4, 1);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);
	ck_assert_msg(strstr(text->str, "$timescale 1 us $end") != NULL, "%s",
		text->str);
	for (p = text->str; (p = strstr(p, "$var wire 1 ")); p++)
		vars++;
	ck_assert_int_eq(vars, 2);
	ck_assert_msg(strstr(text->str, "#0") != NULL, "%s", text->str);
	ck_assert_msg(g_str_has_suffix(text->str, "#4\n"), "%s", text->str);
}
END_TEST

static const float wav_values[] = { 0.25f, -1.5f, 3.0f };

/* Export wav_values as one WAV stream into `text`. */
static void wav_export(void)
{
	struct sr_datafeed_analog analog;
	struct sr_analog_encoding enc;
	struct sr_analog_meaning meaning;
	struct sr_analog_spec spec;
	const struct sr_output *o;

	memset(&enc, 0, sizeof(enc));
	enc.unitsize = sizeof(float);
	enc.is_signed = TRUE;
	enc.is_float = TRUE;
	enc.digits = 3;
	enc.is_digits_decimal = TRUE;
	enc.scale = (struct sr_rational){ 1, 1 };
	enc.offset = (struct sr_rational){ 0, 1 };
	memset(&meaning, 0, sizeof(meaning));
	meaning.mq = SR_MQ_VOLTAGE;
	meaning.unit = SR_UNIT_VOLT;
	meaning.channels = sr_dev_inst_channels_get(sdi);
	memset(&spec, 0, sizeof(spec));
	analog.data = (void *)wav_values;
	analog.num_samples = 3;
	analog.encoding = &enc;
	analog.meaning = &meaning;
	analog.spec = &spec;

	o = output("wav", NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, 8000);
	send(o, SR_DF_ANALOG, &analog);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);
}

/* The last len bytes of `text` are wav_values, unscaled. */
static void assert_wav_tail(void)
{
	float tail[3];

	ck_assert_uint_ge(text->len, 44 + sizeof(tail));
	memcpy(tail, text->str + text->len - sizeof(tail), sizeof(tail));
	ck_assert(!memcmp(tail, wav_values, sizeof(tail)));
}

/* REQ-DATA-fc97e338: IEEE float RIFF header, then float32 samples. */
START_TEST(test_wav)
{
	const uint8_t *h;

	make_dev(0, 1);
	wav_export();

	ck_assert_uint_ge(text->len, 44 + sizeof(wav_values));
	h = (const uint8_t *)text->str;
	ck_assert(!memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVEfmt ", 8));
	ck_assert_uint_eq(h[20] | (h[21] << 8), 3);
	ck_assert_uint_eq(h[22] | (h[23] << 8), 1);
	ck_assert_uint_eq(h[24] | (h[25] << 8) | (h[26] << 16), 8000);
	ck_assert_uint_eq(h[34] | (h[35] << 8), 32);
	assert_wav_tail();
}
END_TEST

/* A second WAV export still has its default scale of 1 after the first
 * instance was freed. */
START_TEST(test_wav_twice)
{
	make_dev(0, 1);
	wav_export();
	assert_wav_tail();
	g_string_truncate(text, 0);
	wav_export();
	assert_wav_tail();
}
END_TEST

static const char *short_packet_ids[] = { "bits", "hex", "ols" };

/* A logic packet shorter than one sample yields no samples, and nothing
 * past its bytes is read. Runs once per module in short_packet_ids. */
START_TEST(test_short_logic_packet)
{
	const struct sr_output *o;
	uint8_t *data;

	make_dev(16, 0);
	data = srtest_guarded_alloc(1);
	data[0] = 0xff;
	o = output(short_packet_ids[_i], NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_logic(o, data, 1, 2);
	send_logic(o, data, 0, 2);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);
	srtest_guarded_free(data, 1);
}
END_TEST

/* Without a samplerate VCD counts time in samples: one unit per sample. */
START_TEST(test_vcd_no_samplerate)
{
	const struct sr_output *o;

	make_dev(2, 0);
	o = output("vcd", NULL, NULL);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_logic(o, counting, 4, 1);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);
	ck_assert_msg(strstr(text->str, "$timescale 1 s $end") != NULL, "%s",
		text->str);
	ck_assert_msg(strstr(text->str, "#1") != NULL, "%s", text->str);
	ck_assert_msg(g_str_has_suffix(text->str, "#4\n"), "%s", text->str);
}
END_TEST

static GByteArray *replayed;

static void replay_cb(const struct sr_dev_inst *s,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	const struct sr_datafeed_logic *l;

	(void)s;
	(void)cb_data;
	if (packet->type != SR_DF_LOGIC)
		return;
	l = packet->payload;
	g_byte_array_append(replayed, l->data, l->length);
}

/* REQ-DATA-820ab4f1 REQ-DATA-bf4a993d: write an srzip file, load it back
 * as a session, and replay the same samples. */
START_TEST(test_srzip_roundtrip)
{
	const struct sr_output *o;
	struct sr_session *session;
	struct sr_dev_inst *loaded;
	GSList *devs;
	GVariant *v;
	gchar *path;
	int fd;

	fd = g_file_open_tmp("srtest-srzip-XXXXXX", &path, NULL);
	ck_assert_int_ge(fd, 0);
	close(fd);
	g_unlink(path);

	make_dev(2, 0);
	o = output("srzip", NULL, path);
	ck_assert_ptr_nonnull(o);
	send_header(o);
	send_rate(o, 12345);
	send_logic(o, counting, 20, 1);
	send(o, SR_DF_END, NULL);
	sr_output_free(o);

	ck_assert_int_eq(sr_session_load(srtest_ctx, path, &session), SR_OK);
	ck_assert_int_eq(sr_session_dev_list(session, &devs), SR_OK);
	ck_assert_uint_eq(g_slist_length(devs), 1);
	loaded = devs->data;
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channels_get(loaded)), 2);
	ck_assert_str_eq(((struct sr_channel *)
		g_slist_nth_data(sr_dev_inst_channels_get(loaded), 1))->name, "D1");
	ck_assert_int_eq(sr_config_get(sr_dev_inst_driver_get(loaded), loaded, NULL,
		SR_CONF_SAMPLERATE, &v), SR_OK);
	ck_assert_uint_eq(g_variant_get_uint64(v), 12345);
	g_variant_unref(v);

	replayed = g_byte_array_new();
	sr_session_datafeed_callback_add(session, replay_cb, NULL);
	ck_assert_int_eq(sr_session_start(session), SR_OK);
	ck_assert_int_eq(sr_session_run(session), SR_OK);
	ck_assert_uint_eq(replayed->len, 20);
	ck_assert(!memcmp(replayed->data, counting, 20));
	g_byte_array_unref(replayed);
	g_slist_free(devs);
	sr_session_destroy(session);
	g_unlink(path);
	g_free(path);
}
END_TEST

Suite *suite_output_formats(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("output-formats");

	tc = tcase_create("formats");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_bits);
	tcase_add_test(tc, test_output_options);
	tcase_add_test(tc, test_csv_defaults);
	tcase_add_test(tc, test_ols);
	tcase_add_test(tc, test_vcd);
	tcase_add_test(tc, test_wav);
	tcase_add_test(tc, test_wav_twice);
	tcase_add_loop_test(tc, test_short_logic_packet, 0,
		ARRAY_SIZE(short_packet_ids));
	tcase_add_test(tc, test_vcd_no_samplerate);
	tcase_add_test(tc, test_srzip_roundtrip);
	suite_add_tcase(s, tc);

	return s;
}
