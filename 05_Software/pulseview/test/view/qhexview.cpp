// Tests QHexView::get_selection, the byte range that the binary decoder view
// saves.

#include <utility>

#include <boost/test/unit_test.hpp>

#include <QApplication>
#include <QKeyEvent>

#include "pv/views/decoder_binary/QHexView.hpp"

using pv::data::DecodeBinaryClass;
using std::make_pair;
using std::pair;
using std::size_t;

namespace {

struct HexView
{
	HexView()
	{
		data.decoder = nullptr;
		data.info = nullptr;
		data.chunks.push_back({{0x10, 0x11, 0x12, 0x13}, 0});
		data.chunks.push_back({{0x14, 0x15, 0x16, 0x17}, 100});
		view.set_data(&data);
		// The selection anchor is only set by a click or a move key.
		press(Qt::Key_Home, Qt::ControlModifier);
	}

	void press(Qt::Key key, Qt::KeyboardModifiers modifiers, int times = 1)
	{
		for (int i = 0; i < times; i++) {
			QKeyEvent event(QEvent::KeyPress, key, modifiers);
			QApplication::sendEvent(&view, &event);
		}
	}

	DecodeBinaryClass data;
	QHexView view;
};

}  // namespace

BOOST_AUTO_TEST_SUITE(QHexViewTest)

BOOST_AUTO_TEST_CASE(no_selection_means_all_data)
{
	HexView h;
	BOOST_CHECK((h.view.get_selection() == pair<size_t, size_t>(0, 8)));
}

BOOST_AUTO_TEST_CASE(selection_end_is_exclusive)
{
	// PV-042: the saved range held one byte more than the selection.
	HexView h;
	// Each Shift+Right extends the selection by one nibble.
	h.press(Qt::Key_Right, Qt::ShiftModifier, 4);
	BOOST_CHECK((h.view.get_selection() == pair<size_t, size_t>(0, 2)));

	h.press(Qt::Key_Right, Qt::ShiftModifier, 4);
	BOOST_CHECK((h.view.get_selection() == pair<size_t, size_t>(0, 4)));
}

BOOST_AUTO_TEST_CASE(partly_selected_byte_is_included)
{
	HexView h;
	// Three nibbles: the first byte and half of the second.
	h.press(Qt::Key_Right, Qt::ShiftModifier, 3);
	BOOST_CHECK((h.view.get_selection() == pair<size_t, size_t>(0, 2)));
}

BOOST_AUTO_TEST_CASE(select_all_covers_all_data)
{
	HexView h;
	h.press(Qt::Key_A, Qt::ControlModifier);
	BOOST_CHECK((h.view.get_selection() == pair<size_t, size_t>(0, 8)));
}

BOOST_AUTO_TEST_SUITE_END()
