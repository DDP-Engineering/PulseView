#ifndef LIBSIGROK_TESTS_INTERNAL_H
#define LIBSIGROK_TESTS_INTERNAL_H

#include <stdint.h>
#include <glib.h>
#include <check.h>
#include <libsigrok/libsigrok.h>

/*
 * tests/internal links libsigrok statically, so it can reach SR_PRIV code
 * and replace libusb's device I/O with the fakes in usb_fake.c. No libusb
 * call in this program can reach a real device: opening, control and bulk
 * transfers never leave the process.
 */

struct usbfake_xfer {
	int seq;
	gboolean control;
	uint8_t request_type;	/* control only */
	uint8_t request;	/* control: bRequest; bulk: endpoint */
	uint16_t value;
	uint16_t index;
	GByteArray *data;
};

void usbfake_reset(void);
int usbfake_seq_next(void);
void usbfake_add_device(uint8_t bus, uint8_t addr, uint16_t vid,
	uint16_t pid, uint8_t port);
void usbfake_push_bulk_in(const uint8_t *data, size_t len);
void usbfake_push_bulk_in_error(int err);
void usbfake_push_bulk_in_timed_out(const uint8_t *data, size_t len);
void usbfake_push_control_in(const uint8_t *data, int len);
unsigned usbfake_out_count(void);
const struct usbfake_xfer *usbfake_out_get(unsigned i);
unsigned usbfake_bulk_out_count(void);
const struct usbfake_xfer *usbfake_bulk_out_get(unsigned n);
unsigned usbfake_count_opcode(uint8_t opcode);
size_t usbfake_bulk_in_pending(void);
void srtest_assert_bulk(unsigned n, uint8_t ep, const uint8_t *exp,
	size_t len);

/* Knobs a test may turn; usbfake_reset() restores the defaults. */
extern int usbfake_open_result;
extern int usbfake_claim_result;
extern int usbfake_control_out_result;
extern int usbfake_bulk_out_result;
extern gboolean usbfake_short_write;
extern unsigned usbfake_open_count;
extern unsigned usbfake_close_count;
extern unsigned usbfake_release_count;
extern unsigned usbfake_bulk_in_calls;
/* Bulk IN reads time out until this many bulk OUT transfers were made. */
extern unsigned usbfake_bulk_in_gate;

/* Everything a session callback received, in order. */
struct feedcap {
	GArray *types;		/* int, one per packet */
	GArray *seqs;		/* int, usbfake sequence at arrival */
	GByteArray *logic;
	unsigned logic_packets;
	unsigned unitsize;
	int64_t trigger_at;	/* logic samples before SR_DF_TRIGGER, or -1 */
	GArray *analog[2];	/* float, by analog channel index */
	unsigned analog_packets;
	int analog_digits;
	int analog_mq;
	int analog_unit;
};

extern struct feedcap feedcap;

void feedcap_reset(void);
void feedcap_cb(const struct sr_dev_inst *sdi,
	const struct sr_datafeed_packet *packet, void *cb_data);
unsigned feedcap_count(int type);
int feedcap_seq_of(int type);

void logcap_start(int loglevel);
gboolean logcap_contains(const char *needle);
void logcap_stop(void);

/*
 * The DL16's 2048-byte block: logical 16-bit word i sits at device offset
 * (i % 4) * 512 + (i / 4) * 2. Restated here, independently of the driver.
 */
void srtest_dl16_interleave(const uint8_t *logical, uint8_t *dev);
void srtest_dl16_deinterleave(const uint8_t *dev, uint8_t *logical);
void srtest_dl16_block(uint8_t *dev, uint8_t order, const uint8_t *payload,
	size_t len);

struct sr_dev_inst *srtest_usb_sdi_new(void *priv, int n_analog,
	int n_logic);
struct sr_session *srtest_session_for(struct sr_dev_inst *sdi);
void srtest_session_free(struct sr_session *session);
void srtest_internal_setup(void);
void srtest_internal_teardown(void);

Suite *suite_hantek_dso3062l_proto(void);
Suite *suite_hantek_dso3062l_configure(void);
Suite *suite_hantek_dso3062l_capture(void);
Suite *suite_hantek_dso3062l_api(void);
Suite *suite_hantek_dso3062l_session(void);
Suite *suite_atk_dl16_proto(void);
Suite *suite_atk_dl16_capture(void);
Suite *suite_atk_dl16_api(void);
Suite *suite_core_internal(void);
Suite *suite_meter_parsers(void);

#endif
