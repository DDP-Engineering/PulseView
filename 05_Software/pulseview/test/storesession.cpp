// Tests pv::StoreSession: saving demo captures through libsigrok's analog
// output module (one text line per sample, with its unit).

#include <atomic>
#include <map>
#include <memory>
#include <string>

#include <boost/test/unit_test.hpp>

#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

#include <libsigrokcxx/libsigrokcxx.hpp>

#include "pv/session.hpp"
#include "pv/storesession.hpp"
#include "pv/data/signalbase.hpp"
#include "test/demo_session.hpp"
#include "test/test.hpp"

using pv::Session;
using pv::StoreSession;
using std::atomic;
using std::make_pair;
using std::map;
using std::shared_ptr;
using std::string;
using test::DemoSession;

namespace {

struct Store
{
	Store(DemoSession& d, const string& format, const string& file_name) :
		store(file_name, Session::sr_context->output_formats().at(format),
			map<string, Glib::VariantBase>(), make_pair(0, 0), d.session)
	{
		QObject::connect(&store, &StoreSession::store_successful,
			[&]() { successful = true; });
	}

	// Runs the store to its end; returns whether start() accepted it.
	bool run()
	{
		const bool started = store.start();
		store.wait();
		return started;
	}

	StoreSession store;
	atomic<bool> successful{false};
};

QStringList analog_lines(const QString& file_name)
{
	QFile file(file_name);
	BOOST_REQUIRE(file.open(QIODevice::ReadOnly | QIODevice::Text));
	QStringList result;
	for (const QString& line : QString::fromUtf8(file.readAll()).split('\n'))
		if (line.startsWith("A0: "))
			result.push_back(line);
	return result;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(StoreSessionTest)

BOOST_AUTO_TEST_CASE(analog_channel_keeps_its_quantity_and_unit)
{
	// PV-008: every analog channel was saved as a voltage in volts.
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	// The device is open now; make A0 measure current.
	auto group = d.device->device()->channel_groups().at("A0");
	group->config_set(sigrok::ConfigKey::MEASURED_QUANTITY,
		Glib::VariantContainerBase::create_tuple({
			Glib::Variant<guint32>::create(sigrok::Quantity::CURRENT->id()),
			Glib::Variant<guint64>::create(0)}));
	d.configure(500, 0);
	d.capture();

	QTemporaryDir dir;
	const QString file_name = dir.filePath("current.txt");
	Store s(d, "analog", file_name.toStdString());
	BOOST_REQUIRE(s.run());

	const QStringList lines = analog_lines(file_name);
	BOOST_REQUIRE_EQUAL(lines.size(), 500);
	for (const QString& line : lines)
		if (!line.endsWith("A"))
			BOOST_FAIL("not in amperes: " << line.toStdString());
}

BOOST_AUTO_TEST_CASE(unopenable_file_is_an_error)
{
	// PV-010: a file that cannot be created was reported as saved.
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	d.configure(500, 0);
	d.capture();

	QTemporaryDir dir;
	const string file_name = dir.filePath("missing/analog.txt").toStdString();
	Store s(d, "analog", file_name);
	BOOST_CHECK(!s.run());
	BOOST_CHECK(!s.successful);
	BOOST_CHECK(!s.store.error().isEmpty());
}

BOOST_AUTO_TEST_CASE(failed_write_is_not_reported_as_success)
{
	// PV-010: a write error during the save still emitted store_successful.
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	d.configure(5000, 0);
	d.capture();

	// Every write to /dev/full fails with ENOSPC.
	Store s(d, "analog", "/dev/full");
	BOOST_REQUIRE(s.run());
	BOOST_CHECK(!s.successful);
	BOOST_CHECK(!s.store.error().isEmpty());
}

BOOST_AUTO_TEST_SUITE_END()
