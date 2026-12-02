// Shared helpers for the characterization tests; see fixture.cpp.

#ifndef PULSEVIEW_TEST_FIXTURE_HPP
#define PULSEVIEW_TEST_FIXTURE_HPP

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace sigrok {
class HardwareDevice;
}

namespace test {

// Pumps the Qt event loop until condition() holds; false on timeout.
bool wait_until(std::function<bool()> condition, int timeout_ms = 10000);

// Lets worker threads reach their idle wait. PulseView's conversion,
// math and decode workers wait on a condition without re-checking their
// stop flag, so a stop sent before they wait is lost and join() hangs.
void let_workers_idle();

// Scans libsigrok's demo driver with the given channel counts.
std::shared_ptr<sigrok::HardwareDevice> scan_demo(int logic_channels,
	int analog_channels);

}  // namespace test

#endif // PULSEVIEW_TEST_FIXTURE_HPP
