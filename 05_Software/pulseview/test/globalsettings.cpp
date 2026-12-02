// Characterizes REQ-FUNC-89f5e3cc, REQ-DATA-2b75415d and REQ-DATA-dd9a436e: pv::GlobalSettings notification, persistence helpers and defaults.

#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <QApplication>
#include <QColor>
#include <QFontMetrics>
#include <QSettings>
#include <QTemporaryDir>

#include <glib.h>
#include <glibmm/variant.h>

#include "pv/globalsettings.hpp"
#include "pv/util.hpp"
#include "test/test.hpp"

using pv::GlobalSettings;
using pv::GlobalSettingsInterface;
using std::pair;
using std::vector;
using ts = pv::util::Timestamp;

namespace {

struct Handler : public GlobalSettingsInterface
{
	void on_setting_changed(const QString &key, const QVariant &value) override
	{
		changes.emplace_back(key, value);
	}

	vector< pair<QString, QVariant> > changes;
};

// A GlobalSettings whose "Settings" group starts empty.
struct CleanSettings
{
	CleanSettings()
	{
		settings.remove("");
		settings.stop_tracking();
	}

	~CleanSettings()
	{
		settings.stop_tracking();
		settings.remove("");
	}

	GlobalSettings settings;
};

}  // namespace

BOOST_AUTO_TEST_SUITE(GlobalSettingsTest)

BOOST_AUTO_TEST_CASE(set_value_stores_and_notifies_every_handler)
{
	CleanSettings c;
	Handler first, second;
	GlobalSettings::add_change_handler(&first);
	GlobalSettings::add_change_handler(&second);

	c.settings.setValue("Test_Key", 42);
	GlobalSettings::remove_change_handler(&second);
	c.settings.setValue("Test_Key", 43);
	GlobalSettings::remove_change_handler(&first);
	c.settings.setValue("Test_Key", 44);

	BOOST_CHECK_EQUAL(c.settings.value("Test_Key").toInt(), 44);
	BOOST_REQUIRE_EQUAL(first.changes.size(), 2U);
	BOOST_CHECK_EQUAL(first.changes[0].first, QString("Test_Key"));
	BOOST_CHECK_EQUAL(first.changes[0].second.toInt(), 42);
	BOOST_CHECK_EQUAL(first.changes[1].second.toInt(), 43);
	BOOST_CHECK_EQUAL(second.changes.size(), 1U);
}

BOOST_AUTO_TEST_CASE(undo_restores_first_tracked_value)
{
	CleanSettings c;
	c.settings.setValue("Test_Existing", 1);

	c.settings.start_tracking();
	c.settings.setValue("Test_Existing", 2);
	c.settings.setValue("Test_Existing", 3);
	c.settings.setValue("Test_New", 9);
	c.settings.undo_tracked_changes();

	BOOST_CHECK_EQUAL(c.settings.value("Test_Existing").toInt(), 1);
	// A key that did not exist comes back as an invalid value, not removed.
	BOOST_CHECK(c.settings.contains("Test_New"));
	BOOST_CHECK(!c.settings.value("Test_New").isValid());

	// Undo ends tracking, so later changes stay.
	c.settings.setValue("Test_Existing", 5);
	c.settings.undo_tracked_changes();
	BOOST_CHECK_EQUAL(c.settings.value("Test_Existing").toInt(), 5);
}

BOOST_AUTO_TEST_CASE(stop_tracking_forgets_changes)
{
	CleanSettings c;
	c.settings.setValue("Test_Existing", 1);
	c.settings.start_tracking();
	c.settings.setValue("Test_Existing", 2);
	c.settings.stop_tracking();
	c.settings.undo_tracked_changes();
	BOOST_CHECK_EQUAL(c.settings.value("Test_Existing").toInt(), 2);
}

BOOST_AUTO_TEST_CASE(timestamp_round_trips_through_text_archive)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("ts.ini"), QSettings::IniFormat);

	const ts value("-12.000000000123456789");
	GlobalSettings::store_timestamp(settings, "offset", value);
	BOOST_CHECK(settings.value("offset").toString().contains("serialization::archive"));
	BOOST_CHECK(GlobalSettings::restore_timestamp(settings, "offset") == value);
}

BOOST_AUTO_TEST_CASE(unreadable_timestamp_restores_as_zero)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("ts.ini"), QSettings::IniFormat);

	settings.setValue("offset", "not an archive");
	BOOST_CHECK(GlobalSettings::restore_timestamp(settings, "offset") == ts(0));
	BOOST_CHECK(GlobalSettings::restore_timestamp(settings, "missing") == ts(0));
}

BOOST_AUTO_TEST_CASE(variantbase_is_stored_as_bytes_and_type)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("v.ini"), QSettings::IniFormat);

	GlobalSettings::store_variantbase(settings,
		Glib::Variant<guint64>::create(123456789012ULL));
	BOOST_CHECK_EQUAL(settings.value("type").toString(), QString("t"));
	BOOST_CHECK_EQUAL(settings.value("value").toByteArray().size(), 8);

	Glib::VariantBase restored = GlobalSettings::restore_variantbase(settings);
	BOOST_CHECK_EQUAL(restored.get_type_string(), std::string("t"));
	BOOST_CHECK_EQUAL(Glib::VariantBase::cast_dynamic< Glib::Variant<guint64> >(
		restored).get(), 123456789012ULL);
}

BOOST_AUTO_TEST_CASE(gvariant_is_stored_as_bytes_and_type)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("v.ini"), QSettings::IniFormat);

	GVariant *value = g_variant_ref_sink(g_variant_new("(sd)", "volts", 2.5));
	GlobalSettings::store_gvariant(settings, value);
	g_variant_unref(value);
	BOOST_CHECK_EQUAL(settings.value("type").toString(), QString("(sd)"));

	GVariant *restored = GlobalSettings::restore_gvariant(settings);
	const gchar *text = nullptr;
	gdouble number = 0;
	g_variant_get(restored, "(&sd)", &text, &number);
	BOOST_CHECK_EQUAL(std::string(text), std::string("volts"));
	BOOST_CHECK_EQUAL(number, 2.5);
	g_variant_unref(restored);
}

BOOST_AUTO_TEST_CASE(defaults_fill_missing_settings)
{
	CleanSettings c;
	GlobalSettings& s = c.settings;
	s.set_defaults_where_needed();

	const int font_height = QFontMetrics(QApplication::font()).height();

	BOOST_CHECK(s.contains(GlobalSettings::Key_General_Language));
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_General_Theme).toInt(), 0);
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_General_Style).toString(), QString(""));
	BOOST_CHECK(s.value(GlobalSettings::Key_General_SaveWithSetup).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_ZoomToFitAfterAcq).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_AllowVerticalDragging).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_ColoredBG).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_ShowSamplingPoints).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_FillSignalHighAreas).toBool());
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_DefaultDivHeight).toInt(),
		3 * font_height);
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_DefaultLogicHeight).toInt(),
		2 * font_height);
	BOOST_CHECK(s.value(GlobalSettings::Key_View_ShowHoverMarker).toBool());
	BOOST_CHECK(!s.value(GlobalSettings::Key_View_KeepRulerItemSelected).toBool());
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_SnapDistance).toInt(), 15);
	BOOST_CHECK(s.value(GlobalSettings::Key_View_CursorShowInterval).toBool());
	BOOST_CHECK(s.value(GlobalSettings::Key_View_CursorShowFrequency).toBool());
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_Dec_ExportFormat).toString(),
		QString("%s %d: %r: %1"));
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_Log_BufferSize).toInt(), 500);
	BOOST_CHECK(s.value(GlobalSettings::Key_Log_NotifyOfStacktrace).toBool());
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_CursorFillColor).toUInt(),
		QColor(220, 231, 243).rgba());
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_FillSignalHighAreaColor).toUInt(),
		QColor(0, 0, 0, 12).rgba());

	// Settings without a default stay unset.
	BOOST_CHECK(!s.contains(GlobalSettings::Key_General_StartAllSessions));
	BOOST_CHECK(!s.contains(GlobalSettings::Key_View_ZoomToFitDuringAcq));
	BOOST_CHECK(!s.contains(GlobalSettings::Key_View_StickyScrolling));
	BOOST_CHECK(!s.contains(GlobalSettings::Key_View_CursorShowSamples));
}

BOOST_AUTO_TEST_CASE(defaults_keep_existing_values_and_migrate_export_format)
{
	CleanSettings c;
	GlobalSettings& s = c.settings;
	s.setValue(GlobalSettings::Key_View_SnapDistance, 0);
	s.setValue(GlobalSettings::Key_Log_BufferSize, 10);
	s.setValue(GlobalSettings::Key_Dec_ExportFormat, "%s %d: %c: %1");
	s.set_defaults_where_needed();

	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_View_SnapDistance).toInt(), 0);
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_Log_BufferSize).toInt(), 10);
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_Dec_ExportFormat).toString(),
		QString("%s %d: %r: %1"));

	s.setValue(GlobalSettings::Key_Dec_ExportFormat, "%d %1");
	s.set_defaults_where_needed();
	BOOST_CHECK_EQUAL(s.value(GlobalSettings::Key_Dec_ExportFormat).toString(),
		QString("%d %1"));
}

BOOST_AUTO_TEST_SUITE_END()
