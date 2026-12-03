// Characterizes REQ-FUNC-3cdd4cc6: min/max envelopes and value range of pv::data::AnalogSegment.

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "pv/data/analog.hpp"
#include "pv/data/analogsegment.hpp"

using pv::data::Analog;
using pv::data::AnalogSegment;
using std::make_shared;
using std::pair;
using std::shared_ptr;
using std::vector;

namespace {

struct Trace
{
	Trace() :
		segment(make_shared<AnalogSegment>(analog, 0, 1000000))
	{
		analog.push_segment(segment);
		QObject::connect(&analog, &Analog::min_max_changed,
			[&](float min, float max) { changes.emplace_back(min, max); });
	}

	void append(const vector<float>& samples)
	{
		segment->append_interleaved_samples(samples.data(), samples.size(), 1);
	}

	Analog analog;
	shared_ptr<AnalogSegment> segment;
	vector< pair<float, float> > changes;
};

vector<float> ramp(size_t count, float offset)
{
	vector<float> samples(count);
	for (size_t i = 0; i < count; i++)
		samples[i] = offset + (float)(i % 1000) * 0.01f;
	return samples;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(AnalogSegmentEnvelopeTest)

BOOST_AUTO_TEST_CASE(interleaved_samples_are_taken_at_stride)
{
	Trace t;
	const float interleaved[] = {1, 100, 2, 200, 3, 300};
	t.segment->append_interleaved_samples(interleaved, 3, 2);

	BOOST_REQUIRE_EQUAL(t.segment->get_sample_count(), 3U);
	float out[3];
	t.segment->get_samples(0, 3, out);
	BOOST_CHECK_EQUAL(out[0], 1);
	BOOST_CHECK_EQUAL(out[1], 2);
	BOOST_CHECK_EQUAL(out[2], 3);
	BOOST_CHECK_EQUAL(t.segment->get_sample(1), 2);
}

BOOST_AUTO_TEST_CASE(range_is_that_of_the_samples)
{
	// PV-019: the range started at 0, so a signal that stays on one side of
	// 0 had 0 in its range.
	Trace t;
	t.append(vector<float>(32, 2.5f));
	BOOST_CHECK((t.segment->get_min_max() == pair<float, float>(2.5f, 2.5f)));
	BOOST_REQUIRE_EQUAL(t.changes.size(), 1U);
	BOOST_CHECK((t.changes[0] == pair<float, float>(2.5f, 2.5f)));

	Trace n;
	n.append(vector<float>(32, -1.5f));
	BOOST_CHECK((n.segment->get_min_max() == pair<float, float>(-1.5f, -1.5f)));

	Trace s;
	s.append({3.0f, 4.0f});
	BOOST_CHECK((s.segment->get_min_max() == pair<float, float>(3, 4)));

	// A meter's overload reading is infinite.
	Trace o;
	const float inf = std::numeric_limits<float>::infinity();
	o.append(vector<float>(32, inf));
	BOOST_CHECK((o.segment->get_min_max() == pair<float, float>(inf, inf)));
}

BOOST_AUTO_TEST_CASE(empty_segment_reports_zero_range)
{
	Trace t;
	BOOST_CHECK((t.segment->get_min_max() == pair<float, float>(0, 0)));
}

BOOST_AUTO_TEST_CASE(short_segment_updates_range_without_notifying)
{
	Trace t;
	t.append({-1.0f, 4.0f, 3.0f});

	BOOST_CHECK((t.segment->get_min_max() == pair<float, float>(-1, 4)));
	BOOST_CHECK(t.changes.empty());
}

BOOST_AUTO_TEST_CASE(range_change_is_notified_once_a_block_is_complete)
{
	Trace t;
	vector<float> samples(16, 1.0f);
	samples[3] = -2.0f;
	samples[9] = 5.0f;
	t.append(samples);

	BOOST_REQUIRE_EQUAL(t.changes.size(), 1U);
	BOOST_CHECK((t.changes[0] == pair<float, float>(-2, 5)));

	t.append(vector<float>(16, 0.5f));
	BOOST_CHECK_EQUAL(t.changes.size(), 1U);
}

BOOST_AUTO_TEST_CASE(incomplete_trailing_block_is_left_out_of_range)
{
	Trace t;
	vector<float> samples(20, 1.0f);
	samples[18] = 100.0f;
	t.append(samples);
	BOOST_CHECK((t.segment->get_min_max() == pair<float, float>(1, 1)));

	t.append(vector<float>(12, 1.0f));
	BOOST_CHECK((t.segment->get_min_max() == pair<float, float>(1, 100)));
	BOOST_CHECK((t.changes.back() == pair<float, float>(1, 100)));
}

BOOST_AUTO_TEST_CASE(envelope_scale_follows_minimum_length)
{
	Trace t;
	const vector<float> samples = ramp(65536, -1.0f);
	t.append(samples);

	const vector< pair<float, unsigned int> > cases = {
		{1, 16}, {16, 16}, {20, 16}, {40, 16}, {255, 16},
		{300, 256}, {4095, 256}, {5000, 4096}, {70000, 65536}};

	for (const auto& c : cases) {
		AnalogSegment::EnvelopeSection s;
		t.segment->get_envelope_section(s, 0, 65536, c.first);
		BOOST_CHECK_EQUAL(s.scale, c.second);
		BOOST_CHECK_EQUAL(s.start, 0U);
		BOOST_CHECK_EQUAL(s.length, 65536U / c.second);
		delete[] s.samples;
	}
}

BOOST_AUTO_TEST_CASE(envelope_holds_block_minimum_and_maximum)
{
	Trace t;
	const vector<float> samples = ramp(8192, -3.0f);
	t.append(samples);

	const vector< pair<float, unsigned int> > cases = {
		{20, 16}, {300, 256}, {5000, 4096}};

	for (const auto& c : cases) {
		const unsigned int scale = c.second;
		AnalogSegment::EnvelopeSection s;
		t.segment->get_envelope_section(s, 100, 8192, c.first);
		BOOST_CHECK_EQUAL(s.scale, scale);
		BOOST_CHECK_EQUAL(s.start, (100U / scale) * scale);
		BOOST_REQUIRE_EQUAL(s.length, 8192U / scale - 100U / scale);

		for (uint64_t k = 0; k < s.length; k++) {
			const auto first = samples.begin() + s.start + k * scale;
			BOOST_CHECK_EQUAL(s.samples[k].min, *std::min_element(first, first + scale));
			BOOST_CHECK_EQUAL(s.samples[k].max, *std::max_element(first, first + scale));
		}
		delete[] s.samples;
	}
}

BOOST_AUTO_TEST_CASE(envelope_grows_across_appends)
{
	Trace t;
	const vector<float> samples = ramp(5000, 0.0f);
	for (size_t pos = 0; pos < samples.size(); pos += 333)
		t.append(vector<float>(samples.begin() + pos,
			samples.begin() + std::min(pos + 333, samples.size())));

	AnalogSegment::EnvelopeSection s;
	t.segment->get_envelope_section(s, 0, 4992, 16);
	BOOST_REQUIRE_EQUAL(s.length, 312U);
	for (uint64_t k = 0; k < s.length; k++) {
		const auto first = samples.begin() + k * 16;
		BOOST_CHECK_EQUAL(s.samples[k].min, *std::min_element(first, first + 16));
		BOOST_CHECK_EQUAL(s.samples[k].max, *std::max_element(first, first + 16));
	}
	delete[] s.samples;
}

BOOST_AUTO_TEST_SUITE_END()
