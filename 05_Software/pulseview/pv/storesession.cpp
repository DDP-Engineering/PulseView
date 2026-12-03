/*
 * This file is part of the PulseView project.
 *
 * Copyright (C) 2014 Joel Holdsworth <joel@airwebreathe.org.uk>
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

#include <cassert>
#include <climits>
#include <cstdint>

#include "storesession.hpp"

#include <QSettings>

#include <pv/data/analog.hpp>
#include <pv/data/analogsegment.hpp>
#include <pv/data/logic.hpp>
#include <pv/data/logicsegment.hpp>
#include <pv/data/signalbase.hpp>
#include <pv/devicemanager.hpp>
#include <pv/devices/device.hpp>
#include <pv/globalsettings.hpp>
#include <pv/session.hpp>

#include <libsigrokcxx/libsigrokcxx.hpp>

using std::deque;
using std::ios_base;
using std::lock_guard;
using std::make_pair;
using std::map;
using std::max;
using std::min;
using std::mutex;
using std::pair;
using std::shared_ptr;
using std::string;
using std::vector;

using Glib::VariantBase;

using sigrok::ConfigKey;
using sigrok::Error;
using sigrok::OutputFormat;
using sigrok::OutputFlag;
using sigrok::Quantity;
using sigrok::QuantityFlag;
using sigrok::Unit;

namespace pv {

const size_t StoreSession::BlockSize = 10 * 1024 * 1024;

StoreSession::StoreSession(const string &file_name,
	const shared_ptr<OutputFormat> &output_format,
	const map<string, VariantBase> &options,
	const pair<uint64_t, uint64_t> sample_range,
	const Session &session) :
	file_name_(file_name),
	output_format_(output_format),
	options_(options),
	sample_range_(sample_range),
	session_(session),
	interrupt_(false),
	units_stored_(0),
	unit_count_(0)
{
}

StoreSession::~StoreSession()
{
	wait();
}

pair<int, int> StoreSession::progress() const
{
	return make_pair(units_stored_.load(), unit_count_.load());
}

const QString& StoreSession::error() const
{
	lock_guard<mutex> lock(mutex_);
	return error_;
}

bool StoreSession::start()
{
	const vector< shared_ptr<data::SignalBase> > sigs(session_.signalbases());

	// All logic channels share the same data segments, each analog channel
	// has its own segments
	deque< shared_ptr<data::LogicSegment> > lsegments;
	bool have_logic = false;
	vector< shared_ptr<data::SignalBase> > achannel_list;
	vector< deque< shared_ptr<data::AnalogSegment> > > asegment_lists;

	for (const shared_ptr<data::SignalBase>& signal : sigs) {
		if (!signal->enabled())
			continue;

		if (signal->type() == data::SignalBase::LogicChannel) {
			lsegments = signal->logic_data()->logic_segments();

			if (lsegments.empty()) {
				error_ = tr("Can't save logic channel without data.");
				return false;
			}

			have_logic = true;
		}

		if (signal->type() == data::SignalBase::AnalogChannel) {
			const deque< shared_ptr<data::AnalogSegment> > &asegments =
				signal->analog_data()->analog_segments();

			if (asegments.empty()) {
				error_ = tr("Can't save analog channel without data.");
				return false;
			}

			asegment_lists.push_back(asegments);
			achannel_list.push_back(signal);
		}
	}

	if (!have_logic && achannel_list.empty()) {
		error_ = tr("No channels enabled.");
		return false;
	}

	// Save every segment in turn, unless the user wants to export a certain
	// sample range, which refers to the first segment
	const bool save_all = (sample_range_.first == sample_range_.second);

	size_t segment_count = have_logic ? lsegments.size() : SIZE_MAX;
	for (const deque< shared_ptr<data::AnalogSegment> >& asegments : asegment_lists)
		segment_count = min(segment_count, asegments.size());
	if (!save_all)
		segment_count = 1;

	vector<Part> parts;
	sample_count_ = 0;

	for (size_t i = 0; i < segment_count; i++) {
		Part part;
		uint64_t available = UINT64_MAX;

		if (have_logic) {
			part.lsegment = lsegments[i];
			available = part.lsegment->get_sample_count();
		}

		for (const deque< shared_ptr<data::AnalogSegment> >& asegments : asegment_lists) {
			part.asegments.push_back(asegments[i]);
			available = min(available, asegments[i]->get_sample_count());
		}

		if (save_all) {
			part.start_sample = 0;
			part.sample_count = available;
		} else {
			const uint64_t first = min(sample_range_.first, sample_range_.second);
			const uint64_t last = max(sample_range_.first, sample_range_.second);

			// Make sure the sample range is valid
			if (first > available) {
				error_ = tr("Can't save range without sample data.");
				return false;
			}

			part.start_sample = first;
			part.sample_count = min(last, available) - first;
		}

		sample_count_ += part.sample_count;
		parts.push_back(part);
	}

	const uint64_t samplerate = have_logic ?
		parts.front().lsegment->samplerate() :
		parts.front().asegments.front()->samplerate();

	// Begin storing
	try {
		const auto context = session_.device_manager().context();
		auto device = session_.device()->device();

		map<string, Glib::VariantBase> options = options_;

		if (!output_format_->test_flag(OutputFlag::INTERNAL_IO_HANDLING)) {
			output_stream_.open(file_name_, ios_base::binary |
					ios_base::trunc | ios_base::out);

			if (!output_stream_.is_open()) {
				error_ = tr("Can't open %1 for writing.").arg(
					QString::fromStdString(file_name_));
				return false;
			}
		}

		output_ = output_format_->create_output(file_name_, device, options);
		auto meta = context->create_meta_packet(
			{{ConfigKey::SAMPLERATE, Glib::Variant<guint64>::create(samplerate)}});
		output_->receive(meta);

		auto header = context->create_header_packet(session_.get_acquisition_start_time());
		output_->receive(header);
	} catch (Error& error) {
		error_ = tr("Error while saving: ") + error.what();
		return false;
	}

	thread_ = std::thread(&StoreSession::store_proc, this, achannel_list, parts);

	// Save session setup if we're saving to srzip and the user wants it
	GlobalSettings settings;
	bool save_with_setup = settings.value(GlobalSettings::Key_General_SaveWithSetup).toBool();

	if ((output_format_->name() == "srzip") && (save_with_setup)) {
		QString setup_file_name = QString::fromStdString(file_name_);
		setup_file_name.truncate(setup_file_name.lastIndexOf('.'));
		setup_file_name.append(".pvs");

		QSettings settings_storage(setup_file_name, QSettings::IniFormat);
		session_.save_setup(settings_storage);
	}

	return true;
}

void StoreSession::wait()
{
	if (thread_.joinable())
		thread_.join();
}

void StoreSession::cancel()
{
	interrupt_ = true;
}

void StoreSession::store_proc(vector< shared_ptr<data::SignalBase> > achannel_list,
	vector<Part> parts)
{
	unsigned progress_scale = 0;

	int aunit_size = 0;
	int lunit_size = 0;
	unsigned int lsamples_per_block = INT_MAX;
	unsigned int asamples_per_block = INT_MAX;

	if (!parts.front().asegments.empty()) {
		// We assume all analog channels use the sample unit size
		aunit_size = parts.front().asegments.front()->unit_size();
		asamples_per_block = BlockSize / aunit_size;
	}
	if (parts.front().lsegment) {
		lunit_size = parts.front().lsegment->unit_size();
		lsamples_per_block = BlockSize / lunit_size;
	}

	// Qt needs the progress values to fit inside an int. If they would
	// not, scale the current and max values down until they do.
	while ((sample_count_ >> progress_scale) > INT_MAX)
		progress_scale++;

	unit_count_ = sample_count_ >> progress_scale;

	const unsigned int samples_per_block =
		min(asamples_per_block, lsamples_per_block);

	// Save each analog channel as what it measures; data whose device did
	// not say so is taken to be a voltage
	vector<const Quantity*> aquantities;
	vector<const Unit*> aunits;
	vector< vector<const QuantityFlag*> > aflags;
	for (const shared_ptr<data::SignalBase>& achannel : achannel_list) {
		const shared_ptr<data::Analog> adata = achannel->analog_data();
		aquantities.push_back(adata->quantity() ? adata->quantity() : Quantity::VOLTAGE);
		aunits.push_back(adata->unit() ? adata->unit() : Unit::VOLT);
		aflags.push_back(adata->quantity_flags());
	}

	const auto context = session_.device_manager().context();
	bool failed = false;

	for (const Part& part : parts) {
		uint64_t start_sample = part.start_sample;
		uint64_t part_left = part.sample_count;

		while (!interrupt_ && !failed && part_left) {
			progress_updated();

			const uint64_t packet_len =
				min((uint64_t)samples_per_block, part_left);

			try {
				for (unsigned int i = 0; i < achannel_list.size(); i++) {
					shared_ptr<sigrok::Channel> achannel = (achannel_list.at(i))->channel();
					shared_ptr<data::AnalogSegment> asegment = part.asegments.at(i);

					float *adata = new float[packet_len];
					asegment->get_samples(start_sample, start_sample + packet_len, adata);

					auto analog = context->create_analog_packet(
						vector<shared_ptr<sigrok::Channel> >{achannel},
						(float *)adata, packet_len,
						aquantities.at(i), aunits.at(i), aflags.at(i));
					const string adata_str = output_->receive(analog);

					if (output_stream_.is_open())
						output_stream_ << adata_str;

					delete[] adata;
				}

				if (part.lsegment) {
					const size_t data_size = packet_len * lunit_size;
					uint8_t* ldata = new uint8_t[data_size];
					part.lsegment->get_samples(start_sample, start_sample + packet_len, ldata);

					auto logic = context->create_logic_packet((void*)ldata, data_size, lunit_size);
					const string ldata_str = output_->receive(logic);

					if (output_stream_.is_open())
						output_stream_ << ldata_str;

					delete[] ldata;
				}
			} catch (Error& error) {
				lock_guard<mutex> lock(mutex_);
				error_ = tr("Error while saving: ") + error.what();
				failed = true;
				break;
			}

			part_left -= packet_len;
			start_sample += packet_len;
			sample_count_ -= packet_len;
			units_stored_ = unit_count_ - (sample_count_ >> progress_scale);
		}
	}

	try {
		auto dfend = context->create_end_packet();
		const string ldata_str = output_->receive(dfend);
		if (output_stream_.is_open())
			output_stream_ << ldata_str;
	} catch (Error& error) {
		lock_guard<mutex> lock(mutex_);
		error_ = tr("Error while saving: ") + error.what();
		failed = true;
	}

	// Writes to the file may only fail once its buffer is flushed
	if (output_stream_.is_open()) {
		output_stream_.close();
		if (output_stream_.fail() && !failed) {
			lock_guard<mutex> lock(mutex_);
			error_ = tr("Error while saving: the file could not be written.");
			failed = true;
		}
	}

	// Zeroing the progress variables indicates completion
	units_stored_ = unit_count_ = 0;

	if (!failed)
		store_successful();
	progress_updated();

	output_.reset();
}

}  // namespace pv
