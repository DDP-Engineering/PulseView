// Demo-driver session used by the session and math signal tests.

#include <boost/test/unit_test.hpp>

#include <libsigrokcxx/libsigrokcxx.hpp>

#include "test/demo_session.hpp"
#include "test/fixture.hpp"

using pv::Session;
using pv::data::SignalBase;
using std::lock_guard;
using std::make_shared;
using std::mutex;
using std::shared_ptr;
using std::vector;

test::DemoSession::DemoSession(int logic_channels, int analog_channels) :
	manager(Session::sr_context, "", false),
	session(manager, "Session 1"),
	device(make_shared<pv::devices::HardwareDevice>(Session::sr_context,
		scan_demo(logic_channels, analog_channels)))
{
	QObject::connect(&session, &Session::capture_state_changed,
		[&](int state) { record(states, state); });
	QObject::connect(&session, &Session::new_segment,
		[&](int id) { record(new_segments, id); });
	QObject::connect(&session, &Session::segment_completed,
		[&](int id) { record(completed_segments, id); });
}

void test::DemoSession::record(vector<int>& list, int value)
{
	lock_guard<mutex> lock(events_mutex);
	list.push_back(value);
}

vector<int> test::DemoSession::events(const vector<int>& list)
{
	lock_guard<mutex> lock(events_mutex);
	return list;
}

void test::DemoSession::configure(uint64_t samples, uint64_t frames)
{
	// libsigrok refuses a sample limit of 0, so leave it unset then.
	auto sr_device = device->device();
	if (samples)
		sr_device->config_set(sigrok::ConfigKey::LIMIT_SAMPLES,
			Glib::Variant<guint64>::create(samples));
	sr_device->config_set(sigrok::ConfigKey::LIMIT_FRAMES,
		Glib::Variant<guint64>::create(frames));
}

void test::DemoSession::capture()
{
	const size_t before = events(states).size();
	session.start_capture([&](const QString msg) { errors.push_back(msg); });
	const bool stopped = wait_until([&]() {
		const vector<int> s = events(states);
		return (s.size() >= before + 2) && (s.back() == Session::Stopped);
	});
	BOOST_REQUIRE(stopped);
	session.stop_capture();
}

vector< shared_ptr<SignalBase> > test::DemoSession::signals_of(
	SignalBase::ChannelType type) const
{
	vector< shared_ptr<SignalBase> > result;
	for (const auto& sb : session.signalbases())
		if (sb->type() == type)
			result.push_back(sb);
	return result;
}
