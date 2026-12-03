// Characterizes REQ-FUNC-3c35d17b, REQ-FUNC-5659d427, REQ-FUNC-1251a29b and REQ-FUNC-e43f7a9d: pv::Session with libsigrok's demo driver.

#include <memory>
#include <unordered_set>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <libsigrokcxx/libsigrokcxx.hpp>

#include "pv/devicemanager.hpp"
#include "pv/session.hpp"
#include "pv/data/analog.hpp"
#include "pv/data/analogsegment.hpp"
#include "pv/data/logic.hpp"
#include "pv/data/logicsegment.hpp"
#include "pv/data/signalbase.hpp"
#include "pv/devices/hardwaredevice.hpp"
#include "test/demo_session.hpp"
#include "test/fixture.hpp"
#include "test/test.hpp"

using pv::DeviceManager;
using pv::Session;
using pv::data::Logic;
using pv::data::LogicSegment;
using pv::data::SignalBase;
using pv::data::SignalData;
using pv::devices::HardwareDevice;
using std::make_shared;
using std::shared_ptr;
using std::unordered_set;
using std::vector;
using test::DemoSession;

BOOST_AUTO_TEST_SUITE(SessionTest)

BOOST_AUTO_TEST_CASE(set_device_creates_signals_and_groups)
{
	DemoSession d(16, 2);
	int device_changed = 0;
	QObject::connect(&d.session, &Session::device_changed, [&]() { device_changed++; });

	d.session.set_name("Renamed");
	d.session.set_device(d.device);

	BOOST_CHECK(d.session.device() == d.device);
	BOOST_CHECK_EQUAL(d.session.name(), QString("Session 1"));
	BOOST_CHECK_EQUAL(device_changed, 1);

	const auto logic = d.signals_of(SignalBase::LogicChannel);
	const auto analog = d.signals_of(SignalBase::AnalogChannel);
	BOOST_REQUIRE_EQUAL(logic.size(), 16U);
	BOOST_REQUIRE_EQUAL(analog.size(), 2U);
	BOOST_CHECK_EQUAL(d.session.signalbases().size(), 18U);

	// All logic channels share one container sized for every channel.
	BOOST_REQUIRE(logic[0]->logic_data());
	BOOST_CHECK_EQUAL(logic[0]->logic_data()->num_channels(), 16U);
	for (const auto& sb : logic)
		BOOST_CHECK(sb->logic_data() == logic[0]->logic_data());

	// Each analog channel has its own container.
	BOOST_REQUIRE(analog[0]->analog_data());
	BOOST_CHECK(analog[0]->analog_data() != analog[1]->analog_data());

	// Channel groups with more than one channel become signal groups.
	BOOST_REQUIRE(logic[0]->group());
	BOOST_CHECK_EQUAL(logic[0]->group()->name(), QString("Logic"));
	BOOST_CHECK_EQUAL(logic[0]->group()->signals().size(), 16U);
	BOOST_REQUIRE(analog[0]->group());
	BOOST_CHECK_EQUAL(analog[0]->group()->name(), QString("Analog"));
	BOOST_CHECK_EQUAL(analog[0]->group()->signals().size(), 2U);
}

BOOST_AUTO_TEST_CASE(single_analog_channel_gets_no_group)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);

	BOOST_REQUIRE_EQUAL(d.session.signalbases().size(), 1U);
	BOOST_CHECK(!d.session.signalbases()[0]->group());
	BOOST_CHECK(!d.session.signalbases()[0]->logic_data());
}

BOOST_AUTO_TEST_CASE(changing_device_discards_previous_signals)
{
	DemoSession d(8, 1);
	d.session.set_device(d.device);
	const auto old_signals = d.session.signalbases();

	auto other = make_shared<HardwareDevice>(pv::Session::sr_context,
		test::scan_demo(4, 0));
	d.session.set_device(other);

	BOOST_CHECK(d.session.device() == other);
	BOOST_REQUIRE_EQUAL(d.session.signalbases().size(), 4U);
	for (const auto& sb : d.session.signalbases())
		for (const auto& old_sb : old_signals)
			BOOST_CHECK(sb != old_sb);
}

BOOST_AUTO_TEST_CASE(start_without_device_reports_error)
{
	DeviceManager manager(pv::Session::sr_context, "", false);
	Session session(manager, "Session 1");
	vector<QString> errors;

	session.start_capture([&](const QString msg) { errors.push_back(msg); });

	BOOST_REQUIRE_EQUAL(errors.size(), 1U);
	BOOST_CHECK_EQUAL(errors[0], QString("No active device set, can't start acquisition."));
	BOOST_CHECK_EQUAL(session.get_capture_state(), Session::Stopped);
}

BOOST_AUTO_TEST_CASE(start_without_enabled_channel_reports_error)
{
	DemoSession d(4, 1);
	d.session.set_device(d.device);
	for (const auto& sb : d.session.signalbases())
		sb->set_enabled(false);

	d.session.start_capture([&](const QString msg) { d.errors.push_back(msg); });

	BOOST_REQUIRE_EQUAL(d.errors.size(), 1U);
	BOOST_CHECK_EQUAL(d.errors[0], QString("No channels enabled."));
	BOOST_CHECK_EQUAL(d.session.get_capture_state(), Session::Stopped);
	BOOST_CHECK(d.events(d.states).empty());
}

BOOST_AUTO_TEST_CASE(capture_runs_to_stopped_and_marks_data_unsaved)
{
	DemoSession d(8, 2);
	d.session.set_device(d.device);
	d.configure(3000, 0);
	d.session.set_name("Renamed");
	BOOST_CHECK(d.session.data_saved());

	d.capture();

	BOOST_CHECK(d.errors.empty());
	BOOST_CHECK(d.events(d.states) ==
		vector<int>({Session::Running, Session::Stopped}));
	BOOST_CHECK_EQUAL(d.session.get_capture_state(), Session::Stopped);
	BOOST_CHECK(!d.session.data_saved());
	BOOST_CHECK_EQUAL(d.session.name(), QString("Session 1"));
	BOOST_CHECK_EQUAL(d.session.get_samplerate(), 200000);
}

BOOST_AUTO_TEST_CASE(capture_without_frames_fills_one_completed_segment)
{
	DemoSession d(8, 2);
	d.session.set_device(d.device);
	d.configure(3000, 0);
	d.capture();

	const auto logic = d.signals_of(SignalBase::LogicChannel)[0]->logic_data();
	BOOST_REQUIRE_EQUAL(logic->logic_segments().size(), 1U);
	BOOST_CHECK_EQUAL(logic->logic_segments()[0]->get_sample_count(), 3000U);
	BOOST_CHECK(logic->logic_segments()[0]->is_complete());

	for (const auto& sb : d.signals_of(SignalBase::AnalogChannel)) {
		const auto analog = sb->analog_data();
		BOOST_REQUIRE_EQUAL(analog->analog_segments().size(), 1U);
		BOOST_CHECK_EQUAL(analog->analog_segments()[0]->get_sample_count(), 3000U);
		BOOST_CHECK(analog->analog_segments()[0]->is_complete());
	}

	BOOST_CHECK_EQUAL(d.session.get_highest_segment_id(), 0U);
	BOOST_CHECK_EQUAL(d.session.get_segment_sample_count(0), 3000U);
	BOOST_CHECK(d.events(d.new_segments) == vector<int>({0}));
	// The end of the data feed completes the segment without a signal.
	BOOST_CHECK(d.events(d.completed_segments).empty());
}

BOOST_AUTO_TEST_CASE(each_frame_becomes_a_segment)
{
	DemoSession d(8, 1);
	d.session.set_device(d.device);
	d.configure(0, 3);
	d.capture();

	const auto logic = d.signals_of(SignalBase::LogicChannel)[0]->logic_data();
	BOOST_REQUIRE_EQUAL(logic->logic_segments().size(), 3U);
	for (const auto& segment : logic->logic_segments()) {
		BOOST_CHECK_EQUAL(segment->get_sample_count(), 1000U);
		BOOST_CHECK(segment->is_complete());
	}

	const auto analog = d.signals_of(SignalBase::AnalogChannel)[0]->analog_data();
	BOOST_CHECK_EQUAL(analog->analog_segments().size(), 3U);

	BOOST_CHECK_EQUAL(d.session.get_highest_segment_id(), 2U);
	BOOST_CHECK(d.events(d.new_segments) == vector<int>({0, 1, 2}));
	BOOST_CHECK(d.events(d.completed_segments) == vector<int>({0, 1, 2}));
	BOOST_CHECK(d.session.all_segments_complete(2));
}

BOOST_AUTO_TEST_CASE(new_capture_clears_previous_data)
{
	DemoSession d(4, 0);
	d.session.set_device(d.device);
	d.configure(500, 0);
	d.capture();
	d.configure(800, 0);
	d.capture();

	const auto logic = d.signals_of(SignalBase::LogicChannel)[0]->logic_data();
	BOOST_REQUIRE_EQUAL(logic->logic_segments().size(), 1U);
	BOOST_CHECK_EQUAL(logic->logic_segments()[0]->get_sample_count(), 800U);
	BOOST_CHECK(d.events(d.states) == vector<int>({Session::Running,
		Session::Stopped, Session::Running, Session::Stopped}));
}

BOOST_AUTO_TEST_CASE(generated_signal_is_dropped_without_device)
{
	DeviceManager manager(pv::Session::sr_context, "", false);
	Session session(manager, "Session 1");

	// update_signals() clears every signal while no device is set,
	// including the one just added.
	session.add_generated_signal(
		make_shared<SignalBase>(nullptr, SignalBase::MathChannel));
	BOOST_CHECK(session.signalbases().empty());
}

BOOST_AUTO_TEST_CASE(generated_signal_is_kept_with_device)
{
	DemoSession d(2, 0);
	d.session.set_device(d.device);
	auto generated = make_shared<SignalBase>(nullptr, SignalBase::MathChannel);
	d.session.add_generated_signal(generated);

	BOOST_REQUIRE_EQUAL(d.session.signalbases().size(), 3U);
	BOOST_CHECK(d.session.signalbases().back() == generated);
}

BOOST_AUTO_TEST_CASE(signal_index_counters_count_per_type)
{
	DeviceManager manager(pv::Session::sr_context, "", false);
	Session session(manager, "Session 1");

	BOOST_CHECK_EQUAL(session.get_next_signal_index(SignalBase::MathChannel), 1U);
	BOOST_CHECK_EQUAL(session.get_next_signal_index(SignalBase::MathChannel), 2U);
	BOOST_CHECK_EQUAL(session.get_next_signal_index(SignalBase::DecodeChannel), 1U);
}

BOOST_AUTO_TEST_CASE(trigger_position_counts_only_its_own_segment)
{
	// PV-011: the trigger position was the sample count summed over all
	// segments, so a trigger in segment 1 or later was placed too late.
	auto logic = make_shared<Logic>(8);
	const vector<uint8_t> samples(1000, 0);
	for (uint32_t id = 0; id < 3; id++) {
		auto segment = make_shared<LogicSegment>(*logic, id, 1, 1000);
		logic->push_segment(segment);
		// Segment 2 is still being filled: 250 samples so far.
		segment->append_payload((void*)samples.data(), (id < 2) ? 1000 : 250);
	}
	auto short_logic = make_shared<Logic>(8);
	auto short_segment = make_shared<LogicSegment>(*short_logic, 0, 1, 1000);
	short_logic->push_segment(short_segment);
	short_segment->append_payload((void*)samples.data(), 400);

	const unordered_set< shared_ptr<SignalData> > all_data = {logic, short_logic};
	BOOST_CHECK_EQUAL(Session::trigger_sample_in_segment(all_data, 0), 1000U);
	BOOST_CHECK_EQUAL(Session::trigger_sample_in_segment(all_data, 2), 250U);
	// A frame whose first samples have not arrived yet starts at 0.
	BOOST_CHECK_EQUAL(Session::trigger_sample_in_segment(all_data, 3), 0U);
}

BOOST_AUTO_TEST_SUITE_END()
