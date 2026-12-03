/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2015 Jens Steinhauser <jens.steinhauser@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#include "timestampspinbox.hpp"

#include <QLineEdit>
#include <QRegularExpression>

namespace pv {
namespace widgets {

namespace {

// The largest power of ten a typed time may have, either way; yocto and
// yotta are 24, so this leaves room for a mantissa written with an exponent
const int MaxExponent = 30;

// Returns the power of ten that an SI prefix character stands for.
int prefix_exponent(QChar prefix)
{
	static const QString prefixes = QString("yzafpn%1m").arg(QChar(0x03BC));

	// Accept the Latin micro sign that keyboards type and plain u for the
	// Greek mu that PulseView prints
	if ((prefix == 'u') || (prefix == QChar(0x00B5)))
		prefix = QChar(0x03BC);

	const int below = prefixes.indexOf(prefix);
	if (below >= 0)
		return 3 * (below - prefixes.size());

	const int above = QString("kMGTPEZY").indexOf(prefix);
	return (above >= 0) ? 3 * (above + 1) : 0;
}

}  // namespace

TimestampSpinBox::TimestampSpinBox(QWidget* parent)
	: QAbstractSpinBox(parent)
	, precision_(9)
	, stepsize_("1e-6")
{
	connect(this, SIGNAL(editingFinished()), this, SLOT(on_editingFinished()));
	connect(lineEdit(), SIGNAL(editingFinished()), this, SLOT(on_editingFinished()));

	updateEdit();
}

void TimestampSpinBox::stepBy(int steps)
{
	setValue(value_ + steps * stepsize_);
}

QAbstractSpinBox::StepEnabled TimestampSpinBox::stepEnabled() const
{
	return QAbstractSpinBox::StepUpEnabled | QAbstractSpinBox::StepDownEnabled;
}

unsigned TimestampSpinBox::precision() const
{
	return precision_;
}

void TimestampSpinBox::setPrecision(unsigned precision)
{
	precision_ = precision;
	updateEdit();
}

const pv::util::Timestamp& TimestampSpinBox::singleStep() const
{
	return stepsize_;
}

void TimestampSpinBox::setSingleStep(const pv::util::Timestamp& step)
{
	stepsize_ = step;
}

const pv::util::Timestamp& TimestampSpinBox::value() const
{
	return value_;
}

QSize TimestampSpinBox::minimumSizeHint() const
{
	const QFontMetrics fm(fontMetrics());
	const int l = round(value_).str().size() + precision_ + 10;
	const int w = util::text_width(fm, QString(l, '0'));
	const int h = lineEdit()->minimumSizeHint().height();
	return QSize(w, h);
}

void TimestampSpinBox::setValue(const pv::util::Timestamp& val)
{
	if (val == value_)
		return;

	value_ = val;
	updateEdit();
	valueChanged(value_);
}

void TimestampSpinBox::on_editingFinished()
{
	// The whole text must be a number with an optional exponent, followed
	// by an optional SI prefix and an optional unit "s", e.g. "+1.5 ms",
	// "2e-3" or "20 n". Captures: sign, mantissa, exponent, prefix.
	static const QRegularExpression re(QString(
		R"(^\s*([-+]?)\s*([0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE]([-+]?[0-9]+))?)"
		R"(\s*([yzafpnu%1%2mkMGTPEZY]?)s?\s*$)").arg(QChar(0x03BC)).arg(QChar(0x00B5)));

	const QRegularExpressionMatch match = re.match(text());

	if (!match.hasMatch()) {
		// replace the malformed entered string with the old value
		updateEdit();
		return;
	}

	QString mantissa = match.captured(2);
	if (mantissa.startsWith('.'))
		mantissa.prepend('0');
	if (mantissa.endsWith('.'))
		mantissa.append('0');

	// 64 bits, so that adding the prefix to any int exponent cannot overflow
	bool ok = true;
	qint64 exponent = match.captured(3).isEmpty() ? 0 : match.captured(3).toInt(&ok);
	if (!match.captured(4).isEmpty())
		exponent += prefix_exponent(match.captured(4).at(0));

	// An exponent that does not fit, or a power of ten beyond MaxExponent
	// either way, keeps the old value like any other malformed input
	if (!ok || (exponent < -MaxExponent) || (exponent > MaxExponent)) {
		updateEdit();
		return;
	}

	// Build the value in decimal so that it is exact
	const QString str = match.captured(1) + mantissa + "e" + QString::number(exponent);
	setValue(pv::util::Timestamp(str.toStdString()));
}

void TimestampSpinBox::updateEdit()
{
	QString newtext = pv::util::format_time_si(
		value_, pv::util::SIPrefix::none, precision_);
	const QSignalBlocker blocker(lineEdit());
	// Keep cursor position
	int cursor = lineEdit()->cursorPosition();
	lineEdit()->setText(newtext);
	lineEdit()->setCursorPosition(cursor);
}

}  // namespace widgets
}  // namespace pv
