/*
 * REQ-DATA-ffc1f4da REQ-DATA-80248aac REQ-DATA-9185ade7 REQ-DATA-f4058ab0
 * REQ-DATA-859af521 REQ-DATA-d6927c58 REQ-REL-c911ce3e REQ-REL-fda7842c
 * REQ-FUNC-9bc4ad87: input modules turn bytes into a framed datafeed.
 */

#include <config.h>
#include <string.h>
#include <check.h>
#include <libsigrok/libsigrok.h>
#include "lib.h"

static GArray *types;
static GByteArray *logic;
static unsigned unitsize;
static GArray *analog;
static uint64_t samplerate;

static void reset(void)
{
	if (types) {
		g_array_free(types, TRUE);
		g_byte_array_unref(logic);
		g_array_free(analog, TRUE);
	}
	types = g_array_new(FALSE, FALSE, sizeof(int));
	logic = g_byte_array_new();
	analog = g_array_new(FALSE, FALSE, sizeof(float));
	unitsize = 0;
	samplerate = 0;
}

static void setup(void)
{
	srtest_setup();
	reset();
}

static void record(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	const struct sr_datafeed_logic *l;
	const struct sr_datafeed_analog *a;
	const struct sr_datafeed_meta *m;
	struct sr_config *src;
	GSList *s;
	float *f;
	int n, type = packet->type;


	(void)sdi;
	(void)cb_data;
	g_array_append_val(types, type);
	switch (type) {
	case SR_DF_LOGIC:
		l = packet->payload;
		unitsize = l->unitsize;
		g_byte_array_append(logic, l->data, l->length);
		break;
	case SR_DF_ANALOG:
		a = packet->payload;
		n = a->num_samples * g_slist_length(a->meaning->channels);
		f = g_malloc(n * sizeof(float));
		ck_assert_int_eq(sr_analog_to_float(a, f), SR_OK);
		g_array_append_vals(analog, f, n);
		g_free(f);
		break;
	case SR_DF_META:
		m = packet->payload;
		for (s = m->config; s; s = s->next) {
			src = s->data;
			if (src->key == SR_CONF_SAMPLERATE)
				samplerate = g_variant_get_uint64(src->data);
		}
		break;
	}
}

static int type_at(unsigned i)
{
	return g_array_index(types, int, i);
}

/* REQ-REL-c911ce3e: header first, end last and exactly once. */
static void assert_framed(void)
{
	unsigned i;

	ck_assert_uint_ge(types->len, 2);
	ck_assert_int_eq(type_at(0), SR_DF_HEADER);
	ck_assert_int_eq(type_at(types->len - 1), SR_DF_END);
	for (i = 1; i < types->len - 1; i++)
		ck_assert(type_at(i) != SR_DF_END && type_at(i) != SR_DF_HEADER);
}

static GHashTable *opts_new(void)
{
	return g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
		(GDestroyNotify)g_variant_unref);
}

static void opt(GHashTable *o, const char *key, GVariant *v)
{
	g_hash_table_insert(o, g_strdup(key), g_variant_ref_sink(v));
}

/*
 * Feed `len` bytes in one chunk, then end. Modules that create their device
 * up front get the session first; the others once the chunk made them
 * ready, as frontends do. Returns sr_input_end()'s result.
 */
static int feed(struct sr_input *in, const char *data, size_t len,
	struct sr_dev_inst **out_sdi)
{
	struct sr_session *session;
	struct sr_dev_inst *sdi;
	GString *buf;
	int ret;

	ck_assert_ptr_nonnull(in);
	sr_session_new(srtest_ctx, &session);
	sr_session_datafeed_callback_add(session, record, NULL);
	sdi = sr_input_dev_inst_get(in);
	if (sdi)
		sr_session_dev_add(session, sdi);
	buf = g_string_new_len(data, len);
	ck_assert_int_eq(sr_input_send(in, buf), SR_OK);
	g_string_free(buf, TRUE);
	if (!sdi) {
		sdi = sr_input_dev_inst_get(in);
		ck_assert_ptr_nonnull(sdi);
		sr_session_dev_add(session, sdi);
	}
	ret = sr_input_end(in);
	if (out_sdi)
		*out_sdi = sdi;
	sr_session_destroy(session);

	return ret;
}

static struct sr_input *input(const char *id, GHashTable *o)
{
	struct sr_input *in = sr_input_new(sr_input_find(id), o);

	if (o)
		g_hash_table_destroy(o);

	return in;
}

static float analog_at(unsigned i)
{
	return g_array_index(analog, float, i);
}

/* REQ-DATA-ffc1f4da: N logic channels named 0..N-1, (N+7)/8 bytes per
 * sample, bytes forwarded as they are, samplerate meta after the header. */
START_TEST(test_binary)
{
	GHashTable *o = opts_new();
	struct sr_dev_inst *sdi;
	struct sr_channel *ch;

	opt(o, "numchannels", g_variant_new_int32(12));
	opt(o, "samplerate", g_variant_new_uint64(1000));
	ck_assert_int_eq(feed(input("binary", o), "ABCD", 4, &sdi), SR_OK);
	assert_framed();
	ck_assert_int_eq(type_at(1), SR_DF_META);
	ck_assert_uint_eq(samplerate, 1000);
	ck_assert_uint_eq(unitsize, 2);
	ck_assert(logic->len == 4 && !memcmp(logic->data, "ABCD", 4));
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channels_get(sdi)), 12);
	ch = g_slist_nth_data(sr_dev_inst_channels_get(sdi), 11);
	ck_assert_str_eq(ch->name, "11");
	ck_assert(ch->type == SR_CHANNEL_LOGIC && ch->enabled);
}
END_TEST

/* REQ-REL-fda7842c: mistyped and undeclared options are refused. */
START_TEST(test_input_options)
{
	GHashTable *o = opts_new();

	opt(o, "samplerate", g_variant_new_int32(1000));
	ck_assert_ptr_null(input("binary", o));
	o = opts_new();
	opt(o, "bogus", g_variant_new_uint64(1));
	ck_assert_ptr_null(input("binary", o));
	o = opts_new();
	opt(o, "format", g_variant_new_string("S12"));
	ck_assert_ptr_null(input("raw_analog", o));
}
END_TEST

/* REQ-DATA-80248aac: hex, single-bit and analog columns. */
START_TEST(test_csv_columns)
{
	static const char text[] = "a5,1,1.5\n3c,0,-2.25\n";
	GHashTable *o = opts_new();

	opt(o, "column_formats", g_variant_new_string("x8,l,a"));
	opt(o, "header", g_variant_new_boolean(FALSE));
	ck_assert_int_eq(feed(input("csv", o), text, strlen(text), NULL),
		SR_OK);
	assert_framed();
	ck_assert_uint_eq(unitsize, 2);
	ck_assert_uint_eq(logic->len, 4);
	ck_assert_uint_eq(logic->data[0] | (logic->data[1] << 8), 0x1a5);
	ck_assert_uint_eq(logic->data[2] | (logic->data[3] << 8), 0x03c);
	ck_assert_uint_eq(analog->len, 2);
	ck_assert(analog_at(0) == 1.5f && analog_at(1) == -2.25f);
}
END_TEST

START_TEST(test_csv_short_line)
{
	static const char text[] = "a5,1,1.5\n3c,0\n";
	GHashTable *o = opts_new();

	opt(o, "column_formats", g_variant_new_string("x8,l,a"));
	opt(o, "header", g_variant_new_boolean(FALSE));
	ck_assert_int_ne(feed(input("csv", o), text, strlen(text), NULL),
		SR_OK);
}
END_TEST

/* REQ-DATA-9185ade7: the rate follows the first timestamp difference. */
START_TEST(test_csv_timestamps)
{
	static const char text[] = "0,1\n0.001,2\n0.002,3\n";
	GHashTable *o = opts_new();

	opt(o, "column_formats", g_variant_new_string("t,a"));
	opt(o, "header", g_variant_new_boolean(FALSE));
	ck_assert_int_eq(feed(input("csv", o), text, strlen(text), NULL),
		SR_OK);
	ck_assert_uint_eq(samplerate, 1000);
	ck_assert_uint_eq(analog->len, 3);
}
END_TEST

/* REQ-DATA-f4058ab0: whole frames only; a partial frame waits. */
START_TEST(test_raw_analog)
{
	static const uint8_t frames[] = {
		100, 0, 0x38, 0xff, 0x00, 0x80, 0xff, 0x7f,
	};
	struct sr_session *session;
	struct sr_input *in;
	GHashTable *o = opts_new();
	GString *buf;

	opt(o, "numchannels", g_variant_new_int32(2));
	opt(o, "samplerate", g_variant_new_uint64(100));
	opt(o, "format", g_variant_new_string("S16_LE (-32768..32767)"));
	in = input("raw_analog", o);
	ck_assert_ptr_nonnull(in);
	sr_session_new(srtest_ctx, &session);
	sr_session_datafeed_callback_add(session, record, NULL);
	/* No device until the first chunk; that chunk is only held. */
	ck_assert_ptr_null(sr_input_dev_inst_get(in));
	buf = g_string_new_len((const char *)frames, 2);
	sr_input_send(in, buf);
	sr_session_dev_add(session, sr_input_dev_inst_get(in));
	ck_assert_uint_eq(types->len, 0);
	/* Six bytes in: one whole frame out, half a frame held back. */
	g_string_assign(buf, "");
	g_string_append_len(buf, (const char *)frames + 2, 4);
	sr_input_send(in, buf);
	ck_assert_uint_eq(analog->len, 2);
	g_string_assign(buf, "");
	g_string_append_len(buf, (const char *)frames + 6, 2);
	sr_input_send(in, buf);
	ck_assert_uint_eq(analog->len, 4);
	sr_input_end(in);
	assert_framed();
	ck_assert_uint_eq(analog->len, 4);
	ck_assert(analog_at(0) == 100.0f && analog_at(1) == -200.0f);
	ck_assert(analog_at(2) == -32768.0f && analog_at(3) == 32767.0f);
	g_string_free(buf, TRUE);
	sr_input_free(in);
	sr_session_destroy(session);
}
END_TEST

/* A second raw_analog instance still gets the module defaults (one S8
 * channel) after the first instance was freed. */
START_TEST(test_raw_analog_twice)
{
	static const char bytes[] = { 0x40, (char)0xc0 };
	struct sr_input *in;
	int i;

	for (i = 0; i < 2; i++) {
		reset();
		in = input("raw_analog", NULL);
		ck_assert_int_eq(feed(in, bytes, sizeof(bytes), NULL), SR_OK);
		ck_assert_uint_eq(analog->len, 2);
		ck_assert(analog_at(0) == 0.5f && analog_at(1) == -0.5f);
		sr_input_free(in);
	}
}
END_TEST

static void le(uint8_t *p, uint32_t v, int bytes)
{
	while (bytes--) {
		*p++ = v & 0xff;
		v >>= 8;
	}
}

static GString *wav_16bit_stereo(void)
{
	static const int16_t s[] = { 16384, -16384, 0, -32768 };
	GString *w = g_string_new(NULL);
	uint8_t h[44];

	memcpy(h, "RIFF", 4);
	le(h + 4, 36 + sizeof(s), 4);
	memcpy(h + 8, "WAVEfmt ", 8);
	le(h + 16, 16, 4);
	le(h + 20, 1, 2);
	le(h + 22, 2, 2);
	le(h + 24, 8000, 4);
	le(h + 28, 8000 * 4, 4);
	le(h + 32, 4, 2);
	le(h + 34, 16, 2);
	memcpy(h + 36, "data", 4);
	le(h + 40, sizeof(s), 4);
	g_string_append_len(w, (const char *)h, sizeof(h));
	g_string_append_len(w, (const char *)s, sizeof(s));

	return w;
}

/* REQ-DATA-859af521: CH1..CHn, the header's rate, PCM scaled to floats. */
START_TEST(test_wav)
{
	GString *w = wav_16bit_stereo();
	struct sr_dev_inst *sdi;

	ck_assert_int_eq(feed(input("wav", NULL), w->str, w->len, &sdi), SR_OK);
	assert_framed();
	ck_assert_uint_eq(samplerate, 8000);
	ck_assert_uint_eq(g_slist_length(sr_dev_inst_channels_get(sdi)), 2);
	ck_assert_str_eq(((struct sr_channel *)
		g_slist_nth_data(sr_dev_inst_channels_get(sdi), 1))->name, "CH2");
	ck_assert_uint_eq(analog->len, 4);
	/* 16-bit PCM is divided by 32767, so -32768 lands just below -1. */
	ck_assert(analog_at(0) == 16384 / (float)32767);
	ck_assert(analog_at(1) == -16384 / (float)32767);
	ck_assert(analog_at(2) == 0.0f);
	ck_assert(analog_at(3) == -32768 / (float)32767);
	g_string_free(w, TRUE);
}
END_TEST

static const char vcd_text[] =
	"$timescale 1 ns $end\n"
	"$scope module top $end\n"
	"$var wire 1 ! a $end\n"
	"$upscope $end\n"
	"$enddefinitions $end\n"
	"#0\n0!\n#10\n1!\n#20\n0!\n#40\n";

/* REQ-DATA-d6927c58: rate from timescale / downsample, held values. */
START_TEST(test_vcd)
{
	GHashTable *o;
	unsigned full;

	ck_assert_int_eq(feed(input("vcd", NULL), vcd_text, strlen(vcd_text),
		NULL), SR_OK);
	assert_framed();
	ck_assert_uint_eq(samplerate, SR_GHZ(1));
	ck_assert_uint_eq(unitsize, 1);
	full = logic->len;
	ck_assert_uint_eq(full, 40);
	ck_assert_uint_eq(logic->data[9], 0);
	ck_assert_uint_eq(logic->data[10], 1);
	ck_assert_uint_eq(logic->data[20], 0);

	reset();
	o = opts_new();
	opt(o, "downsample", g_variant_new_uint64(2));
	feed(input("vcd", o), vcd_text, strlen(vcd_text), NULL);
	ck_assert_uint_eq(samplerate, SR_MHZ(500));
	ck_assert_uint_eq(logic->len, full / 2);
}
END_TEST

START_TEST(test_vcd_backwards)
{
	static const char text[] =
		"$timescale 1 ns $end\n$var wire 1 ! a $end\n"
		"$enddefinitions $end\n#0\n0!\n#10\n1!\n#5\n0!\n#20\n";

	ck_assert_int_eq(feed(input("vcd", NULL), text, strlen(text), NULL),
		SR_ERR_DATA);
}
END_TEST

/* REQ-FUNC-9bc4ad87: detection by content. */
START_TEST(test_autodetect)
{
	const struct sr_input *in;
	GString *buf;
	uint8_t junk[512];
	unsigned i;

	buf = wav_16bit_stereo();
	ck_assert_int_eq(sr_input_scan_buffer(buf, &in), SR_OK);
	ck_assert_str_eq(sr_input_id_get(sr_input_module_get(in)), "wav");
	sr_input_free(in);
	g_string_assign(buf, "$date today $end\n");
	g_string_append(buf, vcd_text);
	ck_assert_int_eq(sr_input_scan_buffer(buf, &in), SR_OK);
	ck_assert_str_eq(sr_input_id_get(sr_input_module_get(in)), "vcd");
	sr_input_free(in);
	for (i = 0; i < sizeof(junk); i++)
		junk[i] = (uint8_t)(i * 37 + 11);
	g_string_assign(buf, "");
	g_string_append_len(buf, (const char *)junk, sizeof(junk));
	in = NULL;
	ck_assert_int_ne(sr_input_scan_buffer(buf, &in), SR_OK);
	ck_assert_ptr_null(in);
	g_string_free(buf, TRUE);
}
END_TEST

Suite *suite_input_formats(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("input-formats");

	tc = tcase_create("formats");
	tcase_add_checked_fixture(tc, setup, srtest_teardown);
	tcase_add_test(tc, test_binary);
	tcase_add_test(tc, test_input_options);
	tcase_add_test(tc, test_csv_columns);
	tcase_add_test(tc, test_csv_short_line);
	tcase_add_test(tc, test_csv_timestamps);
	tcase_add_test(tc, test_raw_analog);
	tcase_add_test(tc, test_raw_analog_twice);
	tcase_add_test(tc, test_wav);
	tcase_add_test(tc, test_vcd);
	tcase_add_test(tc, test_vcd_backwards);
	tcase_add_test(tc, test_autodetect);
	suite_add_tcase(s, tc);

	return s;
}
