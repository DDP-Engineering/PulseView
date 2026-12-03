// Tests how pv::widgets::TimestampSpinBox reads the text the user typed.

#include <boost/test/unit_test.hpp>

#include <QLineEdit>
#include <QString>

#include "pv/util.hpp"
#include "pv/widgets/timestampspinbox.hpp"
#include "test/test.hpp"

using pv::util::Timestamp;
using pv::widgets::TimestampSpinBox;

namespace {

struct SpinBox
{
	SpinBox()
	{
		box.setValue(Timestamp(7));
	}

	// Types the text and finishes editing; returns the resulting value.
	Timestamp enter(const QString& text)
	{
		box.findChild<QLineEdit*>()->setText(text);
		Q_EMIT box.editingFinished();
		return box.value();
	}

	TimestampSpinBox box;
};

}  // namespace

BOOST_AUTO_TEST_SUITE(TimestampSpinBoxTest)

BOOST_AUTO_TEST_CASE(plain_numbers_are_seconds)
{
	SpinBox s;
	BOOST_CHECK(s.enter("250") == Timestamp(250));
	BOOST_CHECK(s.enter(" +2.5 s") == Timestamp("2.5"));
	BOOST_CHECK(s.enter("-0.125") == Timestamp("-0.125"));
}

BOOST_AUTO_TEST_CASE(si_prefix_scales_the_value)
{
	// PV-089: "1 ms" was read as 1 s.
	SpinBox s;
	BOOST_CHECK(s.enter("1 ms") == Timestamp("0.001"));
	BOOST_CHECK(s.enter("1.5ms") == Timestamp("0.0015"));
	BOOST_CHECK(s.enter("-3 us") == Timestamp("-0.000003"));
	BOOST_CHECK(s.enter(QString("-3 ") + QChar(0x03BC) + "s") == Timestamp("-0.000003"));
	BOOST_CHECK(s.enter("20 n") == Timestamp("0.00000002"));
	BOOST_CHECK(s.enter("2 ks") == Timestamp(2000));
	// The micro sign that keyboards type, not only the Greek mu.
	BOOST_CHECK(s.enter(QString("5 ") + QChar(0x00B5) + "s") == Timestamp("0.000005"));
}

BOOST_AUTO_TEST_CASE(exponent_is_honoured)
{
	// PV-089: "1e-3" was read as 1 s.
	SpinBox s;
	BOOST_CHECK(s.enter("1e-3") == Timestamp("0.001"));
	BOOST_CHECK(s.enter("2.5E2 ms") == Timestamp("0.25"));
	// Only the combined power of ten is bounded.
	BOOST_CHECK(s.enter("1e33 y") == Timestamp(1000000000));
}

BOOST_AUTO_TEST_CASE(malformed_text_keeps_the_old_value)
{
	// PV-089: trailing text was ignored, and on Qt 6 leading text was too.
	SpinBox s;
	BOOST_CHECK(s.enter("1 xs") == Timestamp(7));
	BOOST_CHECK(s.enter("abc 5") == Timestamp(7));
	BOOST_CHECK(s.enter("5 s 5") == Timestamp(7));
	BOOST_CHECK(s.enter("") == Timestamp(7));
}

BOOST_AUTO_TEST_CASE(out_of_range_exponent_keeps_the_old_value)
{
	SpinBox s;
	BOOST_CHECK(s.enter("1e99999999999") == Timestamp(7));
	BOOST_CHECK(s.enter("1e2147483647 k") == Timestamp(7));
	BOOST_CHECK(s.enter("1e31") == Timestamp(7));
	BOOST_CHECK(s.enter("1e-28 n") == Timestamp(7));
}

BOOST_AUTO_TEST_SUITE_END()
