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

// Scans libsigrok's demo driver with the given channel counts.
std::shared_ptr<sigrok::HardwareDevice> scan_demo(int logic_channels,
	int analog_channels);

}  // namespace test

#endif // PULSEVIEW_TEST_FIXTURE_HPP
