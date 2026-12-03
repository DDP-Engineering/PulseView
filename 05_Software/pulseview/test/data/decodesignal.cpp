// Characterizes REQ-FUNC-bd058283, REQ-FUNC-1b14d5ef, REQ-FUNC-66d523ed, REQ-FUNC-d28545cf, REQ-FUNC-3eaa0905, REQ-FUNC-03c605dc, REQ-UX-1125225a and REQ-UX-49a4d7c9: pv::data::DecodeSignal with the uart and i2c decoders.

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <deque>
#include <memory>
#include <thread>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <libsigrokdecode/libsigrokdecode.h>

#include "pv/data/decodesignal.hpp"
#include "pv/data/logic.hpp"
#include "pv/data/logicsegment.hpp"
#include "pv/data/signalbase.hpp"
#include "pv/data/decode/annotation.hpp"
#include "pv/data/decode/decoder.hpp"
#include "pv/data/decode/row.hpp"
#include "test/demo_session.hpp"
#include "test/fixture.hpp"
#include "test/test.hpp"

using pv::data::DecodeSignal;
using pv::data::Logic;
using pv::data::LogicSegment;
using pv::data::SignalBase;
using pv::data::decode::Annotation;
using pv::data::decode::Decoder;
using pv::data::decode::Row;
using std::deque;
using std::make_shared;
using std::shared_ptr;
using std::vector;
using test::DemoSession;

namespace {

const uint64_t SamplesPerBit = 10;
const uint64_t UartRate = 115200 * SamplesPerBit;
const uint64_t IdleBits = 20;
const uint64_t GapBits = 2;

// Idle-high 8N1 frames; frame k starts at frame_start(k).
vector<uint8_t> uart_line(const vector<uint8_t>& bytes)
{
	vector<uint8_t> bits(IdleBits, 1);
	for (uint8_t byte : bytes) {
		bits.push_back(0);
		for (int b = 0; b < 8; b++)
			bits.push_back((byte >> b) & 1);
		bits.push_back(1);
		bits.insert(bits.end(), GapBits, 1);
	}
	bits.insert(bits.end(), IdleBits, 1);

	vector<uint8_t> samples;
	for (uint8_t bit : bits)
		samples.insert(samples.end(), SamplesPerBit, bit);
	return samples;
}

uint64_t frame_start(size_t k)
{
	return (IdleBits + k * (10 + GapBits)) * SamplesPerBit;
}

struct DecodeFixture
{
	DecodeFixture() :
		demo(1, 0)
	{
		// A device keeps update_signals() from dropping generated signals.
		demo.session.set_device(demo.device);
	}

	shared_ptr<SignalBase> add_logic(const QString& name, const vector<uint8_t>& samples)
	{
		auto signal = make_shared<SignalBase>(nullptr, SignalBase::LogicChannel);
		signal->set_name(name);
		auto logic = make_shared<Logic>(1);
		signal->set_data(logic);
		if (!samples.empty()) {
			auto segment = make_shared<LogicSegment>(*logic, 0, 1, UartRate);
			logic->push_segment(segment);
			segment->append_payload((void*)samples.data(), samples.size());
			segment->set_complete();
		}
		demo.session.add_generated_signal(signal);
		return signal;
	}

	shared_ptr<DecodeSignal> add_decoder(const char* id)
	{
		auto signal = demo.session.add_decode_signal();
		QObject::connect(signal.get(), &DecodeSignal::decode_finished,
			[&]() { finished++; });
		signal->stack_decoder(srd_decoder_get_by_id(id));
		return signal;
	}

	// Starts decoding a line of many chunks, pauses it and returns once the
	// worker has stopped. A restart clears the pause, so it is set after
	// the stack has started.
	shared_ptr<DecodeSignal> add_paused_decoder(const char* id)
	{
		auto signal = add_decoder(id);
		signal->pause_decode();
		BOOST_REQUIRE(test::wait_until([&]() {
			return signal->get_decoded_sample_count(0, false) > 0; }));
		// The worker finishes the chunk in hand, then waits.
		test::wait_until([]() { return false; }, 300);
		paused_at = signal->get_decoded_sample_count(0, false);
		BOOST_REQUIRE(!test::wait_until([&]() {
			return signal->get_decoded_sample_count(0, false) != paused_at; }, 300));
		BOOST_REQUIRE_EQUAL(finished.load(), 0);
		return signal;
	}

	bool wait_for_decode()
	{
		const bool done = test::wait_until([&]() { return finished > 0; });
		return done;
	}

	DemoSession demo;
	std::atomic<int> finished{0};
	int64_t paused_at = 0;
};

const Row* row_with_class(const shared_ptr<DecodeSignal>& signal, const char* name)
{
	for (const Row* row : signal->get_rows())
		for (const auto* c : row->ann_classes())
			if (QString(c->name) == name)
				return row;
	BOOST_FAIL("no row with class " << name);
	return nullptr;
}

vector<QString> texts_of(const deque<const Annotation*>& annotations, const char* class_name)
{
	vector<QString> texts;
	for (const Annotation* a : annotations)
		if (a->ann_class_name() == class_name)
			texts.push_back(a->annotations()->front());
	return texts;
}

// The test decoder in test/decoders, loaded by the global fixture.
const char* wide_logic_decoder()
{
	static const char* const id = "pv_test_wide_logic";
	BOOST_REQUIRE(srd_decoder_get_by_id(id));
	return id;
}

shared_ptr<SignalBase> generated_named(DemoSession& demo, const QString& internal_name)
{
	for (const auto& sb : demo.session.signalbases())
		if (sb->internal_name() == internal_name)
			return sb;
	BOOST_FAIL("no signal " << internal_name.toStdString());
	return nullptr;
}

shared_ptr<SignalBase> assigned(const shared_ptr<DecodeSignal>& signal, const QString& channel)
{
	for (const auto& ch : signal->get_channels())
		if (ch.name == channel)
			return std::const_pointer_cast<SignalBase>(ch.assigned_signal);
	BOOST_FAIL("no channel " << channel.toStdString());
	return nullptr;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(DecodeSignalTest)

BOOST_AUTO_TEST_CASE(empty_stack_reports_no_decoders)
{
	DecodeFixture f;
	auto signal = f.demo.session.add_decode_signal();
	signal->begin_decode();
	BOOST_CHECK_EQUAL(signal->get_error_message(), QString("No decoders"));
}

BOOST_AUTO_TEST_CASE(stacking_takes_decoder_name_and_channels)
{
	DecodeFixture f;
	auto signal = f.add_decoder("uart");

	BOOST_CHECK_EQUAL(signal->name(), QString("UART"));
	BOOST_REQUIRE_EQUAL(signal->decoder_stack().size(), 1U);
	const auto channels = signal->get_channels();
	BOOST_REQUIRE_EQUAL(channels.size(), 2U);
	BOOST_CHECK_EQUAL(channels[0].name, QString("RX"));
	BOOST_CHECK_EQUAL(channels[1].name, QString("TX"));
}

BOOST_AUTO_TEST_CASE(unassigned_channels_report_error)
{
	DecodeFixture f;
	auto signal = f.add_decoder("uart");
	BOOST_CHECK_EQUAL(signal->get_error_message(),
		QString("There are no channels assigned to this decoder"));
}

BOOST_AUTO_TEST_CASE(missing_required_channel_reports_error)
{
	DecodeFixture f;
	f.add_logic("SCL", uart_line({0x00}));
	auto signal = f.add_decoder("i2c");

	BOOST_CHECK(assigned(signal, "SCL"));
	BOOST_CHECK(!assigned(signal, "SDA"));
	BOOST_CHECK_EQUAL(signal->get_error_message(),
		QString("One or more required channels have not been specified"));
}

BOOST_AUTO_TEST_CASE(assigned_signal_without_data_reports_no_input)
{
	DecodeFixture f;
	f.add_logic("rx", {});
	auto signal = f.add_decoder("uart");
	BOOST_CHECK_EQUAL(signal->get_error_message(), QString("No input data"));
}

BOOST_AUTO_TEST_CASE(auto_assign_normalizes_names_and_prefers_closest_length)
{
	DecodeFixture f;
	auto sda = f.add_logic("i2c_sda", {});
	auto long_scl = f.add_logic("bus.scl-line", {});
	auto scl = f.add_logic("SCL", {});
	auto signal = f.add_decoder("i2c");

	BOOST_CHECK(assigned(signal, "SDA") == sda);
	BOOST_CHECK(assigned(signal, "SCL") == scl);
	BOOST_CHECK(long_scl);
}

BOOST_AUTO_TEST_CASE(auto_assign_does_not_reuse_a_signal)
{
	DecodeFixture f;
	auto both = f.add_logic("rx tx", {});
	auto signal = f.add_decoder("uart");

	BOOST_CHECK(assigned(signal, "RX") == both);
	BOOST_CHECK(!assigned(signal, "TX"));
}

BOOST_AUTO_TEST_CASE(uart_frames_decode_into_ordered_annotations)
{
	DecodeFixture f;
	const vector<uint8_t> line = uart_line({'H', 'i', '!'});
	f.add_logic("RX", line);
	auto signal = f.add_decoder("uart");

	BOOST_REQUIRE(f.wait_for_decode());
	BOOST_CHECK_EQUAL(signal->get_error_message(), QString());
	BOOST_CHECK_EQUAL(signal->get_decoded_sample_count(0, false), (int64_t)line.size());
	BOOST_CHECK_EQUAL(signal->get_samplerate(), UartRate);

	const deque<const Annotation*>* all = signal->get_all_annotations_by_segment(0);
	BOOST_REQUIRE(all);
	BOOST_CHECK(texts_of(*all, "rx-data") == vector<QString>({"48", "69", "21"}));

	// The segment list holds every row's annotations.
	uint64_t row_total = 0;
	for (const Row* row : signal->get_rows())
		row_total += signal->get_annotation_count(row, 0);
	BOOST_CHECK_EQUAL(all->size(), row_total);

	// It is not fully sorted by start sample: an annotation that starts
	// earlier than the last entry but is not longer is appended.
	bool out_of_order = false;
	for (size_t i = 1; i < all->size(); i++)
		if ((*all)[i - 1]->start_sample() > (*all)[i]->start_sample())
			out_of_order = true;
	BOOST_CHECK(out_of_order);

	// Each row's own list is ordered by start sample.
	for (const Row* row : signal->get_rows()) {
		deque<const Annotation*> in_row;
		signal->get_annotation_subset(in_row, row, 0, 0, UINT64_MAX);
		for (size_t i = 1; i < in_row.size(); i++)
			BOOST_CHECK_LE(in_row[i - 1]->start_sample(), in_row[i]->start_sample());
	}

	for (const Annotation* a : *all)
		if (a->ann_class_name() == "rx-data") {
			const size_t k = (a->start_sample() - frame_start(0)) /
				((10 + GapBits) * SamplesPerBit);
			BOOST_CHECK_GE(a->start_sample(), frame_start(k) + SamplesPerBit);
			BOOST_CHECK_LE(a->end_sample(), frame_start(k) + 9 * SamplesPerBit);
		}
}

BOOST_AUTO_TEST_CASE(annotation_subset_overlaps_range_and_filters_classes)
{
	DecodeFixture f;
	f.add_logic("RX", uart_line({'H', 'i', '!'}));
	auto signal = f.add_decoder("uart");
	BOOST_REQUIRE(f.wait_for_decode());

	const Row* row = row_with_class(signal, "rx-data");
	const uint64_t second = frame_start(1);

	deque<const Annotation*> subset;
	signal->get_annotation_subset(subset, row, 0, second, second + 10 * SamplesPerBit);
	BOOST_CHECK(texts_of(subset, "rx-data") == vector<QString>({"69"}));

	// A row or decoder that is hidden still returns its annotations here,
	// but they report themselves as not visible.
	const_cast<Row*>(row)->set_visible(false);
	subset.clear();
	signal->get_annotation_subset(subset, row, 0, 0, UINT64_MAX);
	BOOST_REQUIRE_EQUAL(texts_of(subset, "rx-data").size(), 3U);
	BOOST_CHECK(!subset.front()->visible());
	const_cast<Row*>(row)->set_visible(true);
	BOOST_CHECK(subset.front()->visible());

	// Hiding every class of the row returns nothing.
	for (auto* c : const_cast<Row*>(row)->ann_classes())
		c->set_visible(false);
	subset.clear();
	signal->get_annotation_subset(subset, row, 0, 0, UINT64_MAX);
	BOOST_CHECK(subset.empty());
}

BOOST_AUTO_TEST_CASE(row_and_class_colours_rotate_the_base_hue)
{
	DecodeFixture f;
	auto signal = f.add_decoder("uart");
	const QColor base = QColor::fromHsv(100, 200, 200);

	for (Row* row : signal->get_rows()) {
		row->set_base_color(base);
		const int row_hue = (100 + 20 * (int)row->index()) % 360;
		BOOST_CHECK_EQUAL(row->color().hslHue(), row_hue);
		BOOST_CHECK_EQUAL(row->color().hslSaturation(), 180);
		BOOST_CHECK_EQUAL(row->color().lightness(), 170);

		for (const auto* c : row->ann_classes()) {
			const QColor color = row->get_class_color(c->id);
			const int expected = (row_hue + 55 * (int)c->id) % 360;
			const int delta = std::abs(color.hslHue() - expected);
			BOOST_CHECK_MESSAGE((delta <= 1) || (delta >= 359), c->name);
			BOOST_CHECK_EQUAL(color.hslSaturation(), 180);
			BOOST_CHECK_EQUAL(color.lightness(), 170);
			BOOST_CHECK(row->get_bright_class_color(c->id) == color.lighter());
			BOOST_CHECK(row->get_dark_class_color(c->id) == color.darker());
		}
	}

	BOOST_CHECK_EQUAL(row_with_class(signal, "rx-data")->title(), QString("UART: RX data"));
}

BOOST_AUTO_TEST_CASE(removing_the_decoder_drops_its_channels)
{
	DecodeFixture f;
	f.add_logic("RX", uart_line({'A'}));
	auto signal = f.add_decoder("uart");
	BOOST_REQUIRE(f.wait_for_decode());

	signal->remove_decoder(0);
	BOOST_CHECK(signal->decoder_stack().empty());
	BOOST_CHECK(signal->get_channels().empty());
}

BOOST_AUTO_TEST_CASE(decode_restarts_without_input_never_hang)
{
	// Each restart stops both workers, often before they reach their wait
	// for input; a lost stop would hang join() here.
	DecodeFixture f;
	f.add_logic("rx", {});
	auto signal = f.add_decoder("uart");
	for (int i = 0; i < 500; i++)
		signal->begin_decode();
	BOOST_CHECK_EQUAL(signal->get_error_message(), QString("No input data"));
}

BOOST_AUTO_TEST_CASE(paused_decode_waits_for_resume)
{
	DecodeFixture f;
	const vector<uint8_t> line = uart_line(vector<uint8_t>(50000, 0x55));
	f.add_logic("RX", line);
	auto signal = f.add_paused_decoder("uart");

	BOOST_CHECK(signal->is_paused());
	BOOST_CHECK_LT(f.paused_at, (int64_t)line.size());
	signal->resume_decode();
	BOOST_CHECK(!signal->is_paused());
	BOOST_REQUIRE(f.wait_for_decode());
	BOOST_CHECK_EQUAL(signal->get_decoded_sample_count(0, false), (int64_t)line.size());
}

BOOST_AUTO_TEST_CASE(restarting_a_paused_decode_never_hangs)
{
	// Changing an option restarts the decode; the restart must stop a worker
	// that waits for resume. If it does not, the watchdog resumes it after
	// 5 s so the test fails instead of hanging.
	DecodeFixture f;
	const vector<uint8_t> line = uart_line(vector<uint8_t>(50000, 0x55));
	f.add_logic("RX", line);
	auto signal = f.add_paused_decoder("uart");

	std::atomic<bool> restarted{false}, rescued{false};
	std::thread watchdog([&]() {
		for (int i = 0; (i < 50) && !restarted; i++)
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		if (!restarted) {
			rescued = true;
			signal->resume_decode();
		}
	});
	signal->begin_decode();
	restarted = true;
	watchdog.join();
	BOOST_CHECK(!rescued);

	// The restart clears the pause and decodes the whole line.
	BOOST_CHECK(!signal->is_paused());
	BOOST_REQUIRE(f.wait_for_decode());
	BOOST_CHECK_EQUAL(signal->get_decoded_sample_count(0, false), (int64_t)line.size());
}

BOOST_AUTO_TEST_CASE(logic_output_wider_than_a_byte_keeps_every_byte)
{
	// PV-026: a logic output state of 9 or more channels was stored as its
	// first byte only.
	DecodeFixture f;
	f.add_logic("IN", uart_line({0x55}));
	f.add_decoder(wide_logic_decoder());
	BOOST_REQUIRE(f.wait_for_decode());

	const auto w0 = generated_named(f.demo, "w0");
	const auto segments = w0->logic_data()->logic_segments();
	BOOST_REQUIRE(!segments.empty());
	BOOST_REQUIRE_EQUAL(segments.front()->unit_size(), 2U);
	BOOST_REQUIRE_GE(segments.front()->get_sample_count(), 100U);

	uint8_t state[2] = {0, 0};
	segments.front()->get_samples(50, 51, state);
	BOOST_CHECK_EQUAL(state[0], 0x34);
	BOOST_CHECK_EQUAL(state[1], 0x12);
}

BOOST_AUTO_TEST_CASE(row_lookup_past_the_last_row_returns_null)
{
	// PV-029: the id equal to the row count passed the bounds check.
	Decoder decoder(srd_decoder_get_by_id("uart"), 0);
	const vector<Row*> rows = decoder.get_rows();
	BOOST_REQUIRE(!rows.empty());
	BOOST_CHECK(decoder.get_row_by_id(rows.size() - 1) == rows.back());
	BOOST_CHECK(decoder.get_row_by_id(rows.size()) == nullptr);
}

BOOST_AUTO_TEST_CASE(binary_data_of_an_absent_class_is_empty)
{
	// PV-030: the merged binary data lookups dereferenced a missing class.
	DecodeFixture f;
	f.add_logic("RX", uart_line({'H', 'i'}));
	auto signal = f.add_decoder("uart");
	BOOST_REQUIRE(f.wait_for_decode());
	const Decoder* dec = signal->decoder_stack().front().get();
	const uint32_t absent_class = 99;
	BOOST_REQUIRE(!signal->get_binary_data_class(0, dec, absent_class));

	vector<uint8_t> by_sample = {1, 2, 3};
	signal->get_merged_binary_data_chunks_by_sample(0, dec, absent_class,
		0, UINT64_MAX, &by_sample);
	BOOST_CHECK(by_sample.empty());

	vector<uint8_t> by_offset = {1, 2, 3};
	signal->get_merged_binary_data_chunks_by_offset(0, dec, absent_class,
		0, UINT64_MAX, &by_offset);
	BOOST_CHECK(by_offset.empty());
}

BOOST_AUTO_TEST_SUITE_END()
