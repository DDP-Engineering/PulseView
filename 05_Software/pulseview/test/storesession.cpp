// Tests pv::StoreSession: saving demo captures through libsigrok's binary
// (raw logic) and analog (one text line per sample, with unit) output modules.

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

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
using std::pair;
using std::shared_ptr;
using std::string;
using test::DemoSession;

namespace {

struct Store
{
	Store(DemoSession& d, const string& format, const string& file_name,
			pair<uint64_t, uint64_t> range = make_pair(0, 0)) :
		store(file_name, Session::sr_context->output_formats().at(format),
			map<string, Glib::VariantBase>(), range, d.session)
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

BOOST_AUTO_TEST_CASE(every_logic_segment_is_saved)
{
	// PV-007: only the first segment of a multi-frame capture was saved.
	DemoSession d(8, 0);
	d.session.set_device(d.device);
	d.configure(0, 3);
	d.capture();

	QTemporaryDir dir;
	const QString file_name = dir.filePath("logic.bin");
	Store s(d, "binary", file_name.toStdString());
	BOOST_REQUIRE(s.run());
	BOOST_CHECK(s.successful);

	// Three frames of 1000 samples, one byte per sample.
	BOOST_CHECK_EQUAL(QFile(file_name).size(), 3000);
}

BOOST_AUTO_TEST_CASE(sample_range_is_taken_from_the_first_segment)
{
	DemoSession d(8, 0);
	d.session.set_device(d.device);
	d.configure(0, 3);
	d.capture();

	QTemporaryDir dir;
	// Either order; only the first of the three frames.
	const QString file_name = dir.filePath("range.bin");
	Store s(d, "binary", file_name.toStdString(), make_pair(900, 100));
	BOOST_REQUIRE(s.run());
	BOOST_CHECK(s.successful);
	BOOST_CHECK_EQUAL(QFile(file_name).size(), 800);

	// A range clipped at the end of the first frame.
	const QString clipped = dir.filePath("clipped.bin");
	Store c(d, "binary", clipped.toStdString(), make_pair(500, 5000));
	BOOST_REQUIRE(c.run());
	BOOST_CHECK_EQUAL(QFile(clipped).size(), 500);

	// Equal ends are no range: every frame is saved.
	const QString empty = dir.filePath("empty.bin");
	Store e(d, "binary", empty.toStdString(), make_pair(500, 500));
	BOOST_REQUIRE(e.run());
	BOOST_CHECK_EQUAL(QFile(empty).size(), 3000);
}

BOOST_AUTO_TEST_CASE(range_beyond_the_data_is_an_error)
{
	DemoSession d(8, 0);
	d.session.set_device(d.device);
	d.configure(0, 3);
	d.capture();

	QTemporaryDir dir;
	// The first frame holds 1000 samples; the later frames do not count.
	Store s(d, "binary", dir.filePath("beyond.bin").toStdString(),
		make_pair(1500, 2000));
	BOOST_CHECK(!s.run());
	BOOST_CHECK(!s.successful);
	BOOST_CHECK(s.store.error() == "Can't save range without sample data.");
}

BOOST_AUTO_TEST_CASE(every_analog_segment_is_saved)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	d.configure(0, 3);
	d.capture();

	QTemporaryDir dir;
	const QString file_name = dir.filePath("analog.txt");
	Store s(d, "analog", file_name.toStdString());
	BOOST_REQUIRE(s.run());

	BOOST_CHECK_EQUAL(analog_lines(file_name).size(), 3000);
}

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
