// Tests pv::views::tabular_decoder::write_csv, the annotation table's CSV export.

#include <boost/test/unit_test.hpp>

#include <QStandardItemModel>
#include <QString>
#include <QTableView>
#include <QTextStream>

#include "pv/views/tabular_decoder/view.hpp"
#include "test/test.hpp"

using pv::views::tabular_decoder::SaveTypeCSVEscaped;
using pv::views::tabular_decoder::SaveTypeCSVQuoted;
using pv::views::tabular_decoder::write_csv;

namespace {

// A table like the annotation table: its last column is hidden.
struct Table
{
	Table() :
		model(2, 3)
	{
		model.setHorizontalHeaderLabels({"Sample", "Value", "End Sample"});
		for (int row = 0; row < 2; row++)
			for (int column = 0; column < 3; column++)
				model.setItem(row, column, new QStandardItem(
					QString("r%1c%2").arg(row).arg(column)));
		view.setModel(&model);
		view.horizontalHeader()->hideSection(2);
	}

	QString csv(unsigned int save_type)
	{
		QString result;
		QTextStream out(&result);
		write_csv(out, view.horizontalHeader(), &model,
			{model.index(0, 0), model.index(1, 0)}, save_type);
		out.flush();
		return result;
	}

	QStandardItemModel model;
	QTableView view;
};

}  // namespace

BOOST_AUTO_TEST_SUITE(TabularCsvTest)

BOOST_AUTO_TEST_CASE(hidden_last_column_leaves_no_trailing_separator)
{
	// PV-040: every line ended with a comma for the hidden column.
	Table t;
	BOOST_CHECK_EQUAL(t.csv(SaveTypeCSVQuoted),
		QString("\"Sample\",\"Value\"\r\n\"r0c0\",\"r0c1\"\r\n\"r1c0\",\"r1c1\"\r\n"));
	BOOST_CHECK_EQUAL(t.csv(SaveTypeCSVEscaped),
		QString("Sample,Value\r\nr0c0,r0c1\r\nr1c0,r1c1\r\n"));
}

BOOST_AUTO_TEST_CASE(columns_follow_visual_order_around_a_hidden_one)
{
	Table t;
	// Visual order: End Sample (hidden), Value, Sample.
	t.view.horizontalHeader()->moveSection(2, 0);
	t.view.horizontalHeader()->moveSection(2, 1);
	BOOST_CHECK_EQUAL(t.csv(SaveTypeCSVEscaped),
		QString("Value,Sample\r\nr0c1,r0c0\r\nr1c1,r1c0\r\n"));
}

BOOST_AUTO_TEST_SUITE_END()
