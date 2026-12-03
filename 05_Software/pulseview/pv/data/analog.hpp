/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#ifndef PULSEVIEW_PV_DATA_ANALOG_HPP
#define PULSEVIEW_PV_DATA_ANALOG_HPP

#include "signaldata.hpp"

#include <deque>
#include <memory>

#include <QObject>
#include "pv/data/segment.hpp"

using std::deque;
using std::shared_ptr;
using std::vector;

namespace sigrok {
class Quantity;
class QuantityFlag;
class Unit;
}

namespace pv {
namespace data {

class AnalogSegment;

class Analog : public SignalData
{
	Q_OBJECT

public:
	Analog();

	void push_segment(shared_ptr<AnalogSegment> &segment);

	const deque< shared_ptr<AnalogSegment> >& analog_segments() const;

	vector< shared_ptr<Segment> > segments() const;

	uint32_t get_segment_count() const;

	void clear();

	void set_samplerate(double value);

	double get_samplerate() const;

	uint64_t max_sample_count() const;

	/**
	 * Records what the samples measure, as reported by the device.
	 */
	void set_quantity(const sigrok::Quantity *mq, const sigrok::Unit *unit,
		const vector<const sigrok::QuantityFlag*> &mq_flags);

	/**
	 * The measured quantity, unit and flags of the samples. Quantity and
	 * unit are nullptr if the device never reported them.
	 */
	const sigrok::Quantity* quantity() const;
	const sigrok::Unit* unit() const;
	vector<const sigrok::QuantityFlag*> quantity_flags() const;

	void notify_samples_added(shared_ptr<Segment> segment, uint64_t start_sample,
		uint64_t end_sample);

	void notify_min_max_changed(float min, float max);

Q_SIGNALS:
	void samples_cleared();

	void samples_added(SharedPtrToSegment segment, uint64_t start_sample,
		uint64_t end_sample);

	void min_max_changed(float min, float max);

private Q_SLOTS:
	void on_segment_completed();

private:
	double samplerate_;
	deque< shared_ptr<AnalogSegment> > segments_;

	const sigrok::Quantity *mq_;
	const sigrok::Unit *unit_;
	vector<const sigrok::QuantityFlag*> mq_flags_;
};

} // namespace data
} // namespace pv

#endif // PULSEVIEW_PV_DATA_ANALOG_HPP
