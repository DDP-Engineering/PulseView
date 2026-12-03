// Characterizes REQ-FUNC-942d691f: pv::MetadataObjManager creates objects, stores values and notifies observers.

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <QSettings>
#include <QTemporaryDir>

#include "pv/metadata_obj.hpp"
#include "test/test.hpp"

using pv::MetadataObject;
using pv::MetadataObjManager;
using pv::MetadataObjObserverInterface;
using std::string;
using std::vector;

namespace {

struct Recorder : public MetadataObjObserverInterface
{
	void on_metadata_object_created(MetadataObject* obj) override
	{
		events.push_back("created " + std::to_string(obj->id()));
	}

	void on_metadata_object_deleted(MetadataObject* obj) override
	{
		events.push_back("deleted " + std::to_string(obj->id()));
	}

	void on_metadata_object_changed(MetadataObject* obj,
		pv::MetadataValueType value_type) override
	{
		events.push_back("changed " + std::to_string(obj->id()) + " " +
			std::to_string((int)value_type));
	}

	vector<string> events;
};

}  // namespace

BOOST_AUTO_TEST_SUITE(MetadataObjTest)

BOOST_AUTO_TEST_CASE(type_and_value_names)
{
	BOOST_CHECK_EQUAL(string(pv::MetadataObjectNames[pv::MetadataObjMainViewRange]),
		"main_view_range");
	BOOST_CHECK_EQUAL(string(pv::MetadataObjectNames[pv::MetadataObjSelection]),
		"selection");
	BOOST_CHECK_EQUAL(string(pv::MetadataObjectNames[pv::MetadataObjTimeMarker]),
		"time_marker");
	BOOST_CHECK_EQUAL(string(pv::MetadataObjectNames[pv::MetadataObjMousePos]),
		"mouse_pos");
	BOOST_CHECK_EQUAL(string(pv::MetadataValueNames[pv::MetadataValueStartSample]),
		"start_sample");
	BOOST_CHECK_EQUAL(string(pv::MetadataValueNames[pv::MetadataValueEndSample]),
		"end_sample");
	BOOST_CHECK_EQUAL(string(pv::MetadataValueNames[pv::MetadataValueText]),
		"text");
}

BOOST_AUTO_TEST_CASE(observers_see_create_change_and_delete)
{
	MetadataObjManager manager;
	Recorder recorder;
	manager.add_observer(&recorder);

	MetadataObject* range = manager.create_object(pv::MetadataObjMainViewRange);
	MetadataObject* mouse = manager.create_object(pv::MetadataObjMousePos);
	BOOST_CHECK_EQUAL(range->id(), 0U);
	BOOST_CHECK_EQUAL(mouse->id(), 1U);
	BOOST_CHECK_EQUAL(mouse->type(), pv::MetadataObjMousePos);

	range->set_value(pv::MetadataValueStartSample, QVariant((qlonglong)100));
	range->set_value(pv::MetadataValueEndSample, QVariant((qlonglong)900));
	mouse->set_value(pv::MetadataValueText, QString("hover"));

	BOOST_CHECK_EQUAL(range->value(pv::MetadataValueStartSample).toLongLong(), 100);
	BOOST_CHECK_EQUAL(range->value(pv::MetadataValueEndSample).toLongLong(), 900);
	BOOST_CHECK(!range->value(pv::MetadataValueText).isValid());
	BOOST_CHECK(manager.find_object_by_type(pv::MetadataObjMousePos) == mouse);
	BOOST_CHECK(manager.find_object_by_type(pv::MetadataObjSelection) == nullptr);
	BOOST_CHECK(manager.object(0) == range);

	manager.delete_object(1);
	BOOST_CHECK(manager.find_object_by_type(pv::MetadataObjMousePos) == nullptr);

	const vector<string> expected = {"created 0", "created 1", "changed 0 0",
		"changed 0 1", "changed 1 2", "deleted 1"};
	BOOST_CHECK(recorder.events == expected);
}

BOOST_AUTO_TEST_CASE(removed_observer_is_no_longer_called)
{
	MetadataObjManager manager;
	Recorder kept, removed;
	manager.add_observer(&kept);
	manager.add_observer(&removed);
	manager.remove_observer(&removed);

	manager.create_object(pv::MetadataObjTimeMarker);
	BOOST_CHECK_EQUAL(kept.events.size(), 1U);
	BOOST_CHECK(removed.events.empty());
}

BOOST_AUTO_TEST_CASE(ids_stay_unique_and_found_after_delete)
{
	// PV-006: ids were list positions, so after a delete object(id) and
	// delete_object(id) hit the wrong object and ids were handed out twice.
	MetadataObjManager manager;
	MetadataObject* first = manager.create_object(pv::MetadataObjTimeMarker);
	MetadataObject* second = manager.create_object(pv::MetadataObjTimeMarker);
	MetadataObject* third = manager.create_object(pv::MetadataObjTimeMarker);
	BOOST_REQUIRE_EQUAL(first->id(), 0U);
	BOOST_REQUIRE_EQUAL(third->id(), 2U);
	third->set_value(pv::MetadataValueText, QString("third"));

	manager.delete_object(second->id());

	// The other objects keep their ids and addresses.
	BOOST_CHECK(manager.object(0) == first);
	BOOST_CHECK(manager.object(2) == third);
	BOOST_CHECK_EQUAL(third->id(), 2U);
	BOOST_CHECK_EQUAL(third->value(pv::MetadataValueText).toString(), QString("third"));
	BOOST_CHECK(manager.object(1) == nullptr);

	// A new object never reuses an id.
	MetadataObject* next = manager.create_object(pv::MetadataObjSelection);
	BOOST_CHECK_EQUAL(next->id(), 3U);

	// Deleting by id removes that object only; an unknown id is ignored.
	manager.delete_object(0);
	manager.delete_object(1);
	BOOST_CHECK(manager.object(0) == nullptr);
	BOOST_CHECK(manager.object(2) == third);
	BOOST_CHECK(manager.object(3) == next);
}

BOOST_AUTO_TEST_CASE(save_and_restore_write_nothing)
{
	QTemporaryDir dir;
	QSettings settings(dir.filePath("meta.ini"), QSettings::IniFormat);

	MetadataObjManager manager;
	manager.create_object(pv::MetadataObjTimeMarker)->set_value(
		pv::MetadataValueText, QString("A"));
	manager.save_objects(settings);
	BOOST_CHECK(settings.allKeys().isEmpty());
}

BOOST_AUTO_TEST_SUITE_END()
