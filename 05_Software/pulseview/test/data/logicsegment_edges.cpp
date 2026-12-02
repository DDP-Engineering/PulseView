// Characterizes REQ-FUNC-a9972f25 and REQ-FUNC-1e5be878: logic edge lists and surrounding edges of pv::data::LogicSegment.

#include <cstdint>
#include <memory>
#include <random>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "pv/data/logic.hpp"
#include "pv/data/logicsegment.hpp"

using pv::data::Logic;
using pv::data::LogicSegment;
using std::make_shared;
using std::shared_ptr;
using std::vector;

typedef vector<LogicSegment::EdgePair> Edges;

namespace {

struct Capture
{
	Capture(unsigned int channels, unsigned int unit_size) :
		logic(channels),
		segment(make_shared<LogicSegment>(logic, 0, unit_size, 1000000)),
		unit_size(unit_size)
	{
		logic.push_segment(segment);
	}

	void append(const vector<uint64_t>& samples)
	{
		vector<uint8_t> bytes(samples.size() * unit_size);
		for (size_t i = 0; i < samples.size(); i++)
			for (unsigned int b = 0; b < unit_size; b++)
				bytes[i * unit_size + b] = (uint8_t)(samples[i] >> (8 * b));
		segment->append_payload(bytes.data(), bytes.size());
		values.insert(values.end(), samples.begin(), samples.end());
	}

	bool bit(uint64_t sample, int channel) const
	{
		return (values.at(sample) >> channel) & 1;
	}

	Edges edges(uint64_t start, uint64_t end, float min_length, int channel,
		bool first_change_only = false)
	{
		Edges e;
		segment->get_subsampled_edges(e, start, end, min_length, channel,
			first_change_only);
		return e;
	}

	Edges reference(uint64_t start, uint64_t end, int channel) const
	{
		Edges e;
		e.emplace_back(start, bit(start, channel));
		for (uint64_t i = start + 1; i <= end; i++)
			if (bit(i, channel) != bit(i - 1, channel))
				e.emplace_back(i, bit(i, channel));
		e.emplace_back(end + 1, bit(end, channel));
		return e;
	}

	Logic logic;
	shared_ptr<LogicSegment> segment;
	unsigned int unit_size;
	vector<uint64_t> values;
};

// Each channel toggles after random run lengths of 1 to max_run samples.
vector<uint64_t> random_runs(size_t count, unsigned int channels,
	unsigned int max_run, unsigned int seed)
{
	std::mt19937 rng(seed);
	vector<uint64_t> samples(count, 0);
	for (unsigned int ch = 0; ch < channels; ch++) {
		std::uniform_int_distribution<unsigned int> run(1, max_run);
		bool level = rng() & 1;
		size_t i = 0;
		while (i < count) {
			const size_t len = run(rng);
			for (size_t j = i; (j < i + len) && (j < count); j++)
				if (level)
					samples[j] |= (uint64_t)1 << ch;
			i += len;
			level = !level;
		}
	}
	return samples;
}

vector<uint64_t> pulse_a()
{
	// Low for 0..9, high for 10..29, low for 30..99.
	vector<uint64_t> samples(100, 0);
	for (int i = 10; i < 30; i++)
		samples[i] = 1;
	return samples;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(LogicSegmentEdgeTest)

BOOST_AUTO_TEST_CASE(full_resolution_lists_every_change)
{
	Capture c(8, 1);
	c.append(pulse_a());

	const Edges expected = {{0, false}, {10, true}, {30, false}, {100, false}};
	BOOST_CHECK(c.edges(0, 99, 1, 0) == expected);
	BOOST_CHECK(c.edges(0, 99, 0.5f, 0) == expected);
}

BOOST_AUTO_TEST_CASE(change_on_last_sample_is_listed_before_end_marker)
{
	Capture c(1, 1);
	vector<uint64_t> samples(50, 0);
	samples[49] = 1;
	c.append(samples);

	const Edges expected = {{0, false}, {49, true}, {50, true}};
	BOOST_CHECK(c.edges(0, 49, 1, 0) == expected);
}

BOOST_AUTO_TEST_CASE(matches_reference_for_8_channels)
{
	Capture c(8, 1);
	c.append(random_runs(200000, 8, 3000, 1));
	for (int ch = 0; ch < 8; ch++)
		BOOST_CHECK(c.edges(0, 199999, 1, ch) == c.reference(0, 199999, ch));
	BOOST_CHECK(c.edges(1234, 150001, 1, 3) == c.reference(1234, 150001, 3));
}

BOOST_AUTO_TEST_CASE(matches_reference_for_16_channel_atk_dl16_samples)
{
	Capture c(16, 2);
	c.append(random_runs(300000, 16, 6000, 2));
	for (int ch = 0; ch < 16; ch++)
		BOOST_CHECK(c.edges(0, 299999, 1, ch) == c.reference(0, 299999, ch));
}

BOOST_AUTO_TEST_CASE(matches_reference_when_appended_in_odd_pieces)
{
	Capture c(16, 2);
	const vector<uint64_t> all = random_runs(70001, 16, 500, 3);
	size_t pos = 0;
	for (size_t piece : {1U, 15U, 17U, 4095U, 13U, 30000U}) {
		c.append(vector<uint64_t>(all.begin() + pos, all.begin() + pos + piece));
		pos += piece;
	}
	c.append(vector<uint64_t>(all.begin() + pos, all.end()));

	BOOST_CHECK_EQUAL(c.segment->get_sample_count(), 70001U);
	for (int ch : {0, 7, 8, 15})
		BOOST_CHECK(c.edges(0, 70000, 1, ch) == c.reference(0, 70000, ch));
}

BOOST_AUTO_TEST_CASE(matches_reference_for_generic_unit_sizes)
{
	for (unsigned int unit_size : {3U, 4U, 8U}) {
		Capture c(unit_size * 8, unit_size);
		c.append(random_runs(50000, unit_size * 8, 800, 4 + unit_size));
		for (int ch : {0, 9, (int)unit_size * 8 - 1})
			BOOST_CHECK(c.edges(0, 49999, 1, ch) == c.reference(0, 49999, ch));
	}
}

BOOST_AUTO_TEST_CASE(coarse_resolution_marks_short_glitch_without_state_change)
{
	Capture c(1, 1);
	vector<uint64_t> samples(10000, 0);
	samples[5000] = samples[5001] = samples[5002] = 1;
	c.append(samples);

	const Edges fine = {{0, false}, {5000, true}, {5003, false}, {10000, false}};
	BOOST_CHECK(c.edges(0, 9999, 1, 0) == fine);

	// The glitch shows up as an entry at its 256-sample block start with
	// the state found 300 samples later, which is still low.
	const Edges coarse = {{0, false}, {4864, false}, {10000, false}};
	BOOST_CHECK(c.edges(0, 9999, 300, 0) == coarse);
}

BOOST_AUTO_TEST_CASE(coarse_resolution_keeps_start_end_and_sampled_states)
{
	Capture c(4, 1);
	c.append(random_runs(120000, 4, 2000, 5));

	for (float min_length : {16.0f, 40.0f, 300.0f, 5000.0f}) {
		const uint64_t block = (uint64_t)min_length;
		for (int ch = 0; ch < 4; ch++) {
			const Edges e = c.edges(0, 119999, min_length, ch);
			BOOST_REQUIRE_GE(e.size(), 2U);
			BOOST_CHECK(e.front() == LogicSegment::EdgePair(0, c.bit(0, ch)));
			BOOST_CHECK(e.back() ==
				LogicSegment::EdgePair(120000, c.bit(119999, ch)));
			BOOST_CHECK_LE(e.size(), c.reference(0, 119999, ch).size());

			for (size_t i = 1; i + 1 < e.size(); i++) {
				BOOST_CHECK_GT(e[i].first, e[i - 1].first);
				const uint64_t probe = (e[i].first == 119999) ?
					119999 : e[i].first + block - 1;
				BOOST_CHECK_EQUAL(e[i].second, c.bit(probe, ch));
			}
		}
	}
}

BOOST_AUTO_TEST_CASE(first_change_only_returns_one_change_or_nothing)
{
	Capture c(2, 1);
	c.append(pulse_a());

	const Edges first = {{10, true}};
	BOOST_CHECK(c.edges(0, 99, 1, 0, true) == first);

	const Edges second = {{30, false}};
	BOOST_CHECK(c.edges(10, 99, 1, 0, true) == second);

	BOOST_CHECK(c.edges(0, 99, 1, 1, true).empty());
	BOOST_CHECK(c.edges(31, 99, 1, 0, true).empty());
}

BOOST_AUTO_TEST_CASE(surrounding_edges_between_two_changes)
{
	Capture c(1, 1);
	c.append(pulse_a());

	Edges e;
	c.segment->get_surrounding_edges(e, 20, 1, 0);
	const Edges expected = {{10, true}, {30, false}};
	BOOST_CHECK(e == expected);
}

BOOST_AUTO_TEST_CASE(surrounding_edges_count_a_change_at_origin_as_before)
{
	Capture c(1, 1);
	c.append(pulse_a());

	Edges e;
	c.segment->get_surrounding_edges(e, 10, 1, 0);
	const Edges expected = {{10, true}, {30, false}};
	BOOST_CHECK(e == expected);
}

BOOST_AUTO_TEST_CASE(surrounding_edges_after_last_change)
{
	Capture c(1, 1);
	c.append(pulse_a());

	Edges e;
	c.segment->get_surrounding_edges(e, 50, 1, 0);
	const Edges expected = {{30, false}};
	BOOST_CHECK(e == expected);
}

BOOST_AUTO_TEST_CASE(surrounding_edges_before_first_change_return_nothing)
{
	Capture c(1, 1);
	c.append(pulse_a());

	// The change at sample 10 follows the origin, but no edge is returned
	// because there is none before it.
	Edges e;
	c.segment->get_surrounding_edges(e, 5, 1, 0);
	BOOST_CHECK(e.empty());
}

BOOST_AUTO_TEST_CASE(surrounding_edges_at_or_beyond_end_return_nothing)
{
	Capture c(1, 1);
	c.append(pulse_a());

	Edges e;
	c.segment->get_surrounding_edges(e, 100, 1, 0);
	c.segment->get_surrounding_edges(e, 1000, 1, 0);
	BOOST_CHECK(e.empty());
}

BOOST_AUTO_TEST_CASE(subsignal_payload_packs_one_bit_per_channel)
{
	Capture c(3, 1);
	vector<uint8_t> destination;
	uint8_t ch0[] = {1, 0, 1, 1};
	uint8_t ch1[] = {0, 1, 1, 0};
	uint8_t ch2[] = {1, 1, 0, 0};

	c.segment->append_subsignal_payload(0, ch0, 4, destination);
	c.segment->append_subsignal_payload(1, ch1, 4, destination);
	BOOST_CHECK_EQUAL(c.segment->get_sample_count(), 0U);
	c.segment->append_subsignal_payload(2, ch2, 4, destination);

	BOOST_CHECK(destination.empty());
	BOOST_REQUIRE_EQUAL(c.segment->get_sample_count(), 4U);
	uint8_t out[4];
	c.segment->get_samples(0, 4, out);
	BOOST_CHECK_EQUAL(out[0], 5);
	BOOST_CHECK_EQUAL(out[1], 6);
	BOOST_CHECK_EQUAL(out[2], 3);
	BOOST_CHECK_EQUAL(out[3], 1);
}

BOOST_AUTO_TEST_CASE(get_samples_returns_raw_bytes_of_16_channels)
{
	Capture c(16, 2);
	c.append({0x0001, 0x8000, 0xA55A, 0xFFFF});

	uint8_t out[6];
	c.segment->get_samples(1, 4, out);
	const uint8_t expected[] = {0x00, 0x80, 0x5A, 0xA5, 0xFF, 0xFF};
	BOOST_CHECK_EQUAL_COLLECTIONS(out, out + 6, expected, expected + 6);
}

BOOST_AUTO_TEST_SUITE_END()
