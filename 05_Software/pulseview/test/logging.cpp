// Characterizes REQ-REL-4007f0e7: pv::logging keeps a bounded, tagged buffer of Qt, libsigrok and libsigrokdecode messages.

#include <boost/test/unit_test.hpp>

#include <QStringList>

#include <libsigrok/libsigrok.h>

#include "pv/globalsettings.hpp"
#include "pv/logging.hpp"
#include "test/fixture.hpp"
#include "test/test.hpp"

using pv::GlobalSettings;
using pv::Logging;

namespace {

QStringList entries()
{
	return pv::logging.get_log().split("<br />\n");
}

}  // namespace

BOOST_AUTO_TEST_SUITE(LoggingTest)

BOOST_AUTO_TEST_CASE(buffer_keeps_newest_entries_tagged_by_source)
{
	GlobalSettings settings;
	settings.setValue(GlobalSettings::Key_Log_BufferSize, 500);
	pv::logging.init();
	settings.setValue(GlobalSettings::Key_Log_BufferSize, 3);

	pv::logging.log("alpha", Logging::LogSource_pv);
	pv::logging.log("beta", Logging::LogSource_sr);
	pv::logging.log("gamma", Logging::LogSource_srd);
	pv::logging.log("Warning: delta", Logging::LogSource_sr);

	BOOST_CHECK(entries() == QStringList({
		"<font color=\"darkGreen\">sr: beta</font>",
		"<font color=\"olive\">srd: gamma</font>",
		"<font color=\"darkorange\">Warning: delta</font>"}));

	pv::logging.log("an error", Logging::LogSource_pv);
	BOOST_CHECK_EQUAL(entries().back(), QString("<font color=\"darkred\">an error</font>"));

	// Shrinking the setting drops the oldest entries at once.
	settings.setValue(GlobalSettings::Key_Log_BufferSize, 2);
	BOOST_CHECK_EQUAL(entries().size(), 2);
	BOOST_CHECK_EQUAL(entries().front(), QString("<font color=\"darkred\">an error</font>"));

	settings.setValue(GlobalSettings::Key_Log_BufferSize, 500);
}

BOOST_AUTO_TEST_CASE(qt_and_libsigrok_messages_are_captured)
{
	qInfo("captured from Qt");
	BOOST_CHECK_EQUAL(entries().back(),
		QString("<font color=\"darkMagenta\">pv: captured from Qt</font>"));

	const int level = pv::logging.get_log_level();
	pv::logging.set_log_level(SR_LOG_DBG);
	BOOST_CHECK_EQUAL(sr_log_loglevel_get(), SR_LOG_DBG);
	test::scan_demo(2, 0);
	pv::logging.set_log_level(level);

	BOOST_CHECK(entries().filter("sr: ").size() > 0);
}

BOOST_AUTO_TEST_SUITE_END()
