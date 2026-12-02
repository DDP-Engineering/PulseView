// Characterizes REQ-UX-32467934 (label part): Ruler::format_time_with_distance chooses '0', samples, SI seconds or minutes.

#include <boost/test/unit_test.hpp>

#include "pv/util.hpp"
#include "pv/views/trace/ruler.hpp"
#include "test/test.hpp"

using pv::util::SIPrefix;
using pv::util::TimeUnit;
using pv::views::trace::Ruler;
using ts = pv::util::Timestamp;

BOOST_AUTO_TEST_SUITE(RulerFormatTest)

BOOST_AUTO_TEST_CASE(zero_is_plain_zero)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(1), ts(0)), QString("0"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(100), ts(0),
		SIPrefix::milli, TimeUnit::Samples, 3), QString("0"));
}

BOOST_AUTO_TEST_CASE(samples_use_unit_sa)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(10), ts(2000),
		SIPrefix::unspecified, TimeUnit::Samples, 0), QString("+2 ksa"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(10), ts(250),
		SIPrefix::none, TimeUnit::Samples, 0), QString("+250 sa"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(1000), ts(120000),
		SIPrefix::kilo, TimeUnit::Samples, 0, false), QString("120 ksa"));
}

BOOST_AUTO_TEST_CASE(below_60_seconds_uses_si_seconds)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts("0.001"), ts("0.012"),
		SIPrefix::milli, TimeUnit::Time, 3), QString("+12 ms"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts("0.001"), ts("0.0125"),
		SIPrefix::milli, TimeUnit::Time, 4), QString("+12.5 ms"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(1), ts("-59.5"),
		SIPrefix::none, TimeUnit::Time, 1), QString("-59.5 s"));
}

BOOST_AUTO_TEST_CASE(time_unit_none_has_no_unit_text)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts("0.1"), ts("0.5"),
		SIPrefix::none, TimeUnit::None, 1), QString("+0.5 "));
}

BOOST_AUTO_TEST_CASE(sixty_seconds_and_beyond_use_minutes)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(60), ts(3725),
		SIPrefix::none, TimeUnit::Time, 0), QString("+1:02:05"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(1), ts("75.25"),
		SIPrefix::none, TimeUnit::Time, 2), QString("+1:15.25"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(1), ts(-90),
		SIPrefix::none, TimeUnit::Time, 0), QString("-1:30"));
}

BOOST_AUTO_TEST_CASE(wide_tick_distance_forces_minutes_below_60_seconds)
{
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(60), ts(30),
		SIPrefix::none, TimeUnit::Time, 0), QString("+0:30"));
	BOOST_CHECK_EQUAL(Ruler::format_time_with_distance(ts(59), ts(30),
		SIPrefix::none, TimeUnit::Time, 0), QString("+30 s"));
}

BOOST_AUTO_TEST_SUITE_END()
