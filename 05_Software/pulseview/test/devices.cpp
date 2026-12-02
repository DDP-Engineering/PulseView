// Characterizes REQ-FUNC-5f2b85db, REQ-FUNC-7edeab81, REQ-UX-735af430 and REQ-REL-95374d15: pv::DeviceManager and device wrappers, with the demo driver only.

#include <map>
#include <memory>
#include <string>

#include <boost/test/unit_test.hpp>

#include <libsigrokcxx/libsigrokcxx.hpp>

#include "pv/devicemanager.hpp"
#include "pv/session.hpp"
#include "pv/devices/hardwaredevice.hpp"
#include "pv/devices/sessionfile.hpp"
#include "test/fixture.hpp"

using pv::DeviceManager;
using pv::devices::HardwareDevice;
using pv::devices::SessionFile;
using sigrok::ConfigKey;
using std::make_shared;
using std::map;
using std::shared_ptr;
using std::string;

namespace {

class ManagerWithDevices : public DeviceManager
{
public:
	ManagerWithDevices() :
		DeviceManager(pv::Session::sr_context, "", false)
	{
	}

	shared_ptr<HardwareDevice> add_demo(int logic_channels)
	{
		auto device = make_shared<HardwareDevice>(context_,
			test::scan_demo(logic_channels, 0));
		devices_.push_back(device);
		return device;
	}
};

shared_ptr<sigrok::Driver> driver(const string& name)
{
	return pv::Session::sr_context->drivers().at(name);
}

}  // namespace

BOOST_AUTO_TEST_SUITE(DeviceManagerTest)

BOOST_AUTO_TEST_CASE(only_logic_analyzers_and_oscilloscopes_are_scanned)
{
	DeviceManager manager(pv::Session::sr_context, "", false);
	BOOST_CHECK(manager.devices().empty());

	int rejected = 0;
	for (const auto& entry : pv::Session::sr_context->drivers()) {
		const auto keys = entry.second->config_keys();
		const bool expected = keys.count(ConfigKey::LOGIC_ANALYZER) ||
			keys.count(ConfigKey::OSCILLOSCOPE);
		BOOST_CHECK_MESSAGE(manager.driver_supported(entry.second) == expected,
			entry.first);
		rejected += expected ? 0 : 1;
	}
	BOOST_CHECK_GT(rejected, 0);
}

BOOST_AUTO_TEST_CASE(project_drivers_are_accepted)
{
	DeviceManager manager(pv::Session::sr_context, "", false);

	BOOST_CHECK(driver("hantek-dso3062l")->config_keys().count(ConfigKey::OSCILLOSCOPE));
	BOOST_CHECK(driver("atk-dl16")->config_keys().count(ConfigKey::LOGIC_ANALYZER));
	BOOST_CHECK(manager.driver_supported(driver("hantek-dso3062l")));
	BOOST_CHECK(manager.driver_supported(driver("atk-dl16")));
	BOOST_CHECK(manager.driver_supported(driver("demo")));
}

BOOST_AUTO_TEST_CASE(driver_spec_scans_with_parsed_options)
{
	DeviceManager manager(pv::Session::sr_context,
		"demo:logic_channels=16:analog_channels=0:no_such_key=1", false);

	auto device = manager.user_spec_device();
	BOOST_REQUIRE(device);
	BOOST_CHECK_EQUAL(manager.devices().size(), 1U);
	BOOST_CHECK(manager.devices().front() == device);

	const auto channels = device->hardware_device()->channels();
	BOOST_CHECK_EQUAL(channels.size(), 16U);
	for (const auto& channel : channels)
		BOOST_CHECK(channel->type() == sigrok::ChannelType::LOGIC);
}

BOOST_AUTO_TEST_CASE(unknown_driver_spec_finds_nothing)
{
	DeviceManager manager(pv::Session::sr_context, "no-such-driver:conn=x", false);
	BOOST_CHECK(!manager.user_spec_device());
	BOOST_CHECK(manager.devices().empty());
}

BOOST_AUTO_TEST_CASE(rescanning_a_driver_replaces_its_devices)
{
	DeviceManager manager(pv::Session::sr_context, "", false);
	manager.driver_scan(driver("demo"), {});
	auto first = manager.devices().front();
	manager.driver_scan(driver("demo"), {});

	BOOST_REQUIRE_EQUAL(manager.devices().size(), 1U);
	BOOST_CHECK(manager.devices().front() != first);
}

BOOST_AUTO_TEST_CASE(device_info_lists_only_known_fields)
{
	ManagerWithDevices manager;
	auto device = manager.add_demo(8);

	const map<string, string> expected = {{"model", "Demo device"}};
	BOOST_CHECK(manager.get_device_info(device) == expected);
}

BOOST_AUTO_TEST_CASE(saved_identity_matches_on_vendor_and_model)
{
	ManagerWithDevices manager;
	BOOST_CHECK(!manager.find_device_from_info({{"model", "Demo device"}}));

	manager.add_demo(8);
	auto last = manager.add_demo(4);

	// Without serial number, connection ID or version, the last
	// vendor/model match wins.
	BOOST_CHECK(manager.find_device_from_info({{"model", "Demo device"}}) == last);
	BOOST_CHECK(manager.find_device_from_info({}) == last);
	BOOST_CHECK(manager.find_device_from_info(
		{{"model", "Demo device"}, {"serial_num", "1234"}}) == last);
	BOOST_CHECK(manager.find_device_from_info(
		{{"vendor", "Hantek"}, {"model", "Demo device"}}) == last);
	BOOST_CHECK(!manager.find_device_from_info({{"model", "DSO-3062L"}}));
}

BOOST_AUTO_TEST_CASE(hardware_device_names)
{
	ManagerWithDevices manager;
	auto first = manager.add_demo(8);
	BOOST_CHECK_EQUAL(first->display_name(manager), "Demo device");
	BOOST_CHECK_EQUAL(first->full_name(), "Demo device");

	// A second identical device has nothing more to show.
	manager.add_demo(8);
	BOOST_CHECK_EQUAL(first->display_name(manager), "Demo device");
}

BOOST_AUTO_TEST_CASE(file_device_shows_file_name_only)
{
	ManagerWithDevices manager;
	SessionFile file(pv::Session::sr_context, "/captures/bench/run 1.sr");
	BOOST_CHECK_EQUAL(file.display_name(manager), "run 1.sr");
	BOOST_CHECK_EQUAL(file.full_name(), "/captures/bench/run 1.sr");
}

BOOST_AUTO_TEST_CASE(unreadable_config_returns_caller_default)
{
	ManagerWithDevices manager;
	auto device = manager.add_demo(8);
	device->open();

	BOOST_CHECK_EQUAL(device->read_config<uint64_t>(ConfigKey::SAMPLERATE, 7),
		200000U);
	BOOST_CHECK_EQUAL(device->read_config<uint64_t>(ConfigKey::BUFFERSIZE, 7), 7U);
	BOOST_CHECK_EQUAL(device->read_config<uint64_t>(ConfigKey::BUFFERSIZE), 0U);

	device->close();
}

BOOST_AUTO_TEST_SUITE_END()
