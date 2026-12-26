#include <doctest/doctest.h>

#include "engine/ui/navigation.h"
#include "engine/math/rectanglef.h"
#include "tests/ui/stub_widget.h"

#include <limits>
#include <vector>

using labrador::Direction;
using labrador::nearest_in_direction;
using labrador::RectangleF;

namespace
{
	// A menu column, the shape a hand-written adjacency table would
	// otherwise describe: a left-aligned column of three rows, 100 tall, 40
	// apart.
	std::vector<RectangleF> column()
	{
		return {
			RectangleF(100.0f, 0.0f, 300.0f, 100.0f),    // 0: top
			RectangleF(100.0f, 140.0f, 300.0f, 100.0f),  // 1: middle
			RectangleF(100.0f, 280.0f, 300.0f, 100.0f),  // 2: bottom
		};
	}

	// Two columns of two, for the cases a column cannot express.
	std::vector<RectangleF> grid()
	{
		return {
			RectangleF(0.0f, 0.0f, 100.0f, 100.0f),      // 0: top-left
			RectangleF(200.0f, 0.0f, 100.0f, 100.0f),    // 1: top-right
			RectangleF(0.0f, 200.0f, 100.0f, 100.0f),    // 2: bottom-left
			RectangleF(200.0f, 200.0f, 100.0f, 100.0f),  // 3: bottom-right
		};
	}
}

TEST_CASE("a column navigates down and up")
{
	const std::vector<RectangleF> rows = column();

	CHECK(nearest_in_direction(rows[0], Direction::down, rows) == 1);
	CHECK(nearest_in_direction(rows[1], Direction::down, rows) == 2);
	CHECK(nearest_in_direction(rows[2], Direction::up, rows) == 1);
	CHECK(nearest_in_direction(rows[1], Direction::up, rows) == 0);
}

TEST_CASE("a column wraps at both ends, which is what every page does by hand")
{
	const std::vector<RectangleF> rows = column();

	CHECK(nearest_in_direction(rows[2], Direction::down, rows) == 0);
	CHECK(nearest_in_direction(rows[0], Direction::up, rows) == 2);
}

TEST_CASE("wrap can be declined, and then the ends are ends")
{
	const std::vector<RectangleF> rows = column();

	CHECK(nearest_in_direction(rows[2], Direction::down, rows, false) == -1);
	CHECK(nearest_in_direction(rows[0], Direction::up, rows, false) == -1);
	CHECK(nearest_in_direction(rows[0], Direction::down, rows, false) == 1);
}

TEST_CASE("left and right in a column find nothing, and do not wrap into it")
{
	// Every row shares a centre x, so nothing is strictly left or right of
	// anything. The wrap branch must not answer here either: pressing left in
	// a vertical menu should do nothing, not jump.
	const std::vector<RectangleF> rows = column();

	CHECK(nearest_in_direction(rows[1], Direction::left, rows) == -1);
	CHECK(nearest_in_direction(rows[1], Direction::right, rows) == -1);
}

TEST_CASE("a ragged-right column still has no left or right")
{
	// The mode-select page: left-aligned labels of wildly different widths.
	// Their centres are nowhere near each other, so a centre-based walk sends
	// "right" from Standard to Team Deathmatch one row down. Menus do not do
	// that.
	const std::vector<RectangleF> rows = {
		RectangleF(150.0f, 400.0f, 220.0f, 60.0f),  // 0: "Standard"
		RectangleF(150.0f, 500.0f, 480.0f, 60.0f),  // 1: "Team Deathmatch"
		RectangleF(150.0f, 600.0f, 330.0f, 60.0f),  // 2: "Deathmatch"
		RectangleF(150.0f, 700.0f, 210.0f, 60.0f),  // 3: "Practice"
		RectangleF(150.0f, 800.0f, 120.0f, 60.0f),  // 4: "Back"
	};

	CHECK(nearest_in_direction(rows[0], Direction::right, rows) == -1);
	CHECK(nearest_in_direction(rows[0], Direction::left, rows) == -1);
	CHECK(nearest_in_direction(rows[4], Direction::right, rows) == -1);

	// Up and down are unaffected by the ragged edge.
	CHECK(nearest_in_direction(rows[0], Direction::down, rows) == 1);
	CHECK(nearest_in_direction(rows[4], Direction::down, rows) == 0);
	CHECK(nearest_in_direction(rows[0], Direction::up, rows) == 4);
}

TEST_CASE("rows that overlap slightly still navigate")
{
	// The end-of-match menu spaces its rows 85 apart in a 48pt font. If that
	// font's line spacing comes out at 95, every row overlaps its neighbour by
	// 10 - and a rule that demanded a clean gap would stop the menu dead
	// rather than degrade. Half the smaller box is the margin.
	const std::vector<RectangleF> rows = {
		RectangleF(700.0f, 230.0f, 400.0f, 95.0f),
		RectangleF(700.0f, 315.0f, 400.0f, 95.0f),
		RectangleF(700.0f, 400.0f, 400.0f, 95.0f),
	};

	CHECK(nearest_in_direction(rows[0], Direction::down, rows) == 1);
	CHECK(nearest_in_direction(rows[1], Direction::down, rows) == 2);
	CHECK(nearest_in_direction(rows[2], Direction::down, rows) == 0);
	CHECK(nearest_in_direction(rows[0], Direction::up, rows) == 2);

	// Still no sideways movement: the rows overlap completely in x.
	CHECK(nearest_in_direction(rows[1], Direction::left, rows) == -1);
	CHECK(nearest_in_direction(rows[1], Direction::right, rows) == -1);
}

TEST_CASE("a grid goes down, not down-and-across")
{
	const std::vector<RectangleF> cells = grid();

	CHECK(nearest_in_direction(cells[0], Direction::down, cells) == 2);
	CHECK(nearest_in_direction(cells[1], Direction::down, cells) == 3);
	CHECK(nearest_in_direction(cells[0], Direction::right, cells) == 1);
	CHECK(nearest_in_direction(cells[3], Direction::left, cells) == 2);
}

TEST_CASE("the nearest wins, not the first declared")
{
	// Deliberately out of visual order: index 0 is the bottom row.
	const std::vector<RectangleF> rows = {
		RectangleF(0.0f, 400.0f, 100.0f, 100.0f),
		RectangleF(0.0f, 0.0f, 100.0f, 100.0f),
		RectangleF(0.0f, 200.0f, 100.0f, 100.0f),
	};

	CHECK(nearest_in_direction(rows[1], Direction::down, rows) == 2);
	CHECK(nearest_in_direction(rows[2], Direction::down, rows) == 0);
	CHECK(nearest_in_direction(rows[0], Direction::up, rows) == 2);
}

TEST_CASE("Direction::none never moves")
{
	const std::vector<RectangleF> rows = column();

	CHECK(nearest_in_direction(rows[0], Direction::none, rows) == -1);
}

TEST_CASE("a widget is never its own answer")
{
	const std::vector<RectangleF> only = { RectangleF(0.0f, 0.0f, 10.0f, 10.0f) };

	CHECK(nearest_in_direction(only[0], Direction::down, only) == -1);
	CHECK(nearest_in_direction(only[0], Direction::up, only) == -1);
}

TEST_CASE("degenerate boxes are not navigable")
{
	// An empty container reports a zero box. Focus landing on one is a dead
	// end the player cannot see and cannot escape.
	const std::vector<RectangleF> rows = {
		RectangleF(0.0f, 0.0f, 100.0f, 100.0f),
		RectangleF(0.0f, 150.0f, 0.0f, 0.0f),
		RectangleF(0.0f, 300.0f, 100.0f, 100.0f),
	};

	CHECK(nearest_in_direction(rows[0], Direction::down, rows) == 2);
}

TEST_CASE("the widget overload walks the same way and excludes itself by pointer")
{
	StubWidget top(100.0f, 0.0f, 300.0f, 100.0f);
	StubWidget middle(100.0f, 140.0f, 300.0f, 100.0f);
	// Same box as `top`: the widget overload excludes `top` by pointer, and
	// under the edge-gap rule an identical box is non-navigable either way.
	StubWidget twin(100.0f, 0.0f, 300.0f, 100.0f);

	const std::vector<labrador::UiWidget*> widgets = { &top, &middle, &twin };

	CHECK(nearest_in_direction(top, Direction::down, widgets) == &middle);
	CHECK(nearest_in_direction(middle, Direction::up, { &top, &twin }) == &top);
	CHECK(nearest_in_direction(top, Direction::down, { &top }) == nullptr);
}

TEST_CASE("null entries in the widget list are skipped, not dereferenced")
{
	StubWidget top(0.0f, 0.0f, 100.0f, 100.0f);
	StubWidget bottom(0.0f, 200.0f, 100.0f, 100.0f);

	const std::vector<labrador::UiWidget*> widgets = { &top, nullptr, &bottom };

	CHECK(nearest_in_direction(top, Direction::down, widgets) == &bottom);
}

namespace
{
	struct NavigationTie
	{
		Direction direction;
		Direction reverse;
		RectangleF first;
		RectangleF second;
	};

	// Each pair has the same edge gap and the same centre distance across
	// travel, on opposite sides of the origin's line of travel.
	std::vector<NavigationTie> symmetric_ties()
	{
		return {
			{ Direction::down, Direction::up,
				RectangleF(-20.0f, 20.0f, 10.0f, 10.0f),
				RectangleF(20.0f, 20.0f, 10.0f, 10.0f) },
			{ Direction::up, Direction::down,
				RectangleF(-20.0f, -20.0f, 10.0f, 10.0f),
				RectangleF(20.0f, -20.0f, 10.0f, 10.0f) },
			{ Direction::right, Direction::left,
				RectangleF(20.0f, -20.0f, 10.0f, 10.0f),
				RectangleF(20.0f, 20.0f, 10.0f, 10.0f) },
			{ Direction::left, Direction::right,
				RectangleF(-20.0f, -20.0f, 10.0f, 10.0f),
				RectangleF(-20.0f, 20.0f, 10.0f, 10.0f) },
		};
	}
}

TEST_CASE("exact directional ties keep the first candidate")
{
	const RectangleF from(0.0f, 0.0f, 10.0f, 10.0f);
	const std::vector<NavigationTie> ties = symmetric_ties();
	for (const NavigationTie& tie : ties)
	{
		CAPTURE(static_cast<int>(tie.direction));
		const std::vector<RectangleF> first_then_second = { tie.first, tie.second };
		const std::vector<RectangleF> second_then_first = { tie.second, tie.first };
		CHECK(nearest_in_direction(from, tie.direction, first_then_second, false) == 0);
		CHECK(nearest_in_direction(from, tie.direction, second_then_first, false) == 0);
	}
}

TEST_CASE("exact wrap ties keep the first candidate")
{
	const RectangleF from(0.0f, 0.0f, 10.0f, 10.0f);
	const std::vector<NavigationTie> ties = symmetric_ties();
	for (const NavigationTie& tie : ties)
	{
		CAPTURE(static_cast<int>(tie.reverse));
		const std::vector<RectangleF> first_then_second = { tie.first, tie.second };
		const std::vector<RectangleF> second_then_first = { tie.second, tie.first };
		CHECK(nearest_in_direction(from, tie.reverse, first_then_second, false) == -1);
		CHECK(nearest_in_direction(from, tie.reverse, first_then_second, true) == 0);
		CHECK(nearest_in_direction(from, tie.reverse, second_then_first, true) == 0);
	}
}

TEST_CASE("widget ties preserve supplied order past null and self entries")
{
	StubWidget from(0.0f, 0.0f, 10.0f, 10.0f);
	StubWidget left(-20.0f, 20.0f, 10.0f, 10.0f);
	StubWidget right(20.0f, 20.0f, 10.0f, 10.0f);
	const std::vector<labrador::UiWidget*> left_first = { nullptr, &from, &left, &right };
	const std::vector<labrador::UiWidget*> right_first = { &from, &right, nullptr, &left };

	CHECK(nearest_in_direction(from, Direction::down, left_first, false) == &left);
	CHECK(nearest_in_direction(from, Direction::down, right_first, false) == &right);
	CHECK(nearest_in_direction(from, Direction::up, left_first, true) == &left);
	CHECK(nearest_in_direction(from, Direction::up, right_first, true) == &right);
	CHECK(nearest_in_direction(from, Direction::up, left_first, false) == nullptr);
	CHECK(nearest_in_direction(from, Direction::up, right_first, false) == nullptr);
}

TEST_CASE("nearest_in_direction skips non-finite boxes and returns -1 for non-finite origin")
{
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const RectangleF from(0.0f, 0.0f, 10.0f, 10.0f);
	const std::vector<RectangleF> candidates = {
		RectangleF(20.0f, nan, 10.0f, 10.0f),
		RectangleF(20.0f, 0.0f, 10.0f, 10.0f),
	};
	CHECK(nearest_in_direction(from, Direction::right, candidates, false) == 1);
	CHECK(nearest_in_direction(RectangleF(nan, 0.0f, 10.0f, 10.0f), Direction::right, candidates, false) == -1);
}

TEST_CASE("navigation keeps the same column within forward gap tie tolerance")
{
	// Mixed-height descenders: row below in the same column is 1.5 px further
	// ahead than a row in a neighboring column; tolerance keeps vertical focus
	// aligned in the same column.
	const RectangleF from(100.0f, 0.0f, 100.0f, 20.0f);
	const std::vector<RectangleF> candidates = {
		RectangleF(300.0f, 40.0f, 100.0f, 20.0f),   // gap = 20.0, cross = 200
		RectangleF(100.0f, 41.5f, 100.0f, 20.0f),   // gap = 21.5, cross = 0
	};
	CHECK(nearest_in_direction(from, Direction::down, candidates, false) == 1);
}

TEST_CASE("navigation gap tie tolerance band is anchored globally and order-independent")
{
	const RectangleF from(100.0f, 0.0f, 100.0f, 20.0f);
	const RectangleF a(200.0f, 40.0f, 100.0f, 20.0f);   // gap = 20.0, cross = 100
	const RectangleF b(150.0f, 41.5f, 100.0f, 20.0f);   // gap = 21.5, cross = 50
	const RectangleF c(100.0f, 43.0f, 100.0f, 20.0f);   // gap = 23.0, cross = 0 (> 20.0 + 2.0)

	const std::vector<RectangleF> forward_order = { a, b, c };
	const std::vector<RectangleF> reverse_order = { c, b, a };
	// Global min_ahead = 20.0; only a and b are within [20.0, 22.0], so b wins in both orders.
	CHECK(nearest_in_direction(from, Direction::down, forward_order, false) == 1);
	CHECK(nearest_in_direction(from, Direction::down, reverse_order, false) == 1);
}
