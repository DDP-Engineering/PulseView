// Characterizes REQ-FUNC-534bf2d3, REQ-FUNC-f57a87aa, REQ-FUNC-4a7555b1, REQ-FUNC-af1ef3b4, REQ-FUNC-bc4585dc, REQ-DATA-22f915b1 and REQ-SEC-86f43761: pv::data::MathSignal on demo analog channels.

#include <cstdint>
#include <cstring>
#include <new>
#include <memory>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <QFile>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>

#include "pv/data/analog.hpp"
#include "pv/data/analogsegment.hpp"
#include "pv/data/mathsignal.hpp"
#include "test/demo_session.hpp"
#include "test/fixture.hpp"
#include "test/test.hpp"

using pv::data::AnalogSegment;
using pv::data::MathSignal;
using pv::data::SignalBase;
using std::make_shared;
using std::shared_ptr;
using std::vector;
using test::DemoSession;

namespace {

vector<float> samples_of(const shared_ptr<SignalBase>& signal)
{
	const auto segment = signal->analog_data()->analog_segments().front();
	vector<float> values(segment->get_sample_count());
	if (!values.empty())
		segment->get_samples(0, values.size(), values.data());
	return values;
}

shared_ptr<SignalBase> analog_named(DemoSession& d, const QString& name)
{
	for (const auto& sb : d.signals_of(SignalBase::AnalogChannel))
		if (sb->name() == name)
			return sb;
	BOOST_FAIL("no analog signal " << name.toStdString());
	return nullptr;
}

// Captures `samples` demo samples and waits for the math output to complete.
vector<float> generate(DemoSession& d, const QString& expression, uint64_t samples)
{
	auto math = make_shared<MathSignal>(d.session);
	d.session.add_generated_signal(math);
	math->set_expression(expression);
	BOOST_CHECK_EQUAL(math->get_error_message(), QString());

	d.configure(samples, 0);
	d.capture();

	const bool complete = test::wait_until([&]() {
		const auto segments = math->analog_data()->analog_segments();
		return (segments.size() == 1) && segments.front()->is_complete();
	});
	BOOST_REQUIRE(complete);

	return samples_of(math);
}

}  // namespace

BOOST_AUTO_TEST_SUITE(MathSignalTest)

BOOST_AUTO_TEST_CASE(math_signals_are_named_and_coloured_in_creation_order)
{
	DemoSession d(0, 2);
	MathSignal first(d.session), second(d.session);

	BOOST_CHECK_EQUAL(first.name(), QString("Math1"));
	BOOST_CHECK_EQUAL(second.name(), QString("Math2"));
	BOOST_CHECK_EQUAL(first.color().rgba(), SignalBase::AnalogSignalColors[0].rgba());
	BOOST_CHECK_EQUAL(second.color().rgba(), SignalBase::AnalogSignalColors[1].rgba());
	BOOST_CHECK_EQUAL(first.type(), SignalBase::MathChannel);
	BOOST_CHECK(first.is_generated());
	BOOST_CHECK(first.analog_data());
	BOOST_CHECK_EQUAL(first.get_expression(), QString());
	BOOST_CHECK_EQUAL(first.get_error_message(), QString());
}

BOOST_AUTO_TEST_CASE(empty_expression_reports_nothing_to_do)
{
	DemoSession d(0, 1);
	MathSignal math(d.session);
	math.set_expression("");
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("No expression defined, nothing to do"));
}

BOOST_AUTO_TEST_CASE(unknown_or_logic_symbol_is_not_a_valid_analog_signal)
{
	DemoSession d(2, 1);
	d.session.set_device(d.device);
	MathSignal math(d.session);

	math.set_expression("B7 * 2");
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("\"B7\" isn't a valid analog signal"));

	math.set_expression("D0 + 1");
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("\"D0\" isn't a valid analog signal"));

	math.set_expression("A0 + 1");
	BOOST_CHECK_EQUAL(math.get_error_message(), QString());
}

BOOST_AUTO_TEST_CASE(compile_error_names_line_and_column)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	MathSignal math(d.session);

	math.set_expression("A0 +");
	const QStringList lines = math.get_error_message().split('\n');
	BOOST_REQUIRE(!lines.isEmpty());
	for (const QString& line : lines)
		BOOST_CHECK_MESSAGE(QRegularExpression(
			"^.+ at line \\d+, column \\d+: .+$").match(line).hasMatch(),
			line.toStdString());
}

BOOST_AUTO_TEST_CASE(disabled_input_blocks_generation_until_enabled)
{
	DemoSession d(0, 2);
	d.session.set_device(d.device);
	auto a0 = analog_named(d, "A0");
	auto a1 = analog_named(d, "A1");
	a0->set_enabled(false);
	a1->set_enabled(false);

	MathSignal math(d.session);
	math.set_expression("A0 + A1");
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("No data will be generated as A0, A1 must be enabled"));

	a0->set_enabled(true);
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("No data will be generated as A1 must be enabled"));

	a1->set_enabled(true);
	BOOST_CHECK_EQUAL(math.get_error_message(), QString());
}

BOOST_AUTO_TEST_CASE(expression_uses_signal_values_and_sample_number)
{
	DemoSession d(0, 2);
	d.session.set_device(d.device);
	const vector<float> math = generate(d, "A0 * 2 + s", 5000);

	const vector<float> a0 = samples_of(analog_named(d, "A0"));
	BOOST_REQUIRE_EQUAL(a0.size(), 5000U);
	BOOST_REQUIRE_EQUAL(math.size(), a0.size());
	for (size_t i = 0; i < math.size(); i++)
		BOOST_CHECK_EQUAL(math[i], (float)((double)a0[i] * 2 + (double)i));
}

BOOST_AUTO_TEST_CASE(time_follows_sample_rate)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	const vector<float> math = generate(d, "A0 * 0 + t", 2000);

	BOOST_REQUIRE_EQUAL(math.size(), 2000U);
	for (size_t i = 0; i < math.size(); i += 97)
		BOOST_CHECK_EQUAL(math[i], (float)((double)i / 200000));
}

BOOST_AUTO_TEST_CASE(interval_constant_is_compiled_before_rate_is_known)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	const vector<float> math = generate(d, "A0 * 0 + T", 1000);

	// The expression is recompiled when the capture starts, while the
	// session still reports its 1 Hz default rate.
	BOOST_REQUIRE_EQUAL(math.size(), 1000U);
	BOOST_CHECK_EQUAL(math.front(), 1.0f);
	BOOST_CHECK_EQUAL(math.back(), 1.0f);
}

BOOST_AUTO_TEST_CASE(expression_without_inputs_follows_session_length)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	const vector<float> math = generate(d, "s * 0.5", 3000);

	BOOST_REQUIRE_EQUAL(math.size(), 3000U);
	for (size_t i = 0; i < math.size(); i += 101)
		BOOST_CHECK_EQUAL(math[i], (float)(i * 0.5));
}

BOOST_AUTO_TEST_CASE(sample_function_reads_neighbours_and_zero_outside)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	const vector<float> math = generate(d, "sample('A0', s - 1)", 1000);

	const vector<float> a0 = samples_of(analog_named(d, "A0"));
	BOOST_REQUIRE_EQUAL(math.size(), a0.size());
	BOOST_CHECK_EQUAL(math[0], 0.0f);
	for (size_t i = 1; i < math.size(); i++)
		BOOST_CHECK_EQUAL(math[i], a0[i - 1]);
}

BOOST_AUTO_TEST_CASE(sample_function_resolves_each_signal_it_names)
{
	DemoSession d(0, 2);
	d.session.set_device(d.device);
	const vector<float> math = generate(d,
		"sample('A0', s) - sample('A1', s)", 1000);

	const vector<float> a0 = samples_of(analog_named(d, "A0"));
	const vector<float> a1 = samples_of(analog_named(d, "A1"));
	BOOST_REQUIRE(a0 != a1);

	BOOST_REQUIRE_EQUAL(math.size(), 1000U);
	for (size_t i = 0; i < math.size(); i++)
		BOOST_CHECK_SMALL(math[i] - (a0[i] - a1[i]), 1e-4f);
}

BOOST_AUTO_TEST_CASE(new_expression_discards_generated_data)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	auto math = make_shared<MathSignal>(d.session);
	d.session.add_generated_signal(math);
	math->set_expression("A0");
	d.configure(1000, 0);
	d.capture();
	BOOST_REQUIRE(test::wait_until([&]() {
		return !math->analog_data()->analog_segments().empty(); }));

	math->set_expression("");
	BOOST_CHECK(math->analog_data()->analog_segments().empty());
	BOOST_CHECK_EQUAL(math->get_error_message(),
		QString("No expression defined, nothing to do"));
}

BOOST_AUTO_TEST_CASE(expressions_cannot_reach_files)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	QTemporaryDir dir;
	const QString path = dir.filePath("written.txt");
	MathSignal math(d.session);

	// Without ExprTk's file I/O package, open() and write() are unknown
	// names, which the resolver takes for signals.
	math.set_expression(QString("var f := open('%1', 'w'); write(f, 'x', 1); 0").arg(path));
	BOOST_CHECK(!math.get_error_message().isEmpty());
	BOOST_CHECK(!QFile::exists(path));
}

BOOST_AUTO_TEST_CASE(symbol_names_are_case_sensitive)
{
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	MathSignal math(d.session);

	math.set_expression("a0 * 2");
	BOOST_CHECK_EQUAL(math.get_error_message(),
		QString("\"a0\" isn't a valid analog signal"));
}

BOOST_AUTO_TEST_CASE(settings_round_trip)
{
	DemoSession d(0, 1);
	QTemporaryDir dir;
	QSettings saved(dir.filePath("math.ini"), QSettings::IniFormat);

	MathSignal source(d.session);
	source.set_expression("sin(2 * pi * t)");
	source.save_settings(saved);

	BOOST_CHECK_EQUAL(saved.value("name").toString(), QString("Math1"));
	BOOST_CHECK_EQUAL(saved.value("expression").toString(), QString("sin(2 * pi * t)"));
	BOOST_CHECK(saved.contains("custom_sample_rate"));
	BOOST_CHECK(saved.contains("custom_sample_count"));
	BOOST_CHECK(!saved.value("use_custom_sample_rate").toBool());
	BOOST_CHECK(!saved.value("use_custom_sample_count").toBool());

	saved.setValue("custom_sample_rate", 1000000);
	saved.setValue("custom_sample_count", 4096);
	saved.setValue("use_custom_sample_rate", true);

	MathSignal restored(d.session);
	restored.restore_settings(saved);
	BOOST_CHECK_EQUAL(restored.name(), QString("Math1"));
	BOOST_CHECK_EQUAL(restored.get_expression(), QString("sin(2 * pi * t)"));

	QSettings again(dir.filePath("again.ini"), QSettings::IniFormat);
	restored.save_settings(again);
	BOOST_CHECK_EQUAL(again.value("custom_sample_rate").toULongLong(), 1000000U);
	BOOST_CHECK_EQUAL(again.value("custom_sample_count").toULongLong(), 4096U);
	BOOST_CHECK(again.value("use_custom_sample_rate").toBool());
	BOOST_CHECK(!again.value("use_custom_sample_count").toBool());
}

BOOST_AUTO_TEST_CASE(unset_custom_rate_and_count_are_saved_as_zero)
{
	// PV-022: the custom sample rate and count were left uninitialised but
	// written to the settings. Build the signal in memory that is not zero
	// so that a missing initialisation shows.
	DemoSession d(0, 1);
	alignas(MathSignal) unsigned char storage[sizeof(MathSignal)];
	memset(storage, 0xA5, sizeof(storage));
	MathSignal* math = new (storage) MathSignal(d.session);

	QTemporaryDir dir;
	QSettings saved(dir.filePath("math.ini"), QSettings::IniFormat);
	math->save_settings(saved);
	math->~MathSignal();

	BOOST_CHECK_EQUAL(saved.value("custom_sample_rate").toULongLong(), 0U);
	BOOST_CHECK_EQUAL(saved.value("custom_sample_count").toULongLong(), 0U);
}

BOOST_AUTO_TEST_CASE(expression_restarts_never_hang)
{
	// Each new expression stops the worker, often before it reaches its
	// wait for a sample rate; a lost stop would hang join() here.
	DemoSession d(0, 1);
	d.session.set_device(d.device);
	MathSignal math(d.session);
	for (int i = 0; i < 500; i++)
		math.set_expression((i % 2) ? "A0 * 2" : "A0");
	BOOST_CHECK_EQUAL(math.get_error_message(), QString());
}

BOOST_AUTO_TEST_SUITE_END()
