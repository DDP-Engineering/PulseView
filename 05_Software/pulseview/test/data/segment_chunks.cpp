// Characterizes REQ-FUNC-77cce5d3, REQ-FUNC-1233541b and REQ-REL-38323d54: chunked sample storage in pv::data::Segment.

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "pv/data/segment.hpp"

using pv::data::Segment;
using pv::data::SegmentDataIterator;
using std::vector;

namespace {

// When non-zero, the next array allocation of exactly this size throws.
size_t fail_array_allocation_of_size = 0;

const uint64_t MaxChunkBytes = 10 * 1024 * 1024;

class ProbeSegment : public Segment
{
public:
	explicit ProbeSegment(unsigned int unit_size) :
		Segment(0, 1, unit_size)
	{
	}

	using Segment::append_single_sample;
	using Segment::append_samples;
	using Segment::get_raw_sample;
	using Segment::get_raw_samples;
	using Segment::begin_sample_iteration;
	using Segment::continue_sample_iteration;
	using Segment::end_sample_iteration;
	using Segment::get_iterator_value;
	using Segment::get_iterator_valid_length;

	uint64_t chunk_bytes() const { return chunk_size_; }
	uint64_t samples_per_chunk() const { return chunk_size_ / unit_size_; }
	size_t chunk_count() const { return data_chunks_.size(); }
	const uint8_t* current_chunk() const { return current_chunk_; }
	bool optimization_pending() const { return mem_optimization_requested_; }
};

vector<uint8_t> pattern(uint64_t samples, unsigned int unit_size)
{
	vector<uint8_t> data(samples * unit_size);
	for (uint64_t i = 0; i < data.size(); i++)
		data[i] = (uint8_t)(i * 7 + (i >> 8) + (i >> 16));
	return data;
}

}  // namespace

void* operator new[](std::size_t size)
{
	if (fail_array_allocation_of_size && (size == fail_array_allocation_of_size)) {
		fail_array_allocation_of_size = 0;
		throw std::bad_alloc();
	}
	return ::operator new(size);
}

BOOST_AUTO_TEST_SUITE(SegmentChunkTest)

BOOST_AUTO_TEST_CASE(chunk_holds_whole_samples_up_to_10_mib)
{
	for (unsigned int unit_size : {1U, 2U, 3U, 4U, 7U, 8U}) {
		ProbeSegment s(unit_size);
		BOOST_CHECK_LE(s.chunk_bytes(), MaxChunkBytes);
		BOOST_CHECK_EQUAL(s.chunk_bytes() % unit_size, 0U);
		BOOST_CHECK_GT(s.chunk_bytes() + unit_size, MaxChunkBytes);
		BOOST_CHECK_EQUAL(s.chunk_count(), 1U);
		BOOST_CHECK_EQUAL(s.unit_size(), unit_size);
	}

	BOOST_CHECK_EQUAL(ProbeSegment(3).chunk_bytes(), 10485759U);
}

BOOST_AUTO_TEST_CASE(odd_unit_size_reads_back_across_chunk_boundary)
{
	ProbeSegment s(3);
	const uint64_t count = s.samples_per_chunk() + 10;
	vector<uint8_t> data = pattern(count, 3);

	s.append_samples(data.data(), count);
	BOOST_CHECK_EQUAL(s.get_sample_count(), count);
	BOOST_CHECK_EQUAL(s.chunk_count(), 2U);

	const uint64_t first = s.samples_per_chunk() - 5;
	vector<uint8_t> out(10 * 3);
	s.get_raw_samples(first, 10, out.data());
	BOOST_CHECK(memcmp(out.data(), data.data() + first * 3, out.size()) == 0);

	for (uint64_t i = first; i < first + 10; i++)
		BOOST_CHECK(memcmp(s.get_raw_sample(i), data.data() + i * 3, 3) == 0);
}

BOOST_AUTO_TEST_CASE(full_chunk_allocates_next_chunk_eagerly)
{
	ProbeSegment batch(4);
	vector<uint8_t> data = pattern(batch.samples_per_chunk(), 4);
	batch.append_samples(data.data(), batch.samples_per_chunk());
	BOOST_CHECK_EQUAL(batch.chunk_count(), 2U);

	ProbeSegment single(4);
	for (uint64_t i = 0; i < single.samples_per_chunk() - 1; i++)
		single.append_single_sample(data.data() + i * 4);
	BOOST_CHECK_EQUAL(single.chunk_count(), 1U);
	single.append_single_sample(data.data());
	BOOST_CHECK_EQUAL(single.chunk_count(), 2U);
	BOOST_CHECK_EQUAL(single.get_sample_count(), single.samples_per_chunk());
}

BOOST_AUTO_TEST_CASE(mixed_single_and_batch_appends_keep_order_and_count)
{
	ProbeSegment s(2);
	vector<uint8_t> data = pattern(1000, 2);

	s.append_single_sample(data.data());
	s.append_samples(data.data() + 2, 499);
	for (uint64_t i = 500; i < 1000; i++)
		s.append_single_sample(data.data() + i * 2);

	BOOST_CHECK_EQUAL(s.get_sample_count(), 1000U);

	vector<uint8_t> out(1000 * 2);
	s.get_raw_samples(0, 1000, out.data());
	BOOST_CHECK(out == data);
}

BOOST_AUTO_TEST_CASE(iteration_crosses_into_next_chunk)
{
	ProbeSegment s(1);
	const uint64_t count = s.samples_per_chunk() + 100;
	vector<uint8_t> data = pattern(count, 1);
	s.append_samples(data.data(), count);

	SegmentDataIterator* it = s.begin_sample_iteration(s.samples_per_chunk() - 2);
	BOOST_CHECK_EQUAL(s.get_iterator_valid_length(it), 2U);
	BOOST_CHECK_EQUAL(*s.get_iterator_value(it), data[s.samples_per_chunk() - 2]);

	s.continue_sample_iteration(it, 2);
	BOOST_CHECK_EQUAL(it->chunk_num, 1U);
	BOOST_CHECK_EQUAL(it->chunk_offs, 0U);
	BOOST_CHECK_EQUAL(s.get_iterator_valid_length(it), s.samples_per_chunk());
	BOOST_CHECK_EQUAL(*s.get_iterator_value(it), data[s.samples_per_chunk()]);

	s.end_sample_iteration(it);
}

BOOST_AUTO_TEST_CASE(free_unused_memory_reallocates_last_chunk)
{
	ProbeSegment s(4);
	vector<uint8_t> data = pattern(1000, 4);
	s.append_samples(data.data(), 1000);

	const uint8_t* before = s.current_chunk();
	s.free_unused_memory();
	BOOST_CHECK(s.current_chunk() != before);
	BOOST_CHECK_EQUAL(s.chunk_count(), 1U);
	BOOST_CHECK_EQUAL(s.get_sample_count(), 1000U);

	vector<uint8_t> out(1000 * 4);
	s.get_raw_samples(0, 1000, out.data());
	BOOST_CHECK(out == data);
}

BOOST_AUTO_TEST_CASE(free_unused_memory_waits_for_last_iterator)
{
	ProbeSegment s(1);
	vector<uint8_t> data = pattern(64, 1);
	s.append_samples(data.data(), 64);

	SegmentDataIterator* first = s.begin_sample_iteration(0);
	SegmentDataIterator* second = s.begin_sample_iteration(10);
	const uint8_t* before = s.current_chunk();

	s.free_unused_memory();
	BOOST_CHECK(s.optimization_pending());
	BOOST_CHECK(s.current_chunk() == before);

	s.end_sample_iteration(first);
	BOOST_CHECK(s.optimization_pending());
	BOOST_CHECK(s.current_chunk() == before);

	s.end_sample_iteration(second);
	BOOST_CHECK(!s.optimization_pending());
	BOOST_CHECK(s.current_chunk() != before);

	vector<uint8_t> out(64);
	s.get_raw_samples(0, 64, out.data());
	BOOST_CHECK(out == data);
}

BOOST_AUTO_TEST_CASE(failed_memory_probe_drops_new_chunk_and_rethrows)
{
	ProbeSegment s(1);
	vector<uint8_t> data = pattern(s.samples_per_chunk(), 1);

	fail_array_allocation_of_size = 2 * s.chunk_bytes();
	BOOST_CHECK_THROW(s.append_samples(data.data(), s.samples_per_chunk()),
		std::bad_alloc);
	fail_array_allocation_of_size = 0;

	BOOST_CHECK(s.current_chunk() == nullptr);
	BOOST_CHECK_EQUAL(s.chunk_count(), 1U);
	// The samples were copied, but the count was never advanced.
	BOOST_CHECK_EQUAL(s.get_sample_count(), 0U);
}

BOOST_AUTO_TEST_CASE(failed_chunk_allocation_keeps_earlier_chunk)
{
	ProbeSegment s(1);
	const uint64_t half = s.samples_per_chunk() / 2;
	vector<uint8_t> first = pattern(half, 1);
	s.append_samples(first.data(), half);

	// The full chunk stays owned by the segment; it is freed once, by the
	// segment's destructor, not by the failed append.
	vector<uint8_t> rest = pattern(half + 10, 1);
	fail_array_allocation_of_size = s.chunk_bytes() + 7;
	BOOST_CHECK_THROW(s.append_samples(rest.data(), half + 10), std::bad_alloc);
	fail_array_allocation_of_size = 0;

	BOOST_CHECK(s.current_chunk() == nullptr);
	BOOST_CHECK_EQUAL(s.chunk_count(), 1U);
	BOOST_CHECK_EQUAL(s.get_sample_count(), half);

	vector<uint8_t> out(half);
	s.get_raw_samples(0, half, out.data());
	BOOST_CHECK(out == first);
}

BOOST_AUTO_TEST_CASE(append_after_free_unused_memory_restores_chunk)
{
	ProbeSegment s(1);
	const uint64_t spc = s.samples_per_chunk();
	vector<uint8_t> data = pattern(spc + 1500, 1);

	s.append_samples(data.data(), 1000);
	s.free_unused_memory();
	s.append_samples(data.data() + 1000, spc);
	s.free_unused_memory();
	s.append_single_sample(data.data() + 1000 + spc);
	s.free_unused_memory();
	s.free_unused_memory();
	s.append_samples(data.data() + 1001 + spc, 499);

	BOOST_CHECK_EQUAL(s.get_sample_count(), spc + 1500);
	BOOST_CHECK_EQUAL(s.chunk_count(), 2U);

	vector<uint8_t> out(spc + 1500);
	s.get_raw_samples(0, spc + 1500, out.data());
	BOOST_CHECK(out == data);
}

BOOST_AUTO_TEST_CASE(completion_is_flagged_and_signalled)
{
	ProbeSegment s(1);
	int completed = 0;
	QObject::connect(&s, &Segment::completed, [&]() { completed++; });

	BOOST_CHECK(!s.is_complete());
	s.set_complete();
	BOOST_CHECK(s.is_complete());
	BOOST_CHECK_EQUAL(completed, 1);
}

BOOST_AUTO_TEST_SUITE_END()
