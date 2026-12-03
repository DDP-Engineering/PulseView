/*
 * REQ-FUNC-f1f1af7c REQ-FUNC-608a1363 REQ-REL-f627c17f REQ-DATA-96fded0e
 * REQ-FUNC-70cc47c7 REQ-REL-3c97d1c1 REQ-DATA-32f418f0 REQ-DATA-69ffa822:
 * private core helpers - the software trigger, software limits, feed
 * queues, USB lookup, serialcomm parsing and SCPI response parsing - on
 * in-process fakes.
 */

#include <config.h>
#include <string.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"
#include "scpi.h"
#ifdef HAVE_HW_HAMEG_HMO
#include "../src/hardware/hameg-hmo/protocol.h"
#endif
#include "internal.h"
#include "lib.h"

static void setup(void)
{
	srtest_internal_setup();
}

static void teardown(void)
{
	srtest_internal_teardown();
}

/* REQ-FUNC-f1f1af7c: pre-trigger samples, one trigger packet, offset. */
START_TEST(test_soft_trigger)
{
	uint8_t edge[] = { 0, 0, 0, 0, 0, 0, 1, 1, 0, 1 };
	uint8_t flat[] = { 0, 0, 0, 0 };
	struct sr_dev_inst *sdi = srtest_usb_sdi_new(NULL, 0, 8);
	struct sr_session *session = srtest_session_for(sdi);
	struct soft_trigger_logic *st;
	struct sr_trigger *trig;
	int pre = 0;

	trig = sr_trigger_new(NULL);
	sr_trigger_match_add(sr_trigger_stage_add(trig),
		g_slist_nth_data(sdi->channels, 0), SR_TRIGGER_RISING, 0);
	st = soft_trigger_logic_new(sdi, trig, 4);
	ck_assert_ptr_nonnull(st);

	ck_assert_int_eq(soft_trigger_logic_check(st, flat, sizeof(flat),
		&pre), -1);
	ck_assert_uint_eq(feedcap.types->len, 0);

	ck_assert_int_eq(soft_trigger_logic_check(st, edge, sizeof(edge),
		&pre), 6);
	ck_assert_int_eq(pre, 4);
	ck_assert_uint_eq(feedcap.logic->len, 4);
	ck_assert_uint_eq(feedcap_count(SR_DF_TRIGGER), 1);
	ck_assert_int_eq(feedcap.trigger_at, 4);
	soft_trigger_logic_free(st);
	sr_trigger_free(trig);
	srtest_session_free(session);
}
END_TEST

/* REQ-FUNC-608a1363: sample, frame and time limits; zero means none. */
START_TEST(test_sw_limits)
{
	struct sr_sw_limits l;

	sr_sw_limits_init(&l);
	sr_sw_limits_acquisition_start(&l);
	sr_sw_limits_update_samples_read(&l, 1000000);
	ck_assert(!sr_sw_limits_check(&l));

	sr_sw_limits_config_set(&l, SR_CONF_LIMIT_SAMPLES,
		g_variant_new_uint64(10));
	sr_sw_limits_acquisition_start(&l);
	sr_sw_limits_update_samples_read(&l, 9);
	ck_assert(!sr_sw_limits_check(&l));
	sr_sw_limits_update_samples_read(&l, 1);
	ck_assert(sr_sw_limits_check(&l));

	sr_sw_limits_init(&l);
	sr_sw_limits_config_set(&l, SR_CONF_LIMIT_FRAMES,
		g_variant_new_uint64(2));
	sr_sw_limits_acquisition_start(&l);
	sr_sw_limits_update_frames_read(&l, 1);
	ck_assert(!sr_sw_limits_check(&l));
	sr_sw_limits_update_frames_read(&l, 1);
	ck_assert(sr_sw_limits_check(&l));

	sr_sw_limits_init(&l);
	sr_sw_limits_config_set(&l, SR_CONF_LIMIT_MSEC, g_variant_new_uint64(1));
	sr_sw_limits_acquisition_start(&l);
	g_usleep(5000);
	ck_assert(sr_sw_limits_check(&l));
}
END_TEST

static unsigned logic_packet_sizes[8];

static void sizes_cb(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data)
{
	const struct sr_datafeed_logic *l = packet->payload;
	unsigned *n = cb_data;

	(void)sdi;
	if (packet->type == SR_DF_LOGIC && *n < 8)
		logic_packet_sizes[(*n)++] = l->length / l->unitsize;
}

/* REQ-REL-f627c17f: a packet at capacity, the rest on flush, then none. */
START_TEST(test_feed_queue)
{
	struct sr_dev_inst *sdi = srtest_usb_sdi_new(NULL, 0, 8);
	struct sr_session *session;
	struct feed_queue_logic *q;
	uint8_t data[10];
	unsigned n = 0;

	sr_session_new(srtest_ctx, &session);
	sdi->session = session;
	sr_session_datafeed_callback_add(session, sizes_cb, &n);
	memset(data, 0x5a, sizeof(data));
	q = feed_queue_logic_alloc(sdi, 4, 1);
	ck_assert_int_eq(feed_queue_logic_submit_many(q, data, 10), SR_OK);
	ck_assert_uint_eq(n, 2);
	ck_assert(logic_packet_sizes[0] == 4 && logic_packet_sizes[1] == 4);
	feed_queue_logic_flush(q);
	ck_assert_uint_eq(n, 3);
	ck_assert_uint_eq(logic_packet_sizes[2], 2);
	feed_queue_logic_flush(q);
	ck_assert_uint_eq(n, 3);
	feed_queue_logic_free(q);
	sr_session_destroy(session);
}
END_TEST

static unsigned found(const char *conn)
{
	GSList *l = sr_usb_find(srtest_ctx->libusb_ctx, conn);
	unsigned n = g_slist_length(l);

	g_slist_free_full(l, (GDestroyNotify)sr_usb_dev_inst_free);

	return n;
}

/* REQ-DATA-96fded0e: "vvvv.pppp" and "bus.addr", range-checked. */
START_TEST(test_usb_find)
{
	GSList *l;
	struct sr_usb_dev_inst *usb;

	usbfake_add_device(1, 5, 0x04b5, 0x3062, 1);
	usbfake_add_device(2, 9, 0x04b5, 0x3062, 2);
	usbfake_add_device(2, 10, 0x1a86, 0xffcc, 3);
	ck_assert_uint_eq(found("04b5.3062"), 2);
	ck_assert_uint_eq(found("2.10"), 1);
	l = sr_usb_find(srtest_ctx->libusb_ctx, "2.10");
	usb = l->data;
	ck_assert(usb->bus == 2 && usb->address == 10);
	g_slist_free_full(l, (GDestroyNotify)sr_usb_dev_inst_free);
	ck_assert_uint_eq(found("1a86.0000"), 0);
	ck_assert_uint_eq(found("256.1"), 0);
	ck_assert_uint_eq(found("1.128"), 0);
	ck_assert_uint_eq(found("0.5"), 0);
	ck_assert_uint_eq(found("usb"), 0);
}
END_TEST

static int params[8], set_calls;

static int fake_set_params(struct sr_serial_dev_inst *serial, int baudrate,
	int bits, int parity, int stopbits, int flowcontrol, int rts, int dtr)
{
	(void)serial;
	params[0] = baudrate;
	params[1] = bits;
	params[2] = parity;
	params[3] = stopbits;
	params[4] = flowcontrol;
	params[5] = rts;
	params[6] = dtr;
	set_calls++;

	return SR_OK;
}

static int paramstr(const char *s)
{
	static struct ser_lib_functions funcs = {
		.set_params = fake_set_params,
	};
	struct sr_serial_dev_inst serial;

	memset(&serial, 0, sizeof(serial));
	serial.lib_funcs = &funcs;

	return serial_set_paramstr(&serial, s);
}

/* REQ-FUNC-70cc47c7 REQ-REL-3c97d1c1: the serialcomm grammar. */
START_TEST(test_serialcomm)
{
	static const char *bad[] = {
		"abc", "0", "9600x", "9600/8n1/rts=2", "9600/8n1/dtr=x",
		"9600/8n1/flow=3", "9600/8n1/rts=", "9600/8n1/rts",
		"9600/8n1/dtr", "9600/8n1/flow",
	};
	unsigned i;

	ck_assert_int_eq(paramstr("9600"), SR_OK);
	ck_assert(params[0] == 9600 && params[1] == 8 && params[3] == 1);
	ck_assert(params[2] == SP_PARITY_NONE && params[4] == 0);
	ck_assert(params[5] == -1 && params[6] == -1);
	ck_assert_int_eq(paramstr("19200/7o2"), SR_OK);
	ck_assert(params[0] == 19200 && params[1] == 7 && params[3] == 2);
	ck_assert_int_eq(params[2], SP_PARITY_ODD);
	ck_assert_int_eq(paramstr("9600/8e1/rts=1/dtr=0/flow=2"), SR_OK);
	ck_assert_int_eq(params[2], SP_PARITY_EVEN);
	ck_assert(params[4] == 2 && params[5] == 1 && params[6] == 0);
	/* Unknown keys are ignored. */
	ck_assert_int_eq(paramstr("9600/8n1/foo=1"), SR_OK);

	set_calls = 0;
	for (i = 0; i < ARRAY_SIZE(bad); i++)
		ck_assert_msg(paramstr(bad[i]) == SR_ERR_ARG, "%s", bad[i]);
	ck_assert_int_eq(set_calls, 0);
}
END_TEST

#ifdef HAVE_LIBSERIALPORT
/*
 * The test program links with --wrap=sp_set_config, so the libserialport
 * backend's final call lands here. The port is never touched; only the
 * configuration libsigrok built is inspected.
 */
enum sp_return __wrap_sp_set_config(struct sp_port *port,
	const struct sp_port_config *config);

static enum sp_parity wrapped_parity;

enum sp_return __wrap_sp_set_config(struct sp_port *port,
	const struct sp_port_config *config)
{
	(void)port;
	ck_assert_int_eq(sp_get_config_parity(config, &wrapped_parity), SP_OK);

	return SP_OK;
}

/* The parity letter reaches libserialport as that parity. */
START_TEST(test_serial_parity_libsp)
{
	static const struct {
		const char *paramstr;
		enum sp_parity parity;
	} cases[] = {
		{ "9600/8n1", SP_PARITY_NONE },
		{ "9600/8e1", SP_PARITY_EVEN },
		{ "2400/7o1", SP_PARITY_ODD },
		{ "19200/7e1", SP_PARITY_EVEN },
	};
	struct sr_serial_dev_inst serial;
	unsigned i;

	memset(&serial, 0, sizeof(serial));
	serial.port = "fake";
	serial.lib_funcs = ser_lib_funcs_libsp;
	/* Only checked for NULL: the wrapped sp_set_config ignores it. */
	serial.sp_data = (struct sp_port *)&serial;
	for (i = 0; i < ARRAY_SIZE(cases); i++) {
		wrapped_parity = SP_PARITY_INVALID;
		ck_assert_int_eq(serial_set_paramstr(&serial, cases[i].paramstr),
			SR_OK);
		ck_assert_msg(wrapped_parity == cases[i].parity, "%s: %d",
			cases[i].paramstr, wrapped_parity);
	}
}
END_TEST
#endif

static int failing_init(struct sr_transform *t, GHashTable *options)
{
	(void)t;
	(void)options;

	return SR_ERR;
}

/* A transform whose init fails is not added to the session. */
START_TEST(test_failed_transform_init)
{
	static const struct sr_transform_module failing = {
		.id = "failing",
		.name = "Failing",
		.desc = "Init always fails",
		.init = failing_init,
	};
	struct sr_session *session;
	struct sr_dev_inst sdi;

	ck_assert_int_eq(sr_session_new(srtest_ctx, &session), SR_OK);
	memset(&sdi, 0, sizeof(sdi));
	sdi.session = session;
	ck_assert_ptr_null(sr_transform_new(&failing, NULL, &sdi));
	ck_assert_ptr_null(session->transforms);
	sr_session_destroy(session);
}
END_TEST

/* A freed transform leaves the session; later packets pass unchanged. */
START_TEST(test_transform_free_unlinks)
{
	const uint8_t bytes[] = { 0x0f };
	struct sr_datafeed_packet packet;
	struct sr_datafeed_logic logic;
	const struct sr_transform *t;
	struct sr_session *session;
	struct sr_dev_inst sdi;

	memset(&sdi, 0, sizeof(sdi));
	session = srtest_session_for(&sdi);
	t = sr_transform_new(sr_transform_find("invert"), NULL, &sdi);
	ck_assert_ptr_nonnull(t);
	ck_assert_uint_eq(g_slist_length(session->transforms), 1);
	ck_assert_int_eq(sr_transform_free(t), SR_OK);
	ck_assert_ptr_null(session->transforms);

	logic.length = sizeof(bytes);
	logic.unitsize = 1;
	logic.data = (void *)bytes;
	packet.type = SR_DF_LOGIC;
	packet.payload = &logic;
	ck_assert_int_eq(sr_session_send(&sdi, &packet), SR_OK);
	ck_assert_uint_eq(feedcap.logic->len, 1);
	ck_assert_uint_eq(feedcap.logic->data[0], 0x0f);
	srtest_session_free(session);
}
END_TEST

/* invert leaves a logic packet shorter than one sample alone. */
START_TEST(test_invert_short_packet)
{
	struct sr_datafeed_packet packet, *out;
	struct sr_datafeed_logic logic;
	const struct sr_transform *t;
	struct sr_session *session;
	struct sr_dev_inst sdi;
	uint8_t *data;

	memset(&sdi, 0, sizeof(sdi));
	session = srtest_session_for(&sdi);
	t = sr_transform_new(sr_transform_find("invert"), NULL, &sdi);
	ck_assert_ptr_nonnull(t);
	data = srtest_guarded_alloc(2);
	data[0] = 0x00;
	data[1] = 0x5a;
	logic.length = 1;
	logic.unitsize = 2;
	logic.data = data + 1;
	packet.type = SR_DF_LOGIC;
	packet.payload = &logic;
	ck_assert_int_eq(t->module->receive(t, &packet, &out), SR_OK);
	ck_assert_ptr_eq(out, &packet);
	ck_assert_uint_eq(data[1], 0x5a);
	/* A whole sample is still inverted. */
	logic.data = data;
	logic.length = 2;
	ck_assert_int_eq(t->module->receive(t, &packet, &out), SR_OK);
	ck_assert(data[0] == 0xff && data[1] == 0xa5);
	srtest_guarded_free(data, 2);
	sr_transform_free(t);
	srtest_session_free(session);
}
END_TEST

/* With no channel enabled there is no next enabled channel. */
START_TEST(test_next_enabled_channel)
{
	struct sr_dev_inst *sdi = srtest_usb_sdi_new(NULL, 0, 3);
	struct sr_channel *ch0, *ch1, *ch2;

	ch0 = g_slist_nth_data(sdi->channels, 0);
	ch1 = g_slist_nth_data(sdi->channels, 1);
	ch2 = g_slist_nth_data(sdi->channels, 2);
	ch0->enabled = FALSE;
	ck_assert_ptr_eq(sr_next_enabled_channel(sdi, NULL), ch1);
	/* Wraps around past the end. */
	ch1->enabled = FALSE;
	ck_assert_ptr_eq(sr_next_enabled_channel(sdi, ch2), ch2);
	ch2->enabled = FALSE;
	ck_assert_ptr_null(sr_next_enabled_channel(sdi, NULL));
	ck_assert_ptr_null(sr_next_enabled_channel(sdi, ch0));
}
END_TEST

/* A SCPI transport that answers every query with the next scripted reply,
 * handed out a few bytes per read to exercise reassembly. */
struct fake_scpi {
	const char *reply;
	size_t off;
	GString *sent;
	const char *fail_prefix;	/* sending a command with it fails */
};

static int fs_send(void *priv, const char *cmd)
{
	struct fake_scpi *f = priv;

	if (f->fail_prefix && g_str_has_prefix(cmd, f->fail_prefix))
		return SR_ERR;
	g_string_append(f->sent, cmd);

	return SR_OK;
}

static int fs_read_begin(void *priv)
{
	((struct fake_scpi *)priv)->off = 0;

	return SR_OK;
}

static int fs_read_data(void *priv, char *buf, int maxlen)
{
	struct fake_scpi *f = priv;
	int n = MIN(maxlen, 3);

	n = MIN((size_t)n, strlen(f->reply) - f->off);
	memcpy(buf, f->reply + f->off, n);
	f->off += n;

	return n;
}

static int fs_read_complete(void *priv)
{
	struct fake_scpi *f = priv;

	return f->off >= strlen(f->reply);
}

static struct sr_scpi_dev_inst *fake_scpi_new(struct fake_scpi *f)
{
	struct sr_scpi_dev_inst *scpi = g_malloc0(sizeof(*scpi));

	scpi->name = "fake";
	scpi->send = fs_send;
	scpi->read_begin = fs_read_begin;
	scpi->read_data = fs_read_data;
	scpi->read_complete = fs_read_complete;
	scpi->read_timeout_us = G_USEC_PER_SEC;
	scpi->priv = f;
	g_mutex_init(&scpi->scpi_mutex);
	f->sent = g_string_new(NULL);

	return scpi;
}

/* REQ-DATA-32f418f0: *IDN? fields, an 'IDN ' marker, three fields. */
START_TEST(test_scpi_idn)
{
	struct fake_scpi f = { 0 };
	struct sr_scpi_dev_inst *scpi = fake_scpi_new(&f);
	struct sr_scpi_hw_info *hw;

	f.reply = "IDN ACME Inc., Model 7 , SN123,  1.2.3 \n";
	ck_assert_int_eq(sr_scpi_get_hw_id(scpi, &hw), SR_OK);
	/* The SCPI layer terminates each command with a line feed. */
	ck_assert_str_eq(f.sent->str, "*IDN?\n");
	ck_assert_str_eq(hw->manufacturer, "ACME Inc.");
	ck_assert_str_eq(hw->model, "Model 7");
	ck_assert_str_eq(hw->serial_number, "SN123");
	ck_assert_str_eq(hw->firmware_version, "1.2.3");
	sr_scpi_hw_info_free(hw);

	f.reply = "ACME,M7,1.0\n";
	ck_assert_int_eq(sr_scpi_get_hw_id(scpi, &hw), SR_OK);
	ck_assert_str_eq(hw->serial_number, "Unknown");
	ck_assert_str_eq(hw->firmware_version, "1.0");
	sr_scpi_hw_info_free(hw);

	f.reply = "ACME,M7\n";
	ck_assert_int_eq(sr_scpi_get_hw_id(scpi, &hw), SR_ERR_DATA);
}
END_TEST

/* REQ-DATA-69ffa822: definite-length blocks, reassembled from fragments. */
START_TEST(test_scpi_block)
{
	struct fake_scpi f = { 0 };
	struct sr_scpi_dev_inst *scpi = fake_scpi_new(&f);
	GByteArray *b = NULL;

	f.reply = "#15hello\n";
	ck_assert_int_eq(sr_scpi_get_block(scpi, "DATA?", &b), SR_OK);
	ck_assert_uint_eq(b->len, 5);
	ck_assert(!memcmp(b->data, "hello", 5));
	g_byte_array_free(b, TRUE);
	b = NULL;
	f.reply = "#212abcdefghijkl";
	ck_assert_int_eq(sr_scpi_get_block(scpi, NULL, &b), SR_OK);
	ck_assert_uint_eq(b->len, 12);
	g_byte_array_free(b, TRUE);
	b = NULL;
	f.reply = "X15hello\n";
	ck_assert_int_eq(sr_scpi_get_block(scpi, NULL, &b), SR_ERR_DATA);
	f.reply = "#0hello\n";
	ck_assert_int_eq(sr_scpi_get_block(scpi, NULL, &b), SR_ERR_NA);
}
END_TEST

/* A zero-length block is an empty result, not a missing one. */
START_TEST(test_scpi_empty_block)
{
	struct fake_scpi f = { 0 };
	struct sr_scpi_dev_inst *scpi = fake_scpi_new(&f);
	GByteArray *b = NULL;

	f.reply = "#10\n";
	ck_assert_int_eq(sr_scpi_get_block(scpi, NULL, &b), SR_OK);
	ck_assert_ptr_nonnull(b);
	ck_assert_uint_eq(b->len, 0);
	g_byte_array_free(b, TRUE);
}
END_TEST

/* Block length digits are digits only: no sign, no blank. */
START_TEST(test_scpi_block_length_digits)
{
	static const char *bad[] = {
		"#2-1abc", "#3-10abcdefghij", "#2+5hello", "#2 5hello",
	};
	struct fake_scpi f = { 0 };
	struct sr_scpi_dev_inst *scpi = fake_scpi_new(&f);
	GByteArray *b;
	unsigned i;

	for (i = 0; i < ARRAY_SIZE(bad); i++) {
		b = NULL;
		f.reply = bad[i];
		ck_assert_msg(sr_scpi_get_block(scpi, NULL, &b) == SR_ERR_DATA,
			"%s", bad[i]);
		ck_assert_ptr_null(b);
		/* The lock is free again for the next exchange. */
		ck_assert(g_mutex_trylock(&scpi->scpi_mutex));
		g_mutex_unlock(&scpi->scpi_mutex);
	}
}
END_TEST

enum { FAKE_CMD_SELECT = 1, FAKE_CMD_SET, FAKE_CMD_GET };

static const struct scpi_command fake_cmds[] = {
	{ FAKE_CMD_SELECT, "SEL %s" },
	{ FAKE_CMD_SET, "SET %d" },
	{ FAKE_CMD_GET, "GET?" },
	ALL_ZERO
};

static void assert_scpi_unlocked(struct sr_scpi_dev_inst *scpi)
{
	ck_assert(g_mutex_trylock(&scpi->scpi_mutex));
	g_mutex_unlock(&scpi->scpi_mutex);
}

/* A failed channel select releases the lock and is retried next time. */
START_TEST(test_scpi_failed_select_unlocks)
{
	struct fake_scpi f = { 0 };
	struct sr_scpi_dev_inst *scpi = fake_scpi_new(&f);
	struct sr_dev_inst sdi;
	GVariant *v = NULL;

	memset(&sdi, 0, sizeof(sdi));
	sdi.conn = scpi;
	f.reply = "7\n";
	f.fail_prefix = "SEL";

	ck_assert_int_ne(sr_scpi_cmd(&sdi, fake_cmds, FAKE_CMD_SELECT, "CH1",
		FAKE_CMD_SET, 5), SR_OK);
	assert_scpi_unlocked(scpi);
	ck_assert_int_ne(sr_scpi_cmd_resp(&sdi, fake_cmds, FAKE_CMD_SELECT,
		"CH2", &v, G_VARIANT_TYPE_INT32, FAKE_CMD_GET), SR_OK);
	assert_scpi_unlocked(scpi);
	ck_assert_ptr_null(v);

	/* The selection that never reached the device is sent again. */
	f.fail_prefix = NULL;
	ck_assert_int_eq(sr_scpi_cmd(&sdi, fake_cmds, FAKE_CMD_SELECT, "CH2",
		FAKE_CMD_SET, 5), SR_OK);
	ck_assert_str_eq(f.sent->str, "SEL CH2\nSET 5\n");
}
END_TEST

#ifdef HAVE_HW_HAMEG_HMO
/* An empty analog block from a Hameg HMO gives an empty packet, no crash. */
START_TEST(test_hmo_empty_block)
{
	struct analog_channel_state analog;
	struct scope_state state;
	struct dev_context devc;
	struct fake_scpi f = { 0 };
	struct sr_session *session;
	struct sr_dev_inst sdi;
	struct sr_channel *ch;

	memset(&analog, 0, sizeof(analog));
	analog.probe_unit = 'V';
	memset(&state, 0, sizeof(state));
	state.analog_channels = &analog;
	memset(&devc, 0, sizeof(devc));
	memset(&sdi, 0, sizeof(sdi));
	ch = sr_channel_new(&sdi, 0, SR_CHANNEL_ANALOG, TRUE, "CH1");
	devc.model_state = &state;
	devc.enabled_channels = g_slist_append(NULL, ch);
	devc.current_channel = devc.enabled_channels;
	devc.frame_limit = 1;
	sdi.priv = &devc;
	sdi.conn = fake_scpi_new(&f);
	session = srtest_session_for(&sdi);
	f.reply = "#10\n";

	ck_assert(hmo_receive_data(-1, G_IO_IN, &sdi));
	ck_assert_uint_eq(feedcap_count(SR_DF_ANALOG), 1);
	ck_assert_uint_eq(feedcap.analog[0]->len, 0);
	ck_assert_uint_eq(feedcap_count(SR_DF_FRAME_END), 1);
	srtest_session_free(session);
	g_slist_free(devc.enabled_channels);
}
END_TEST
#endif

Suite *suite_core_internal(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("core-internal");

	tc = tcase_create("core");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_add_test(tc, test_soft_trigger);
	tcase_add_test(tc, test_sw_limits);
	tcase_add_test(tc, test_feed_queue);
	tcase_add_test(tc, test_usb_find);
	tcase_add_test(tc, test_serialcomm);
	tcase_add_test(tc, test_failed_transform_init);
	tcase_add_test(tc, test_scpi_idn);
	tcase_add_test(tc, test_scpi_block);
	tcase_add_test(tc, test_scpi_empty_block);
	tcase_add_test(tc, test_scpi_block_length_digits);
	tcase_add_test(tc, test_scpi_failed_select_unlocks);
#ifdef HAVE_HW_HAMEG_HMO
	tcase_add_test(tc, test_hmo_empty_block);
#endif
	tcase_add_test(tc, test_transform_free_unlinks);
	tcase_add_test(tc, test_invert_short_packet);
	tcase_add_test(tc, test_next_enabled_channel);
#ifdef HAVE_LIBSERIALPORT
	tcase_add_test(tc, test_serial_parity_libsp);
#endif
	suite_add_tcase(s, tc);

	return s;
}
