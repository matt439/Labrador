#pragma once

#include "engine/input/direction.h"
#include "engine/math/rectanglef.h"

#include <vector>

namespace labrador
{
	class UiWidget;

	// `Direction` is engine/input/direction.h's and is included, not declared
	// here: the module that names a type is the module that produces it, and
	// what this header consumes is a pure direction with no device in it.
	//
	// That header is also where one comes from - stick_direction,
	// pad_direction and DirectionRepeat - so the deadzone, the quadrant test
	// and the hold-to-repeat a menu needs are one include away rather than
	// written by every client. ARCHITECTURE's module table has the dependency
	// this way round: `ui` may depend on `input`.

	// The widget a move in `direction` should land on, or nullptr if there is
	// nowhere to go.
	//
	// This is the whole of controller navigation, and it is arithmetic over
	// bounds(). Widget type and name do not affect the ranking. Geometry
	// decides the answer, with candidate order breaking exact ties. A per-screen
	// adjacency table written by hand - four if-chains per page, keyed by
	// std::string and compared every frame - is derivable from where the
	// widgets are, so no page has to keep one.
	//
	// The rule, in full, because T3 says a simple model still has exact
	// semantics:
	//
	//  1. A candidate is ahead if it clears `from` on the axis of travel - its
	//     trailing edge is at or past `from`'s leading one, give or take half
	//     of the smaller box, so rows that overlap slightly still navigate.
	//     Edges and not centres, and that is the whole of why: a left-aligned
	//     column
	//     of labels with different text lengths has a different centre x on
	//     every row, so a centre test makes "right" from "Standard" find "Team
	//     Deathmatch" one row down. By edges, nothing in that column clears
	//     another row's right edge and left/right correctly find nothing.
	//  2. Among those ahead, find the minimum gap (`min_ahead`). Candidates
	//     within a fixed 2.0-pixel tie tolerance band of `min_ahead` are
	//     ranked lexicographically by cross-axis distance, then exact gap,
	//     then candidate order. Down a column that is the next row; in a grid
	//     it is the cell below rather than the one below and across.
	//  3. If nothing lies that way and `wrap` is true, the walk continues from
	//     the far edge: among the candidates *behind* you - the same test with
	//     the direction reversed - find the maximum behind-gap (`max_behind`),
	//     and rank candidates within the same fixed 2.0-pixel tolerance band
	//     lexicographically by cross-axis distance, then largest behind-gap,
	//     then candidate order. A column therefore cycles. A menu that wraps
	//     is the common case, which is why it is the default. Defining "behind"
	//     that way, rather than as "everything not ahead", is what stops a wrap
	//     on one axis from answering a press on the other.
	//  4. `from` is never its own answer, and candidates with a degenerate
	//     (zero-area) box are skipped - an empty container reports one, and
	//     focus landing on nothing that can be seen is not navigation.
	//
	// Hidden widgets are the caller's business, not this function's: pass the
	// set that should be reachable. A page that hides a row also stops
	// offering it.
	//
	// `candidates` holds loans; nothing here keeps a pointer past the call.
	UiWidget* nearest_in_direction(const UiWidget& from,
		Direction direction,
		const std::vector<UiWidget*>& candidates,
		bool wrap = true);

	// The same walk over bare rectangles, which is what it really is. Exposed
	// because it is the testable half and because a caller with geometry but
	// no widgets (a grid of spawn points, a tile picker) should not have to
	// invent widgets to use it. Returns an index into `candidates`, or -1.
	int nearest_in_direction(const RectangleF& from,
		Direction direction,
		const std::vector<RectangleF>& candidates,
		bool wrap = true);
}
