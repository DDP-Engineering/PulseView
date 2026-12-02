// Characterizes REQ-FUNC-3fcae477, REQ-UX-a155958b, REQ-DATA-b26bdd59, REQ-FUNC-23430f6d, REQ-FUNC-b0953018 and REQ-FUNC-95f792a6: pv::data::SignalBase.

#include <cstdint>
#include <memory>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <QColor>
#include <QSettings>
#include <QTemporaryDir>

#include <libsigrokcxx/libsigrokcxx.hpp>

#include "pv/data/analog.hpp"
#include "pv/data/analogsegment.hpp"
#include "pv/data/logic.hpp"
#include "pv/data/logicsegment.hpp"
#include "pv/data/signalbase.hpp"
#include "test/fixture.hpp"
#include "test/test.hpp"

using pv::data::Analog;
using pv::data::AnalogSegment;
using pv::data::Logic;
using pv::data::LogicSegment;
using pv::data::SignalBase;
using pv::data::SignalGroup;
using std::make_shared;
using std::shared_ptr;
using std::vector;

namespace {

shared_ptr<sigrok::Channel> channel_named(
	const shared_ptr<sigrok::HardwareDevice>& device, const std::string& name)
{
	for (const auto& channel : device->channels())
		if (channel->name() == name)
			return channel;
	BOOST_FAIL("demo channel not found: " + name);
	return nullptr;
}

shared_ptr<SignalBase> analog_signal()
{
	auto signal = make_shared<SignalBase>(nullptr, SignalBase::AnalogChannel);
	signal->set_data(make_shared<Analog>());
	return signal;
}

vector<double> thresholds(const SignalBase& signal, SignalBase::ConversionType type)
{
	return signal.get_conversion_thresholds(type);
}

// Fills one complete analog segment and converts it to logic.
shared_ptr<LogicSegment> convert(SignalBase& signal,
	SignalBase::ConversionType type, int preset, const vector<float>& samples)
{
	shared_ptr<Analog> analog = signal.analog_data();
	auto segment = make_shared<AnalogSegment>(*analog, 0, 1000000);
	analog->push_segment(segment);
	segment->append_interleaved_samples(samples.data(), samples.size(), 1);
	segment->set_complete();

	signal.set_conversion_preset((SignalBase::ConversionPreset)preset);
	signal.set_conversion_type(type);

	const bool done = test::wait_until([&]() {
		shared_ptr<Logic> logic = signal.logic_data();
		return logic && (logic->logic_segments().size() == 1) &&
			logic->logic_segments().front()->is_complete();
	});
	BOOST_REQUIRE(done);

	return signal.logic_data()->logic_segments().front();
}

vector<uint8_t> logic_bits(const shared_ptr<LogicSegment>& segment)
{
	vector<uint8_t> bits(segment->get_sample_count());
	segment->get_samples(0, bits.size(), bits.data());
	return bits;
}

vector<float> square_with_noise(size_t count)
{
	vector<float> samples(count);
	for (size_t i = 0; i < count; i++) {
		const bool high = (i / 700) % 2;
		const float noise = ((i * 37) % 11) * 0.12f - 0.6f;
		samples[i] = (high ? 3.0f : 0.2f) + noise;
	}
	return samples;
}

}  // namespace

BOOST_AUTO_TEST_SUITE(SignalBaseTest)

BOOST_AUTO_TEST_CASE(channel_signal_reads_and_writes_libsigrok_channel)
{
	auto device = test::scan_demo(8, 2);
	auto channel = channel_named(device, "D3");
	SignalBase signal(channel, SignalBase::LogicChannel);

	BOOST_CHECK(!signal.is_generated());
	BOOST_CHECK_EQUAL(signal.name(), QString("D3"));
	BOOST_CHECK_EQUAL(signal.internal_name(), QString("D3"));
	BOOST_CHECK_EQUAL(signal.index(), 3U);
	BOOST_CHECK_EQUAL(signal.logic_bit_index(), 3U);
	BOOST_CHECK_EQUAL(signal.display_name(), QString("D3"));
	BOOST_CHECK(signal.enabled());

	vector<bool> enabled_events;
	QObject::connect(&signal, &SignalBase::enabled_changed,
		[&](const bool& value) { enabled_events.push_back(value); });

	signal.set_name("CLK");
	BOOST_CHECK_EQUAL(channel->name(), std::string("CLK"));
	BOOST_CHECK_EQUAL(signal.name(), QString("CLK"));
	BOOST_CHECK_EQUAL(signal.internal_name(), QString("D3"));
	BOOST_CHECK_EQUAL(signal.display_name(), QString("CLK (D3)"));

	signal.set_enabled(false);
	BOOST_CHECK(!channel->enabled());
	BOOST_CHECK(!signal.enabled());
	BOOST_REQUIRE_EQUAL(enabled_events.size(), 1U);
	BOOST_CHECK(!enabled_events[0]);
}

BOOST_AUTO_TEST_CASE(analog_channel_has_no_logic_bit_index)
{
	auto device = test::scan_demo(8, 2);
	SignalBase signal(channel_named(device, "A1"), SignalBase::AnalogChannel);
	BOOST_CHECK_EQUAL(signal.index(), 9U);
	BOOST_CHECK_EQUAL(signal.logic_bit_index(), 0U);
}

BOOST_AUTO_TEST_CASE(generated_signal_keeps_own_name_and_is_always_enabled)
{
	SignalBase signal(nullptr, SignalBase::MathChannel);
	BOOST_CHECK(signal.is_generated());
	BOOST_CHECK(signal.enabled());

	signal.set_name("Sum");
	BOOST_CHECK_EQUAL(signal.name(), QString("Sum"));
	BOOST_CHECK_EQUAL(signal.display_name(), QString("Sum"));

	signal.set_enabled(false);
	BOOST_CHECK(signal.enabled());

	signal.set_internal_name("Math1");
	BOOST_CHECK_EQUAL(signal.display_name(), QString("Sum (Math1)"));
	signal.set_name("Math1");
	BOOST_CHECK_EQUAL(signal.display_name(), QString("Math1"));
}

BOOST_AUTO_TEST_CASE(default_colours_follow_channel_index_modulo_palette)
{
	auto device = test::scan_demo(16, 10);

	for (int i = 0; i < 16; i++) {
		const QString name = QString("D%1").arg(i);
		SignalBase signal(channel_named(device, name.toStdString()),
			SignalBase::LogicChannel);
		BOOST_CHECK_EQUAL(signal.color().rgba(),
			SignalBase::LogicSignalColors[i % 10].rgba());
	}

	// Analog channel indices continue after the logic channels.
	for (int i = 0; i < 10; i++) {
		const QString name = QString("A%1").arg(i);
		SignalBase signal(channel_named(device, name.toStdString()),
			SignalBase::AnalogChannel);
		BOOST_CHECK_EQUAL(signal.index(), 16U + i);
		BOOST_CHECK_EQUAL(signal.color().rgba(),
			SignalBase::AnalogSignalColors[(16 + i) % 8].rgba());
	}

	BOOST_CHECK_EQUAL(SignalBase(nullptr, SignalBase::AnalogChannel).color().rgba(),
		QColor(0xC4, 0xA0, 0x00).rgba());
	BOOST_CHECK(!SignalBase(nullptr, SignalBase::DecodeChannel).color().isValid());
}

BOOST_AUTO_TEST_CASE(background_colour_is_colour_with_eight_percent_alpha)
{
	SignalBase signal(nullptr, SignalBase::MathChannel);
	signal.set_color(QColor(10, 200, 30, 255));

	BOOST_CHECK_EQUAL(signal.bgcolor().rgba(), QColor(10, 200, 30, 20).rgba());
}

BOOST_AUTO_TEST_CASE(settings_round_trip)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("signal.ini"), QSettings::IniFormat);

	auto source = analog_signal();
	source->set_name("Probe");
	source->set_color(QColor(10, 20, 30, 40));
	source->set_conversion_option("threshold_value", 1.25);
	source->set_conversion_preset(SignalBase::NoPreset);
	source->set_conversion_type(SignalBase::A2LConversionByThreshold);
	source->save_settings(settings);

	BOOST_CHECK_EQUAL(settings.value("name").toString(), QString("Probe"));
	BOOST_CHECK(settings.value("enabled").toBool());
	BOOST_CHECK_EQUAL(settings.value("color").toUInt(), QColor(10, 20, 30, 40).rgba());
	BOOST_CHECK_EQUAL(settings.value("conversion_type").toInt(), 1);
	BOOST_CHECK_EQUAL(settings.value("conv_options").toInt(), 2);
	BOOST_CHECK_EQUAL(settings.value("conv_option0_key").toString(), QString("preset"));
	BOOST_CHECK_EQUAL(settings.value("conv_option0_value").toInt(), -1);
	BOOST_CHECK_EQUAL(settings.value("conv_option1_key").toString(),
		QString("threshold_value"));
	BOOST_CHECK_EQUAL(settings.value("conv_option1_value").toDouble(), 1.25);

	auto restored = analog_signal();
	restored->restore_settings(settings);
	BOOST_CHECK_EQUAL(restored->name(), QString("Probe"));
	BOOST_CHECK_EQUAL(restored->color().rgba(), QColor(10, 20, 30, 40).rgba());
	BOOST_CHECK_EQUAL(restored->get_conversion_type(),
		SignalBase::A2LConversionByThreshold);
	auto options = restored->get_conversion_options();
	BOOST_CHECK_EQUAL(options.size(), 2U);
	BOOST_CHECK_EQUAL(options["preset"].toInt(), -1);
	BOOST_CHECK_EQUAL(options["threshold_value"].toDouble(), 1.25);
	BOOST_CHECK_EQUAL(thresholds(*restored, SignalBase::A2LConversionByThreshold)[0], 1.25);
}

BOOST_AUTO_TEST_CASE(restore_accepts_qcolor_and_replaces_transparent_black)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("signal.ini"), QSettings::IniFormat);

	settings.setValue("color", QColor(1, 2, 3));
	SignalBase from_qcolor(nullptr, SignalBase::MathChannel);
	from_qcolor.restore_settings(settings);
	BOOST_CHECK_EQUAL(from_qcolor.color().rgba(), QColor(1, 2, 3).rgba());

	settings.setValue("color", QColor(0, 0, 0, 0).rgba());
	SignalBase transparent(nullptr, SignalBase::MathChannel);
	transparent.restore_settings(settings);
	BOOST_CHECK_EQUAL(transparent.color().rgba(), QColor(Qt::gray).rgba());

	SignalBase untouched(nullptr, SignalBase::MathChannel);
	untouched.set_name("Kept");
	QSettings empty(dir.filePath("empty.ini"), QSettings::IniFormat);
	untouched.restore_settings(empty);
	BOOST_CHECK_EQUAL(untouched.name(), QString("Kept"));
	BOOST_CHECK_EQUAL(untouched.get_conversion_type(), SignalBase::NoConversion);
}

BOOST_AUTO_TEST_CASE(threshold_presets)
{
	SignalBase signal(nullptr, SignalBase::AnalogChannel);
	const auto thr = SignalBase::A2LConversionByThreshold;

	BOOST_CHECK_EQUAL(signal.get_current_conversion_preset(), SignalBase::DynamicPreset);
	BOOST_CHECK(thresholds(signal, thr) == vector<double>({0}));

	const double expected[] = {0, 0.9, 1.8, 2.5, 1.5};
	for (int preset = 1; preset <= 4; preset++) {
		signal.set_conversion_preset((SignalBase::ConversionPreset)preset);
		BOOST_CHECK(thresholds(signal, thr) == vector<double>({expected[preset]}));
	}

	signal.set_conversion_preset(SignalBase::NoPreset);
	BOOST_CHECK(thresholds(signal, thr) == vector<double>({0}));
	signal.set_conversion_option("threshold_value", 3.3);
	BOOST_CHECK(thresholds(signal, thr) == vector<double>({3.3}));

	signal.set_conversion_preset((SignalBase::ConversionPreset)2);
	BOOST_CHECK(signal.get_conversion_thresholds(thr, true) == vector<double>({3.3}));
}

BOOST_AUTO_TEST_CASE(schmitt_trigger_presets)
{
	SignalBase signal(nullptr, SignalBase::AnalogChannel);
	const auto st = SignalBase::A2LConversionBySchmittTrigger;

	BOOST_CHECK(thresholds(signal, st) == vector<double>({0, 0}));

	const vector< vector<double> > expected = {
		{}, {0.3, 1.2}, {0.7, 2.5}, {1.3, 3.7}, {0.8, 2.0}};
	for (int preset = 1; preset <= 4; preset++) {
		signal.set_conversion_preset((SignalBase::ConversionPreset)preset);
		BOOST_CHECK(thresholds(signal, st) == expected[preset]);
	}

	signal.set_conversion_preset(SignalBase::NoPreset);
	signal.set_conversion_option("threshold_value_low", 1.0);
	signal.set_conversion_option("threshold_value_high", 2.0);
	BOOST_CHECK(thresholds(signal, st) == vector<double>({1.0, 2.0}));
}

BOOST_AUTO_TEST_CASE(presets_are_listed_for_the_active_conversion_only)
{
	auto signal = analog_signal();
	BOOST_CHECK(signal->get_conversion_presets().empty());

	signal->set_conversion_type(SignalBase::A2LConversionByThreshold);
	auto presets = signal->get_conversion_presets();
	BOOST_REQUIRE_EQUAL(presets.size(), 5U);
	BOOST_CHECK_EQUAL(presets[0].first, QString("Signal average"));
	BOOST_CHECK_EQUAL(presets[4].first, QString("1.5V (for TTL)"));

	signal->set_conversion_type(SignalBase::A2LConversionBySchmittTrigger);
	presets = signal->get_conversion_presets();
	BOOST_REQUIRE_EQUAL(presets.size(), 5U);
	BOOST_CHECK_EQUAL(presets[0].first, QString("Signal average +/- 15%"));
	BOOST_CHECK_EQUAL(presets[2].second, 2);
}

BOOST_AUTO_TEST_CASE(set_conversion_option_reports_change)
{
	SignalBase signal(nullptr, SignalBase::AnalogChannel);
	BOOST_CHECK(signal.set_conversion_option("threshold_value", 1.0));
	BOOST_CHECK(!signal.set_conversion_option("threshold_value", 1.0));
	BOOST_CHECK(signal.set_conversion_option("threshold_value", 2.0));
}

BOOST_AUTO_TEST_CASE(threshold_conversion_produces_one_bit_logic)
{
	auto signal = analog_signal();
	const vector<float> samples = square_with_noise(10000);

	BOOST_CHECK(!signal->logic_data());
	auto segment = convert(*signal, SignalBase::A2LConversionByThreshold, 2, samples);

	BOOST_CHECK_EQUAL(signal->logic_data()->num_channels(), 1U);
	BOOST_CHECK_EQUAL(segment->unit_size(), 1U);
	const vector<uint8_t> bits = logic_bits(segment);
	BOOST_REQUIRE_EQUAL(bits.size(), samples.size());
	for (size_t i = 0; i < samples.size(); i++)
		BOOST_CHECK_EQUAL(bits[i], (samples[i] >= 1.8f) ? 1 : 0);
}

BOOST_AUTO_TEST_CASE(schmitt_conversion_keeps_state_between_thresholds)
{
	auto signal = analog_signal();
	vector<float> samples(9000);
	for (size_t i = 0; i < samples.size(); i++)
		samples[i] = (float)((i * 7) % 33) * 0.1f;

	auto segment = convert(*signal, SignalBase::A2LConversionBySchmittTrigger, 2, samples);

	const vector<uint8_t> bits = logic_bits(segment);
	BOOST_REQUIRE_EQUAL(bits.size(), samples.size());
	uint8_t state = 0;
	for (size_t i = 0; i < samples.size(); i++) {
		if (samples[i] < 0.7f)
			state = 0;
		else if (samples[i] > 2.5f)
			state = 1;
		BOOST_CHECK_EQUAL(bits[i], state);
	}
}

BOOST_AUTO_TEST_CASE(average_preset_uses_converted_segment_range)
{
	auto signal = analog_signal();
	vector<float> samples(4096, -1.0f);
	for (size_t i = 0; i < samples.size(); i += 2)
		samples[i] = 3.0f;

	convert(*signal, SignalBase::A2LConversionByThreshold, 0, samples);
	BOOST_CHECK(signal->get_conversion_thresholds() == vector<double>({1.0}));
	const vector<double> schmitt = signal->get_conversion_thresholds(
		SignalBase::A2LConversionBySchmittTrigger);
	BOOST_REQUIRE_EQUAL(schmitt.size(), 2U);
	BOOST_CHECK_CLOSE(schmitt[0], 0.4, 1e-9);
	BOOST_CHECK_CLOSE(schmitt[1], 1.6, 1e-9);
}

BOOST_AUTO_TEST_CASE(disabling_conversion_drops_converted_logic)
{
	auto signal = analog_signal();
	int cleared = 0;
	QObject::connect(signal.get(), &SignalBase::samples_cleared, [&]() { cleared++; });

	convert(*signal, SignalBase::A2LConversionByThreshold, 1, vector<float>(100, 1.0f));
	signal->set_conversion_type(SignalBase::NoConversion);

	BOOST_CHECK(!signal->logic_data());
	BOOST_CHECK_GE(cleared, 1);
}

BOOST_AUTO_TEST_CASE(signal_group_membership)
{
	SignalGroup group("Logic");
	auto a = make_shared<SignalBase>(nullptr, SignalBase::LogicChannel);
	auto b = make_shared<SignalBase>(nullptr, SignalBase::LogicChannel);

	BOOST_CHECK_EQUAL(group.name(), QString("Logic"));
	group.append_signal(a);
	group.append_signal(nullptr);
	group.append_signal(b);
	BOOST_REQUIRE_EQUAL(group.signals().size(), 2U);
	BOOST_CHECK(group.signals()[0] == a);
	BOOST_CHECK(a->group() == &group);
	BOOST_CHECK(b->group() == &group);

	// Removing leaves the signal's group pointer in place.
	group.remove_signal(a);
	BOOST_REQUIRE_EQUAL(group.signals().size(), 1U);
	BOOST_CHECK(a->group() == &group);

	group.clear();
	BOOST_CHECK(group.signals().empty());
	BOOST_CHECK(b->group() == nullptr);
}

BOOST_AUTO_TEST_CASE(replaced_data_is_no_longer_forwarded)
{
	auto signal = analog_signal();
	shared_ptr<Analog> old_data = signal->analog_data();
	auto new_data = make_shared<Analog>();
	signal->set_data(new_data);

	int added = 0;
	QObject::connect(signal.get(), &SignalBase::samples_added,
		[&](uint64_t, uint64_t, uint64_t) { added++; });

	auto old_segment = make_shared<AnalogSegment>(*old_data, 0, 1000);
	old_data->notify_samples_added(old_segment, 0, 10);
	BOOST_CHECK_EQUAL(added, 0);

	auto new_segment = make_shared<AnalogSegment>(*new_data, 0, 1000);
	new_data->notify_samples_added(new_segment, 0, 10);
	BOOST_CHECK_EQUAL(added, 1);
}

BOOST_AUTO_TEST_CASE(conversion_restarts_without_input_never_hang)
{
	// Each type change stops the worker, often before it reaches its wait
	// for input; a lost stop would hang join() here.
	auto signal = analog_signal();
	for (int i = 0; i < 500; i++)
		signal->set_conversion_type((i % 2) ? SignalBase::A2LConversionBySchmittTrigger :
			SignalBase::A2LConversionByThreshold);
	signal->set_conversion_type(SignalBase::NoConversion);
	BOOST_CHECK(signal->analog_data()->analog_segments().empty());
}

BOOST_AUTO_TEST_SUITE_END()
