/*
 * Test driver: feeds a raw sample file through libsigrokdecode decoder stacks
 * and prints every output on stdout, one line per item, so the Python tests
 * can assert on what the real engine and the real decoders produce.
 *
 *   srd_drive [--path DIR] [--samplerate HZ] [--unitsize N] [--chunk N]
 *             [--loglevel N] [--no-eof] [--initial-pins P,P,...] [--rounds N]
 *             --input FILE -P STACK [-P STACK ...]
 *   srd_drive [--path DIR] --searchpaths
 *   srd_drive [--path DIR] --load ID [--load ID ...]
 *
 * STACK is "dec[:key=value...][,dec[:key=value...]...]", bottom first, as in
 * sigrok-cli. A key naming a channel of the bottom decoder maps that channel
 * to a sample bit; any other key is an option, typed after the option's
 * default. Required channels left unnamed map to bits 0, 1, ... in order.
 * --rounds N decodes the input N times in one session, calling
 * srd_session_terminate_reset() between rounds, as PulseView does on a
 * re-decode.
 *
 * Output lines:
 *   A ss es inst class-id texts...   annotation, texts joined by " | "
 *   P ss es inst proto repr          OUTPUT_PYTHON (repr of the object)
 *   B ss es inst class-id hexbytes   binary
 *   L ss es inst group repeat hex    logic
 *   M ss es inst name value          meta
 *   G level message                  library log
 *   R step rc                        non-OK return code of an API call
 *   S path                           --searchpaths entry, newest first
 *   D id rc count longname           --load result and decoder list length
 */

#include <Python.h>
#include <libsigrokdecode.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die(const char *msg)
{
	fprintf(stderr, "srd_drive: %s\n", msg);
	exit(2);
}

static int log_cb(void *cb_data, int level, const char *format, va_list args)
{
	char *msg;

	(void)cb_data;
	msg = g_strdup_vprintf(format, args);
	g_strdelimit(msg, "\n", ' ');
	printf("G %d %s\n", level, msg);
	fflush(stdout);
	g_free(msg);
	return SRD_OK;
}

static const char *inst_of(const struct srd_proto_data *pd)
{
	return pd->pdo->di->inst_id;
}

static void print_hex(const uint8_t *data, uint64_t size)
{
	uint64_t i;

	for (i = 0; i < size; i++)
		printf("%02x", data[i]);
}

static void out_ann(struct srd_proto_data *pd, void *cb_data)
{
	const struct srd_proto_data_annotation *pda = pd->data;
	char **cls;
	char **t;

	(void)cb_data;
	cls = g_slist_nth_data(pd->pdo->di->decoder->annotations, pda->ann_class);
	printf("A %" PRIu64 " %" PRIu64 " %s %s", pd->start_sample,
		pd->end_sample, inst_of(pd), cls ? cls[0] : "?");
	for (t = pda->ann_text; t && *t; t++) {
		gchar *flat = g_strdup(*t);
		g_strdelimit(flat, "\r\n", ' ');
		printf("%s%s", t == pda->ann_text ? " " : " | ", flat);
		g_free(flat);
	}
	printf("\n");
	fflush(stdout);
}

static void out_python(struct srd_proto_data *pd, void *cb_data)
{
	PyGILState_STATE gstate;
	PyObject *repr;
	const char *text;

	(void)cb_data;
	gstate = PyGILState_Ensure();
	repr = PyObject_Repr(pd->data);
	text = repr ? PyUnicode_AsUTF8(repr) : NULL;
	printf("P %" PRIu64 " %" PRIu64 " %s %s %s\n", pd->start_sample,
		pd->end_sample, inst_of(pd), pd->pdo->proto_id,
		text ? text : "<repr failed>");
	fflush(stdout);
	Py_XDECREF(repr);
	PyErr_Clear();
	PyGILState_Release(gstate);
}

static void out_binary(struct srd_proto_data *pd, void *cb_data)
{
	const struct srd_proto_data_binary *pdb = pd->data;
	char **cls;

	(void)cb_data;
	cls = g_slist_nth_data(pd->pdo->di->decoder->binary, pdb->bin_class);
	printf("B %" PRIu64 " %" PRIu64 " %s %s ", pd->start_sample,
		pd->end_sample, inst_of(pd), cls ? cls[0] : "?");
	print_hex(pdb->data, pdb->size);
	printf("\n");
	fflush(stdout);
}

static void out_logic(struct srd_proto_data *pd, void *cb_data)
{
	const struct srd_proto_data_logic *pdl = pd->data;
	guint nch;

	(void)cb_data;
	nch = g_slist_length(pd->pdo->di->decoder->logic_output_channels);
	printf("L %" PRIu64 " %" PRIu64 " %s %d %" PRIu64 " ", pd->start_sample,
		pd->end_sample, inst_of(pd), pdl->logic_group, pdl->repeat_count);
	print_hex(pdl->data, (nch + 7) / 8);
	printf("\n");
	fflush(stdout);
}

static void out_meta(struct srd_proto_data *pd, void *cb_data)
{
	gchar *value;

	(void)cb_data;
	value = g_variant_print(pd->data, FALSE);
	printf("M %" PRIu64 " %" PRIu64 " %s %s %s\n", pd->start_sample,
		pd->end_sample, inst_of(pd), pd->pdo->meta_name, value);
	fflush(stdout);
	g_free(value);
}

static int report(const char *step, int rc)
{
	if (rc != SRD_OK) {
		printf("R %s %s %d\n", step, srd_strerror_name(rc), rc);
		fflush(stdout);
	}
	return rc;
}

static GVariant *option_value(const struct srd_decoder *dec,
		const char *key, const char *val)
{
	const GSList *l;
	const struct srd_decoder_option *o;

	for (l = dec->options; l; l = l->next) {
		o = l->data;
		if (strcmp(o->id, key) != 0)
			continue;
		if (g_variant_is_of_type(o->def, G_VARIANT_TYPE_INT64))
			return g_variant_new_int64(g_ascii_strtoll(val, NULL, 0));
		if (g_variant_is_of_type(o->def, G_VARIANT_TYPE_DOUBLE))
			return g_variant_new_double(g_ascii_strtod(val, NULL));
		break;
	}
	return g_variant_new_string(val);
}

static gboolean is_channel(const struct srd_decoder *dec, const char *key)
{
	const GSList *lists[2] = { dec->channels, dec->opt_channels };
	const GSList *l;
	int i;

	for (i = 0; i < 2; i++)
		for (l = lists[i]; l; l = l->next)
			if (!strcmp(((struct srd_channel *)l->data)->id, key))
				return TRUE;
	return FALSE;
}

static struct srd_decoder_inst *new_inst(struct srd_session *sess,
		const char *spec, gboolean bottom)
{
	gchar **parts, **kv;
	struct srd_decoder *dec;
	struct srd_decoder_inst *di;
	GHashTable *opts, *chans;
	const GSList *l;
	int i, next_bit;

	parts = g_strsplit(spec, ":", -1);
	if (srd_decoder_load(parts[0]) != SRD_OK
	    || !(dec = srd_decoder_get_by_id(parts[0]))) {
		printf("R load %s\n", parts[0]);
		exit(1);
	}
	opts = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
		(GDestroyNotify)g_variant_unref);
	chans = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
		(GDestroyNotify)g_variant_unref);
	for (i = 1; parts[i]; i++) {
		kv = g_strsplit(parts[i], "=", 2);
		if (!kv[0] || !kv[1])
			die("option without '='");
		if (bottom && is_channel(dec, kv[0]))
			g_hash_table_insert(chans, g_strdup(kv[0]),
				g_variant_ref_sink(g_variant_new_int32(atoi(kv[1]))));
		else
			g_hash_table_insert(opts, g_strdup(kv[0]),
				g_variant_ref_sink(option_value(dec, kv[0], kv[1])));
		g_strfreev(kv);
	}
	if (!(di = srd_inst_new(sess, parts[0], opts))) {
		printf("R inst_new %s\n", parts[0]);
		exit(1);
	}
	if (bottom && (dec->channels || dec->opt_channels)) {
		next_bit = 0;
		for (l = dec->channels; l; l = l->next) {
			const char *id = ((struct srd_channel *)l->data)->id;
			if (!g_hash_table_contains(chans, id))
				g_hash_table_insert(chans, g_strdup(id),
					g_variant_ref_sink(g_variant_new_int32(next_bit)));
			next_bit++;
		}
		if (report("channel_set_all", srd_inst_channel_set_all(di, chans)) != SRD_OK)
			exit(1);
	}
	g_hash_table_destroy(opts);
	g_hash_table_destroy(chans);
	g_strfreev(parts);
	return di;
}

static void print_searchpaths(void)
{
	GSList *paths, *l;

	paths = srd_searchpaths_get();
	for (l = paths; l; l = l->next)
		printf("S %s\n", (char *)l->data);
	g_slist_free_full(paths, g_free);
}

static void set_initial_pins(struct srd_decoder_inst *di, const char *spec)
{
	gchar **vals;
	GArray *pins;
	guint8 v;
	int i;

	vals = g_strsplit(spec, ",", -1);
	pins = g_array_new(FALSE, TRUE, sizeof(guint8));
	for (i = 0; vals[i]; i++) {
		v = (guint8)atoi(vals[i]);
		g_array_append_val(pins, v);
	}
	report("initial_pins", srd_inst_initial_pins_set_all(di, pins));
	g_array_free(pins, TRUE);
	g_strfreev(vals);
}

int main(int argc, char **argv)
{
	const char *path = NULL, *input = NULL, *initial_pins = NULL;
	GPtrArray *stacks, *loads;
	guint64 samplerate = 0, unitsize = 1, chunk = 0, rounds = 1, round, pos, n, total;
	int loglevel = SRD_LOG_WARN, eof = 1, searchpaths = 0, i, j;
	struct srd_session *sess;
	struct srd_decoder_inst *bottom, *prev, *di;
	gchar **layers, *buf;
	gsize len;

	stacks = g_ptr_array_new();
	loads = g_ptr_array_new();
	for (i = 1; i < argc; i++) {
		const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
		if (!strcmp(a, "--no-eof")) { eof = 0; continue; }
		if (!strcmp(a, "--searchpaths")) { searchpaths = 1; continue; }
		if (!v)
			die("missing value");
		i++;
		if (!strcmp(a, "--path")) path = v;
		else if (!strcmp(a, "--input")) input = v;
		else if (!strcmp(a, "--samplerate")) samplerate = g_ascii_strtoull(v, NULL, 0);
		else if (!strcmp(a, "--unitsize")) unitsize = g_ascii_strtoull(v, NULL, 0);
		else if (!strcmp(a, "--chunk")) chunk = g_ascii_strtoull(v, NULL, 0);
		else if (!strcmp(a, "--loglevel")) loglevel = atoi(v);
		else if (!strcmp(a, "--initial-pins")) initial_pins = v;
		else if (!strcmp(a, "--rounds")) rounds = g_ascii_strtoull(v, NULL, 0);
		else if (!strcmp(a, "-P")) g_ptr_array_add(stacks, (gpointer)v);
		else if (!strcmp(a, "--load")) g_ptr_array_add(loads, (gpointer)v);
		else die("unknown argument");
	}

	setvbuf(stdout, NULL, _IOLBF, 0);
	srd_log_callback_set(log_cb, NULL);
	srd_log_loglevel_set(loglevel);
	if (report("init", srd_init(path)) != SRD_OK)
		return 1;
	if (searchpaths)
		print_searchpaths();
	for (i = 0; i < (int)loads->len; i++) {
		const char *id = g_ptr_array_index(loads, i);
		const struct srd_decoder *dec;
		int rc = srd_decoder_load(id);

		dec = srd_decoder_get_by_id(id);
		printf("D %s %s %u %s\n", id, srd_strerror_name(rc),
			g_slist_length((GSList *)srd_decoder_list()),
			dec ? dec->longname : "-");
	}
	if (!stacks->len) {
		srd_exit();
		return 0;
	}
	if (!input)
		die("--input is required with -P");
	if (!g_file_get_contents(input, &buf, &len, NULL))
		die("cannot read --input");

	srd_session_new(&sess);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_ANN, out_ann, NULL);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_PYTHON, out_python, NULL);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_BINARY, out_binary, NULL);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_LOGIC, out_logic, NULL);
	srd_pd_output_callback_add(sess, SRD_OUTPUT_META, out_meta, NULL);
	for (i = 0; i < (int)stacks->len; i++) {
		layers = g_strsplit(g_ptr_array_index(stacks, i), ",", -1);
		bottom = prev = NULL;
		for (j = 0; layers[j]; j++) {
			di = new_inst(sess, layers[j], j == 0);
			if (!bottom)
				bottom = di;
			else if (report("stack", srd_inst_stack(sess, prev, di)) != SRD_OK)
				return 1;
			prev = di;
		}
		if (initial_pins)
			set_initial_pins(bottom, initial_pins);
		g_strfreev(layers);
	}
	total = len / unitsize;
	if (!chunk)
		chunk = total ? total : 1;
	for (round = 0; round < rounds; round++) {
		if (round && report("terminate_reset",
				srd_session_terminate_reset(sess)) != SRD_OK)
			break;
		if (samplerate)
			report("metadata", srd_session_metadata_set(sess, SRD_CONF_SAMPLERATE,
				g_variant_new_uint64(samplerate)));
		if (report("start", srd_session_start(sess)) != SRD_OK)
			return 1;
		for (pos = 0; pos < total; pos += n) {
			n = MIN(chunk, total - pos);
			if (report("send", srd_session_send(sess, pos, pos + n,
					(const uint8_t *)buf + pos * unitsize,
					n * unitsize, unitsize)) != SRD_OK)
				break;
		}
		if (eof)
			report("send_eof", srd_session_send_eof(sess));
	}
	report("destroy", srd_session_destroy(sess));
	report("exit", srd_exit());
	g_free(buf);
	return 0;
}
