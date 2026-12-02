// A pv::Session on libsigrok's demo driver that records its capture events; see demo_session.cpp.

#ifndef PULSEVIEW_TEST_DEMO_SESSION_HPP
#define PULSEVIEW_TEST_DEMO_SESSION_HPP

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include <QString>

#include "pv/devicemanager.hpp"
#include "pv/session.hpp"
#include "pv/data/signalbase.hpp"
#include "pv/devices/hardwaredevice.hpp"

namespace test {

struct DemoSession
{
	DemoSession(int logic_channels, int analog_channels);

	std::vector<int> events(const std::vector<int>& list);

	// Sets the demo's sample and frame limits; 0 leaves a limit unset.
	void configure(uint64_t samples, uint64_t frames);

	// Runs one acquisition and waits until it has stopped.
	void capture();

	std::vector< std::shared_ptr<pv::data::SignalBase> > signals_of(
		pv::data::SignalBase::ChannelType type) const;

	pv::DeviceManager manager;
	pv::Session session;
	std::shared_ptr<pv::devices::HardwareDevice> device;
	std::mutex events_mutex;
	std::vector<int> states, new_segments, completed_segments;
	std::vector<QString> errors;

private:
	void record(std::vector<int>& list, int value);
};

}  // namespace test

#endif // PULSEVIEW_TEST_DEMO_SESSION_HPP
