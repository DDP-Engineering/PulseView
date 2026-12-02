/*
 * REQ-FUNC-d05167b7 REQ-FUNC-cd9b6208 REQ-DATA-3f4722c2: the DSO-3062L
 * arming sequence - the order of its commands, and how ranges, couplings,
 * trigger source and calibration land in the relay and enable words.
 */

#include <config.h>
#include <string.h>
#include "../src/hardware/hantek-dso3062l/protocol.h"
#include "internal.h"
#include "lib.h"

#define EP_OUT DSO3062L_EP_OUT

static struct dev_context devc;
static struct sr_dev_inst *sdi;

static void setup(void)
{
	srtest_internal_setup();
	memset(&devc, 0, sizeof(devc));
	devc.samplerate = SR_KHZ(200);
	devc.limit_samples = 10240;
	devc.logic_threshold = 1.4;
	devc.vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.ch2_vdiv_index = DSO3062L_RANGE_DEFAULT;
	devc.trigger_level = 1.0;
	devc.capture_ratio = 50;
	sdi = srtest_usb_sdi_new(&devc, 2, 16);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

static void assert_level_dac(unsigned n, uint16_t v)
{
	uint8_t exp[8] = { 0x16, 0x00, 0x01, 0x00 };

	exp[4] = v & 0xff;
	exp[5] = ((v >> 8) & 0x0f) | 0x10;
	srtest_assert_bulk(n, EP_OUT, exp, sizeof(exp));
}

static unsigned opcode_at(unsigned n)
{
	return usbfake_bulk_out_get(n)->data->data[0];
}

/* REQ-FUNC-d05167b7 REQ-FUNC-cd9b6208: the vendor arming order. */
START_TEST(test_configure_order)
{
	static const uint8_t enable[] = {
		0x12, 0x00, 0x00, 0x00, 0x00, 0xc0, 0x27, 0x00, 0x00, 0x00,
	};
	static const uint8_t dacs[4][8] = {
		{ 0x16, 0, 0, 0, 0x00, 0x12, 0, 0 },
		{ 0x16, 0, 0, 0, 0x00, 0x52, 0, 0 },
		{ 0x16, 0, 0, 0, 0x00, 0x92, 0, 0 },
		{ 0x16, 0, 0, 0, 0x00, 0xd2, 0, 0 },
	};
	unsigned i;

	ck_assert_int_eq(hantek_dso3062l_configure(sdi), SR_OK);
	/* Rate, record length, 16 clears + 2 sets (CH1 and CH2 /10), the
	 * enable word, trigger, threshold, four offsets, trigger level. */
	ck_assert_uint_eq(usbfake_bulk_out_count(), 28);
	ck_assert_uint_eq(opcode_at(0), DSO3062L_CMD_SET_SAMPLERATE);
	ck_assert_uint_eq(opcode_at(1), DSO3062L_CMD_SET_HTRIGGER_LEN);
	for (i = 2; i < 20; i++)
		ck_assert_uint_eq(opcode_at(i), DSO3062L_CMD_WRITE_RELAY);
	ck_assert_uint_eq(usbfake_bulk_out_get(19)->data->data[9], 0x11);
	srtest_assert_bulk(20, EP_OUT, enable, sizeof(enable));
	ck_assert_uint_eq(opcode_at(21), DSO3062L_CMD_SET_TRIGGER);
	ck_assert_uint_eq(opcode_at(22), DSO3062L_CMD_SET_LOGIC_THRESH);
	for (i = 0; i < 4; i++)
		srtest_assert_bulk(23 + i, EP_OUT, dacs[i], 8);
	assert_level_dac(27, 724);

	/* An unchanged relay word is not written again. */
	ck_assert_int_eq(hantek_dso3062l_configure(sdi), SR_OK);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 28 + 10);
}
END_TEST

static uint32_t enable_word_at(unsigned n)
{
	const uint8_t *d = usbfake_bulk_out_get(n)->data->data;

	return d[4] | (d[5] << 8) | (d[6] << 16);
}

/* REQ-FUNC-d05167b7: ranges, couplings and sources in the enable word. */
START_TEST(test_configure_front_end)
{
	struct sr_channel *ch2;
	unsigned last;

	/* CH2 off: single-channel word, CH1 /10 relay only. */
	ch2 = g_slist_nth_data(sdi->channels, 1);
	ch2->enabled = FALSE;
	hantek_dso3062l_configure(sdi);
	ck_assert_uint_eq(usbfake_bulk_out_count(), 27);
	ck_assert_uint_eq(enable_word_at(19), 0x00c000);

	/* 10 mV/div is PGA x5 with no attenuator; GND parks PGA2; HF
	 * reject is bit 12; EXT clears bits 14-15 and sets bit 13. */
	devc.vdiv_index = 0;
	devc.ch2_coupling = DSO3062L_COUPLING_GND;
	devc.trigger_hf_reject = TRUE;
	devc.trigger_source = 2;
	hantek_dso3062l_configure(sdi);
	last = usbfake_bulk_out_count();
	ck_assert_uint_eq(enable_word_at(last - 8),
		0x002000 | 0x1000 | DSO3062L_PGA1_X5 | DSO3062L_PGA2_GND);

	/* CH1 GND: PGA1 disconnect bits and the generic DAC 512. */
	devc.ch1_coupling = DSO3062L_COUPLING_GND;
	hantek_dso3062l_configure(sdi);
	last = usbfake_bulk_out_count();
	ck_assert_uint_eq(enable_word_at(last - 8) & 0xc0, 0xc0);
	ck_assert_uint_eq(usbfake_bulk_out_get(last - 5)->data->data[4], 0x00);
	ck_assert_uint_eq(usbfake_bulk_out_get(last - 5)->data->data[5], 0x12);
}
END_TEST

/* REQ-DATA-3f4722c2: DC offset DAC from the calibration when valid. */
START_TEST(test_configure_calibrated_dac)
{
	unsigned last;

	devc.cal[10] = 500;
	devc.cal[11] = 755;
	devc.cal_valid = TRUE;
	hantek_dso3062l_configure(sdi);
	last = usbfake_bulk_out_count();
	/* CH1 at range 5 gets 628 = 0x274 instead of the table's 512. */
	ck_assert_uint_eq(usbfake_bulk_out_get(last - 5)->data->data[4], 0x74);
	ck_assert_uint_eq(usbfake_bulk_out_get(last - 5)->data->data[5], 0x12);
}
END_TEST

/* REQ-REL-496a6fbf: which depth/rate pairs leave a reachable window. */

Suite *suite_hantek_dso3062l_configure(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("hantek-dso3062l-configure");

	tc = tcase_create("configure");
	tcase_add_checked_fixture(tc, setup, teardown);
	tcase_set_timeout(tc, 30);
	tcase_add_test(tc, test_configure_order);
	tcase_add_test(tc, test_configure_front_end);
	tcase_add_test(tc, test_configure_calibrated_dac);
	suite_add_tcase(s, tc);

	return s;
}
