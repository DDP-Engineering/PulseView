// Characterizes REQ-FUNC-fc66a4b4: segment containers pv::data::Logic and pv::data::Analog.

#include <cstdint>
#include <memory>
#include <tuple>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "pv/data/analog.hpp"
#include "pv/data/analogsegment.hpp"
#include "pv/data/logic.hpp"
#include "pv/data/logicsegment.hpp"

using pv::data::Analog;
using pv::data::AnalogSegment;
using pv::data::Logic;
using pv::data::LogicSegment;
using pv::data::Segment;
using std::make_shared;
using std::shared_ptr;
using std::tuple;
using std::vector;

namespace {

shared_ptr<LogicSegment> add_logic(Logic& logic, uint64_t rate, size_t samples)
{
	auto segment = make_shared<LogicSegment>(logic,
		logic.get_segment_count(), 1, rate);
	logic.push_segment(segment);
	if (samples) {
		vector<uint8_t> data(samples, 0x5A);
		segment->append_payload(data.data(), data.size());
	}
	return segment;
}

shared_ptr<AnalogSegment> add_analog(Analog& analog, uint64_t rate, size_t samples)
{
	auto segment = make_shared<AnalogSegment>(analog,
		analog.get_segment_count(), rate);
	analog.push_segment(segment);
	if (samples) {
		vector<float> data(samples, 1.5f);
		segment->append_interleaved_samples(data.data(), data.size(), 1);
	}
	return segment;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(SignalDataContainerTest)

BOOST_AUTO_TEST_CASE(logic_adopts_first_rate_above_one_hertz)
{
	Logic logic(8);
	BOOST_CHECK_EQUAL(logic.num_channels(), 8U);
	BOOST_CHECK_EQUAL(logic.get_samplerate(), 1);

	add_logic(logic, 1, 0);
	BOOST_CHECK_EQUAL(logic.get_samplerate(), 1);
	add_logic(logic, 500000, 0);
	BOOST_CHECK_EQUAL(logic.get_samplerate(), 500000);
	add_logic(logic, 2000000, 0);
	BOOST_CHECK_EQUAL(logic.get_samplerate(), 500000);
}

BOOST_AUTO_TEST_CASE(analog_adopts_first_rate_above_one_hertz)
{
	Analog analog;
	BOOST_CHECK_EQUAL(analog.get_samplerate(), 1);

	add_analog(analog, 0, 0);
	BOOST_CHECK_EQUAL(analog.get_samplerate(), 1);
	add_analog(analog, 250000000, 0);
	BOOST_CHECK_EQUAL(analog.get_samplerate(), 250000000);
	add_analog(analog, 1000, 0);
	BOOST_CHECK_EQUAL(analog.get_samplerate(), 250000000);
}

BOOST_AUTO_TEST_CASE(segments_keep_order_and_report_largest_length)
{
	Logic logic(8);
	auto first = add_logic(logic, 1000, 100);
	auto second = add_logic(logic, 1000, 300);
	auto third = add_logic(logic, 1000, 200);

	BOOST_CHECK_EQUAL(logic.get_segment_count(), 3U);
	BOOST_CHECK_EQUAL(logic.max_sample_count(), 300U);
	const vector< shared_ptr<Segment> > segments = logic.segments();
	BOOST_REQUIRE_EQUAL(segments.size(), 3U);
	BOOST_CHECK(segments[0] == first);
	BOOST_CHECK(segments[1] == second);
	BOOST_CHECK(segments[2] == third);
	BOOST_CHECK_EQUAL(third->segment_id(), 2U);

	Analog analog;
	add_analog(analog, 1000, 40);
	add_analog(analog, 1000, 70);
	BOOST_CHECK_EQUAL(analog.max_sample_count(), 70U);
	BOOST_CHECK_EQUAL(analog.analog_segments().size(), 2U);
}

BOOST_AUTO_TEST_CASE(segment_completion_is_forwarded)
{
	Logic logic(1);
	Analog analog;
	int logic_completed = 0, analog_completed = 0;
	QObject::connect(&logic, &Logic::segment_completed, [&]() { logic_completed++; });
	QObject::connect(&analog, &Analog::segment_completed, [&]() { analog_completed++; });

	add_logic(logic, 1000, 10)->set_complete();
	add_analog(analog, 1000, 10)->set_complete();
	add_analog(analog, 1000, 10)->set_complete();

	BOOST_CHECK_EQUAL(logic_completed, 1);
	BOOST_CHECK_EQUAL(analog_completed, 2);
}

BOOST_AUTO_TEST_CASE(clear_signals_only_when_segments_existed)
{
	Logic logic(1);
	Analog analog;
	int logic_cleared = 0, analog_cleared = 0;
	QObject::connect(&logic, &Logic::samples_cleared, [&]() { logic_cleared++; });
	QObject::connect(&analog, &Analog::samples_cleared, [&]() { analog_cleared++; });

	logic.clear();
	analog.clear();
	BOOST_CHECK_EQUAL(logic_cleared, 0);
	BOOST_CHECK_EQUAL(analog_cleared, 0);

	add_logic(logic, 1000, 5);
	add_analog(analog, 1000, 5);
	logic.clear();
	analog.clear();
	BOOST_CHECK_EQUAL(logic_cleared, 1);
	BOOST_CHECK_EQUAL(analog_cleared, 1);
	BOOST_CHECK_EQUAL(logic.get_segment_count(), 0U);
	BOOST_CHECK_EQUAL(analog.get_segment_count(), 0U);
	BOOST_CHECK_EQUAL(logic.max_sample_count(), 0U);
}

BOOST_AUTO_TEST_CASE(samples_added_reports_one_based_ranges)
{
	Logic logic(1);
	vector< tuple<uint64_t, uint64_t> > ranges;
	QObject::connect(&logic, &Logic::samples_added,
		[&](SharedPtrToSegment, uint64_t start, uint64_t end) {
			ranges.emplace_back(start, end); });

	auto segment = add_logic(logic, 1000, 8);
	uint8_t one = 1;
	segment->append_payload(&one, 1);

	BOOST_REQUIRE_EQUAL(ranges.size(), 2U);
	BOOST_CHECK((ranges[0] == tuple<uint64_t, uint64_t>(1, 9)));
	BOOST_CHECK((ranges[1] == tuple<uint64_t, uint64_t>(9, 9)));
}

BOOST_AUTO_TEST_SUITE_END()
