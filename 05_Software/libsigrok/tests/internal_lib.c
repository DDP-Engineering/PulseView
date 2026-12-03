#include <config.h>
#include <string.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"
#include "internal.h"
#include "lib.h"

struct feedcap feedcap;

static GString *logtext;

void feedcap_reset(void)
{
	int i;

	if (feedcap.types) {
		g_array_free(feedcap.types, TRUE);
		g_array_free(feedcap.seqs, TRUE);
		g_byte_array_unref(feedcap.logic);
		for (i = 0; i < 2; i++)
			g_array_free(feedcap.analog[i], TRUE);
	}
	memset(&feedcap, 0, sizeof(feedcap));
	feedcap.types = g_array_new(FALSE, FALSE, sizeof(int));
	feedcap.seqs = g_array_new(FALSE, FALSE, sizeof(int));
	feedcap.logic = g_byte_array_new();
	for (i = 0; i < 2; i++)
		feedcap.analog[i] = g_array_new(FALSE, FALSE, sizeof(float));
	feedcap.trigger_at = -1;
}

static void capture_analog(const struct sr_datafeed_analog *analog)
{
	struct sr_channel *ch;
	float *values;
	uint32_t i;

	ch = analog->meaning->channels->data;
	ck_assert(ch->index >= 0 && ch->index < 2);
	/* An empty packet has nothing to convert (and g_malloc(0) is NULL). */
	if (analog->num_samples) {
		values = g_malloc(analog->num_samples * sizeof(float));
		ck_assert_int_eq(sr_analog_to_float(analog, values), SR_OK);
		for (i = 0; i < analog->num_samples; i++)
			g_array_append_val(feedcap.analog[ch->index],
				values[i]);
		g_free(values);
	}
	feedcap.analog_packets++;
	feedcap.analog_digits = analog->spec->spec_digits;
	feedcap.analog_mq = analog->meaning->mq;
	feedcap.analog_unit = analog->meaning->unit;
}

void feedcap_cb(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	const struct sr_datafeed_logic *logic;
	int type, s;

	(void)sdi;
	(void)cb_data;

	type = packet->type;
	s = usbfake_seq_next();
	g_array_append_val(feedcap.types, type);
	g_array_append_val(feedcap.seqs, s);

	switch (type) {
	case SR_DF_LOGIC:
		logic = packet->payload;
		feedcap.unitsize = logic->unitsize;
		g_byte_array_append(feedcap.logic, logic->data, logic->length);
		feedcap.logic_packets++;
		break;
	case SR_DF_TRIGGER:
		feedcap.trigger_at = feedcap.unitsize
			? feedcap.logic->len / feedcap.unitsize : 0;
		break;
	case SR_DF_ANALOG:
		capture_analog(packet->payload);
		break;
	default:
		break;
	}
}

unsigned feedcap_count(int type)
{
	unsigned i, n = 0;

	for (i = 0; i < feedcap.types->len; i++)
		if (g_array_index(feedcap.types, int, i) == type)
			n++;

	return n;
}

/* Sequence number of the first packet of this type, or -1. */
int feedcap_seq_of(int type)
{
	unsigned i;

	for (i = 0; i < feedcap.types->len; i++)
		if (g_array_index(feedcap.types, int, i) == type)
			return g_array_index(feedcap.seqs, int, i);

	return -1;
}

static int log_cb(void *cb_data, int loglevel, const char *format,
	va_list args)
{
	(void)cb_data;
	(void)loglevel;

	g_string_append_vprintf(logtext, format, args);
	g_string_append_c(logtext, '\n');

	return SR_OK;
}

void logcap_start(int loglevel)
{
	if (!logtext)
		logtext = g_string_new(NULL);
	g_string_truncate(logtext, 0);
	sr_log_loglevel_set(loglevel);
	sr_log_callback_set(log_cb, NULL);
}

gboolean logcap_contains(const char *needle)
{
	return logtext && strstr(logtext->str, needle) != NULL;
}

void logcap_stop(void)
{
	sr_log_callback_set_default();
	sr_log_loglevel_set(SR_LOG_WARN);
}

void srtest_dl16_interleave(const uint8_t *logical, uint8_t *dev)
{
	unsigned i, off;

	for (i = 0; i < 1024; i++) {
		off = (i % 4) * 512 + (i / 4) * 2;
		dev[off] = logical[2 * i];
		dev[off + 1] = logical[2 * i + 1];
	}
}

void srtest_dl16_deinterleave(const uint8_t *dev, uint8_t *logical)
{
	unsigned i, off;

	for (i = 0; i < 1024; i++) {
		off = (i % 4) * 512 + (i / 4) * 2;
		logical[2 * i] = dev[off];
		logical[2 * i + 1] = dev[off + 1];
	}
}

/* One response block: [0x0a][order][len lo][len hi][payload], interleaved. */
void srtest_dl16_block(uint8_t *dev, uint8_t order, const uint8_t *payload,
	size_t len)
{
	uint8_t logical[2048];

	ck_assert(len + 4 <= sizeof(logical));
	memset(logical, 0, sizeof(logical));
	logical[0] = 0x0a;
	logical[1] = order;
	logical[2] = len & 0xff;
	logical[3] = len >> 8;
	memcpy(logical + 4, payload, len);
	srtest_dl16_interleave(logical, dev);
}

/*
 * A USB device instance with `n_analog` enabled analog channels (index 0..)
 * and `n_logic` enabled logic channels D0.., opened on the fake bus 1.5.
 */
struct sr_dev_inst *srtest_usb_sdi_new(void *priv, int n_analog, int n_logic)
{
	struct sr_dev_inst *sdi;
	struct sr_usb_dev_inst *usb;
	char name[8];
	int i;

	sdi = g_malloc0(sizeof(*sdi));
	sdi->status = SR_ST_ACTIVE;
	sdi->inst_type = SR_INST_USB;
	usb = sr_usb_dev_inst_new(1, 5, NULL);
	ck_assert_int_eq(libusb_open(NULL, &usb->devhdl), 0);
	sdi->conn = usb;
	for (i = 0; i < n_analog; i++) {
		g_snprintf(name, sizeof(name), "CH%d", i + 1);
		sr_channel_new(sdi, i, SR_CHANNEL_ANALOG, TRUE, name);
	}
	for (i = 0; i < n_logic; i++) {
		g_snprintf(name, sizeof(name), "D%d", i);
		sr_channel_new(sdi, i, SR_CHANNEL_LOGIC, TRUE, name);
	}
	sdi->priv = priv;

	return sdi;
}

/* A session holding `sdi` whose datafeed lands in `feedcap`. */
struct sr_session *srtest_session_for(struct sr_dev_inst *sdi)
{
	struct sr_session *session;

	ck_assert_int_eq(sr_session_new(srtest_ctx, &session), SR_OK);
	if (sdi)
		sdi->session = session;
	ck_assert_int_eq(sr_session_datafeed_callback_add(session,
		feedcap_cb, NULL), SR_OK);

	return session;
}

void srtest_session_free(struct sr_session *session)
{
	sr_session_destroy(session);
}

/* The n-th bulk OUT transfer went to `ep` and carried exactly `exp`. */
void srtest_assert_bulk(unsigned n, uint8_t ep, const uint8_t *exp,
	size_t len)
{
	const struct usbfake_xfer *x;
	size_t i;

	x = usbfake_bulk_out_get(n);
	ck_assert_msg(x != NULL, "no bulk OUT transfer #%u", n);
	ck_assert_uint_eq(x->request, ep);
	ck_assert_uint_eq(x->data->len, len);
	for (i = 0; i < len; i++)
		ck_assert_msg(x->data->data[i] == exp[i],
			"bulk OUT #%u byte %zu: 0x%02x, expected 0x%02x",
			n, i, x->data->data[i], exp[i]);
}

void srtest_internal_setup(void)
{
	srtest_setup();
	usbfake_reset();
	feedcap_reset();
}

void srtest_internal_teardown(void)
{
	logcap_stop();
	srtest_teardown();
}
