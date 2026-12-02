// Characterizes pv::util value formatting and string splitting that no requirement names yet.

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "pv/util.hpp"
#include "test/test.hpp"

using pv::util::SIPrefix;
using pv::util::determine_value_prefix;
using pv::util::format_value_si;
using pv::util::split_string;
using std::string;
using std::vector;

BOOST_AUTO_TEST_SUITE(UtilValueTest)

BOOST_AUTO_TEST_CASE(value_prefix_keeps_magnitude_at_or_below_999)
{
	BOOST_CHECK(determine_value_prefix(0) == SIPrefix::none);
	BOOST_CHECK(determine_value_prefix(1) == SIPrefix::none);
	BOOST_CHECK(determine_value_prefix(999) == SIPrefix::none);
	BOOST_CHECK(determine_value_prefix(999.5) == SIPrefix::kilo);
	BOOST_CHECK(determine_value_prefix(-2500) == SIPrefix::kilo);
	BOOST_CHECK(determine_value_prefix(0.5) == SIPrefix::milli);
	BOOST_CHECK(determine_value_prefix(2.2e-6) == SIPrefix::micro);
	BOOST_CHECK(determine_value_prefix(1e30) == SIPrefix::yotta);
	BOOST_CHECK(determine_value_prefix(1e-30) == SIPrefix::yocto);
}

BOOST_AUTO_TEST_CASE(automatic_prefix_reduces_precision_by_prefix_order)
{
	const QChar mu = QChar(0x03BC);

	BOOST_CHECK_EQUAL(format_value_si(1234.5, SIPrefix::unspecified, 0, "V"),
		QString("+1 kV"));
	BOOST_CHECK_EQUAL(format_value_si(1234.5, SIPrefix::unspecified, 3, "V"),
		QString("+1 kV"));
	BOOST_CHECK_EQUAL(format_value_si(1234.5, SIPrefix::unspecified, 5, "V"),
		QString("+1.23 kV"));
	BOOST_CHECK_EQUAL(format_value_si(0.00123, SIPrefix::unspecified, 5, "V"),
		QString("+1.23 mV"));
	BOOST_CHECK_EQUAL(format_value_si(2.2e-6, SIPrefix::unspecified, 7, "V"),
		QString("+2.2 ") + mu + "V");
}

BOOST_AUTO_TEST_CASE(fixed_prefix_keeps_precision)
{
	BOOST_CHECK_EQUAL(format_value_si(5, SIPrefix::milli, 0, "V", false),
		QString("5000 mV"));
	BOOST_CHECK_EQUAL(format_value_si(-2.5, SIPrefix::none, 1, "V"),
		QString("-2.5 V"));
	BOOST_CHECK_EQUAL(format_value_si(0.25, SIPrefix::none, 2, "V", true),
		QString("+0.25 V"));
}

BOOST_AUTO_TEST_CASE(zero_carries_no_sign)
{
	BOOST_CHECK_EQUAL(format_value_si(0, SIPrefix::unspecified, 0, "V"),
		QString("0 V"));
	BOOST_CHECK_EQUAL(format_value_si(0, SIPrefix::none, 2, "A"),
		QString("0.00 A"));
}

BOOST_AUTO_TEST_CASE(split_string_keeps_empty_fields)
{
	BOOST_CHECK(split_string("demo:num_logic_channels=16:x", ":") ==
		vector<string>({"demo", "num_logic_channels=16", "x"}));
	BOOST_CHECK(split_string("a::b", ":") == vector<string>({"a", "", "b"}));
	BOOST_CHECK(split_string(":a:", ":") == vector<string>({"", "a", ""}));
	BOOST_CHECK(split_string("", ":") == vector<string>({""}));
	BOOST_CHECK(split_string("a--b--c", "--") == vector<string>({"a", "b", "c"}));
	BOOST_CHECK(split_string("plain", ":") == vector<string>({"plain"}));
	BOOST_CHECK(split_string("a:b", "") == vector<string>({"a:b"}));
}

BOOST_AUTO_TEST_SUITE_END()
