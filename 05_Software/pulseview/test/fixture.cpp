// Test harness for every suite: an offscreen QApplication and one libsigrok context, set up as main.cpp does.

#include <map>

#include <boost/test/unit_test.hpp>

#include <QApplication>
#include <QElapsedTimer>
#include <QThread>

#include <libsigrokcxx/libsigrokcxx.hpp>
#ifdef ENABLE_DECODE
#include <libsigrokdecode/libsigrokdecode.h>
#endif

#include "pv/session.hpp"
#include "pv/util.hpp"
#include "pv/data/segment.hpp"
#include "pv/data/signalbase.hpp"
#include "test/fixture.hpp"

using std::map;
using std::shared_ptr;

namespace {

int app_argc = 1;
char app_name[] = "pulseview-test";
char *app_argv[] = { app_name, nullptr };

struct ApplicationFixture
{
	ApplicationFixture()
	{
		if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
			qputenv("QT_QPA_PLATFORM", "offscreen");

		QApplication::setOrganizationName("sigrok-chartest");
		QApplication::setApplicationName("PulseView-chartest");
		app_ = new QApplication(app_argc, app_argv);

		qRegisterMetaType<uint64_t>("uint64_t");
		qRegisterMetaType<pv::util::Timestamp>("util::Timestamp");
		qRegisterMetaType<SharedPtrToSegment>("SharedPtrToSegment");
		qRegisterMetaType<shared_ptr<pv::data::SignalBase>>("shared_ptr<SignalBase>");

		pv::Session::sr_context = sigrok::Context::create();

#ifdef ENABLE_DECODE
		BOOST_REQUIRE(srd_init(nullptr) == SRD_OK);
		srd_decoder_load_all();
#endif
	}

	~ApplicationFixture()
	{
#ifdef ENABLE_DECODE
		srd_exit();
#endif
		pv::Session::sr_context.reset();
		delete app_;
	}

	QApplication *app_;
};

}  // namespace

BOOST_TEST_GLOBAL_FIXTURE(ApplicationFixture);

bool test::wait_until(std::function<bool()> condition, int timeout_ms)
{
	QElapsedTimer timer;
	timer.start();

	while (!condition()) {
		if (timer.elapsed() > timeout_ms)
			return false;
		QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
		QThread::msleep(2);
	}

	return true;
}

void test::let_workers_idle()
{
	wait_until([]() { return false; }, 200);
}

shared_ptr<sigrok::HardwareDevice> test::scan_demo(int logic_channels,
	int analog_channels)
{
	const shared_ptr<sigrok::Driver> driver =
		pv::Session::sr_context->drivers().at("demo");

	map<const sigrok::ConfigKey*, Glib::VariantBase> options;
	options[sigrok::ConfigKey::NUM_LOGIC_CHANNELS] =
		Glib::Variant<gint32>::create(logic_channels);
	options[sigrok::ConfigKey::NUM_ANALOG_CHANNELS] =
		Glib::Variant<gint32>::create(analog_channels);

	const auto devices = driver->scan(options);
	BOOST_REQUIRE_EQUAL(devices.size(), 1U);

	return devices.front();
}
