/*
 * REQ-DATA-9de0f439: multimeter chip parsers on device bytes that are well
 * framed but carry values outside what the parser can represent.
 */

#include <config.h>
#include <string.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"
#include "internal.h"
#include "lib.h"

static struct sr_datafeed_analog analog;
static struct sr_analog_encoding encoding;
static struct sr_analog_meaning meaning;
static struct sr_analog_spec spec;

static void setup(void)
{
	srtest_internal_setup();
	sr_analog_init(&analog, &encoding, &meaning, &spec, 0);
}

static void teardown(void)
{
	srtest_internal_teardown();
}

#ifdef HAVE_SERIAL_COMM
/*
 * Brymen BM85x: DLE STX, command 0, payload length, a four byte flag field
 * and the value text, the payload's XOR, DLE ETX. A payload shorter than
 * the flag field is refused instead of being copied as a huge text.
 */
START_TEST(test_bm85x_short_payload)
{
	static const uint8_t reading[] = {
		0x10, 0x02, 0x00, 0x0f, 0x07, 0x00, 0x00, 0x00,
		' ', '0', '.', '0', '0', '3', '2', ' ', 'E', '+', '0',
		0x46, 0x10, 0x03,
	};
	static const uint8_t two[] = {
		0x10, 0x02, 0x00, 0x02, 0x07, 0x00, 0x07, 0x10, 0x03,
	};
	static const uint8_t empty[] = { 0x10, 0x02, 0x00, 0x00, 0x00, 0x10,
		0x03 };
	double val = 0;

	ck_assert_int_eq(brymen_bm85x_parse(NULL, reading, sizeof(reading),
		&val, &analog, NULL), SR_OK);
	ck_assert(val > 0.00319 && val < 0.00321);
	ck_assert_int_eq(brymen_bm85x_parse(NULL, two, sizeof(two), &val,
		&analog, NULL), SR_ERR_DATA);
	ck_assert_int_eq(brymen_bm85x_parse(NULL, empty, sizeof(empty), &val,
		&analog, NULL), SR_ERR_DATA);
}
END_TEST
#endif

/*
 * ES519xx, 19200 baud, 14 bytes: range, five digits, function, status,
 * four option bytes, CR LF. Option 4 bit 2 is VBAR, which has only two
 * current ranges.
 */
static void es519xx_vbar_packet(uint8_t *buf, uint8_t range, uint8_t func)
{
	static const uint8_t tmpl[14] = {
		'0', '0', '1', '2', '3', '4', 0x3d, 0x30,
		0x30, 0x30, 0x32, 0x34, '\r', '\n',
	};

	memcpy(buf, tmpl, sizeof(tmpl));
	buf[0] = range;
	buf[6] = func;
}

START_TEST(test_es519xx_vbar_range)
{
	struct es519xx_info info;
	uint8_t buf[14];
	float val;

	/* uA (0x3d) and mA (0x3f) with VBAR: range 0 and 1 only. */
	es519xx_vbar_packet(buf, '0', 0x3d);
	ck_assert_int_eq(sr_es519xx_19200_14b_parse(buf, &val, &analog, &info),
		SR_OK);
	es519xx_vbar_packet(buf, '1', 0x3f);
	ck_assert_int_eq(sr_es519xx_19200_14b_parse(buf, &val, &analog, &info),
		SR_OK);
	es519xx_vbar_packet(buf, '2', 0x3d);
	ck_assert_int_eq(sr_es519xx_19200_14b_parse(buf, &val, &analog, &info),
		SR_ERR);
	es519xx_vbar_packet(buf, '7', 0x3f);
	ck_assert_int_eq(sr_es519xx_19200_14b_parse(buf, &val, &analog, &info),
		SR_ERR);
}
END_TEST

Suite *suite_meter_parsers(void)
{
	Suite *s;
	TCase *tc;

	s = suite_create("meter-parsers");

	tc = tcase_create("parsers");
	tcase_add_checked_fixture(tc, setup, teardown);
#ifdef HAVE_SERIAL_COMM
	tcase_add_test(tc, test_bm85x_short_payload);
#endif
	tcase_add_test(tc, test_es519xx_vbar_range);
	suite_add_tcase(s, tc);

	return s;
}
