// Tests the pulseview command-line options by running the application binary
// itself (PULSEVIEW_BINARY), headless, with -D -V so that it neither scans
// for devices nor opens a window, prints its version and exits.

#include <boost/test/unit_test.hpp>

#include <QProcess>
#include <QString>
#include <QStringList>

namespace {

struct Run
{
	QProcess::ExitStatus status;
	int code;
	QString output;
};

Run run_pulseview(const QStringList& arguments)
{
	QProcess process;
	process.setProcessChannelMode(QProcess::MergedChannels);
	process.start(QString(PULSEVIEW_BINARY), arguments);
	BOOST_REQUIRE(process.waitForStarted(10000));
	if (!process.waitForFinished(60000)) {
		process.kill();
		process.waitForFinished();
		BOOST_FAIL("pulseview did not exit");
	}
	return {process.exitStatus(), process.exitCode(),
		QString::fromUtf8(process.readAll())};
}

}  // namespace

BOOST_AUTO_TEST_SUITE(CommandLineTest)

BOOST_AUTO_TEST_CASE(version_run_exits_cleanly)
{
	const Run r = run_pulseview({"-D", "-V"});
	BOOST_CHECK(r.status == QProcess::NormalExit);
	BOOST_CHECK_EQUAL(r.code, 0);
}

BOOST_AUTO_TEST_CASE(loglevel_option_starts_and_exits)
{
	const Run r = run_pulseview({"-D", "-l", "5", "-V"});
	BOOST_CHECK(r.status == QProcess::NormalExit);
	BOOST_CHECK_EQUAL(r.code, 0);
}

BOOST_AUTO_TEST_CASE(log_to_stdout_option_does_not_crash)
{
	// PV-002: --log-to-stdout shared the code of --settings, whose
	// missing argument was assigned to a std::string.
	const Run r = run_pulseview({"-D", "--log-to-stdout", "-V"});
	BOOST_CHECK(r.status == QProcess::NormalExit);
	BOOST_CHECK_EQUAL(r.code, 0);
}

BOOST_AUTO_TEST_CASE(help_lists_log_to_stdout)
{
	const Run r = run_pulseview({"-h"});
	BOOST_CHECK(r.status == QProcess::NormalExit);
	BOOST_CHECK(r.output.contains("--log-to-stdout"));
}

BOOST_AUTO_TEST_SUITE_END()
