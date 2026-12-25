#pragma once

#include "engine/render/colour.h"
#include "engine/ui/button.h"
#include "engine/ui/navigation.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace labrador
{
	class UiWidget;

	// How a focused widget is told apart from an unfocused one.
	//
	// A colour swap is all the mechanism there is here; anything richer - a
	// ring, a scale pulse, a sound - is the game's, and it has the focus
	// change to hang it on.
	struct FocusStyle
	{
		Colour focused = Colour::white;
		Colour unfocused = Colour::gray;

		// The third state, and the reason it is here rather than left to the
		// page: derived paint and page paint cannot share a widget. Every
		// mutation repaints every widget from focus, so a page that colours a
		// row itself is writing over a colour the next add() or move() writes
		// back. A colour this group derives is the only kind that survives.
		Colour disabled = Colour::dim_gray;
	};

	// What activating a slot's focused entry did.
	//
	// AN ENUM RATHER THAN A bool. A bool's false would already carry two
	// meanings - "nothing is focused" and "this row has no action bound", the
	// second of which is most option rows - and a third would leave it
	// meaning nothing a caller could act on. The one a page has to act on is
	// `refused`: a screen that cannot say why a row is unavailable is a
	// screen that appears to have ignored the press.
	enum class Activation
	{
		// Nothing ran and nothing is wrong. No cursor is on anything, or the
		// entry it is on has no action - a row that changes a value on
		// left/right and means nothing on A.
		none,

		// The entry's action ran.
		ran,

		// The entry is disabled. The action was not run and the page is being
		// told, so that it can say what the row is waiting for. Which row it
		// was is focused(slot), because the reason is per row: "that mode is
		// not built yet" and "plug in a fourth pad" are different sentences.
		refused,
	};

	// A set of focusable widgets, which one each input slot is on, and the
	// walk between them.
	//
	// SLOTS. Focus is per slot, built in rather than retrofitted, because
	// split-screen is the stated case (PHILOSOPHY/UI: "per-viewport focus for
	// split-screen") and because retrofitting it means revisiting every page.
	// A page with one shared cursor - LineSweeper's pause screen is one - uses
	// one slot and passes 0. A page where each player picks their own team or
	// weapon gives each player a slot, and each player a cursor of their own.
	//
	// WHY THE PAINT IS DERIVED, NOT APPLIED. Every mutation repaints every
	// widget from the focus of every slot. It would be cheaper to repaint only
	// the two that changed, and that is wrong: with one cursor per pad, slot 0
	// leaving a widget slot 1 is still on would paint it unfocused. Deriving
	// the paint makes "focused" mean "some slot is on it", which is the only
	// definition that survives more than one cursor. The cost is O(widgets)
	// on a press, on a menu, and the widget count is single digits.
	//
	// LOANS. Every widget here is a loan; the group stores raw pointers and
	// outlives nothing. The page owns its widgets and must outlive its
	// FocusGroup, which is the ordinary case since both are members of the
	// same page.
	class FocusGroup
	{
	public:
		// One slot unless told otherwise: the shared cursor is the common case
		// and the one a reader should not have to spell.
		explicit FocusGroup(int slot_count = 1,
			FocusStyle style = FocusStyle());

		// Registers a focusable widget. Each widget pointer may appear only
		// once in a group; null or duplicate pointers throw
		// std::invalid_argument. Navigation follows bounds(); exact
		// geometric ties choose the earliest registered enabled candidate
		// (navigation.h). Returns the widget back for convenience at call sites
		// that are building it in the same expression.
		//
		// The first widget added receives focus in every slot, so a page is
		// never in the "nothing is focused" state its first frame. Pages that
		// want a different starting widget call set_focused() after building.
		UiWidget* add(UiWidget* visual, Button::Action on_activate = nullptr);
		UiWidget* add_slot_action(UiWidget* visual,
			Button::SlotAction on_activate);
		// Removes `widget` from this group if present, shifting slot indices
		// cleanly. Returns true if an entry was removed.
		bool remove(const UiWidget* widget);
		void clear();
		size_t size() const;

		int slot_count() const;

		// SLOTS ARE CHECKED. focused, set_focused, move and activate throw
		// std::out_of_range if `slot` is outside [0, slot_count()), rather
		// than clamping. A slot index is a pad number or a viewport number,
		// and a page that asks for one it did not reserve has a bug the player
		// would otherwise experience as a cursor that will not move.
		UiWidget* focused(int slot) const;

		// Moves the slot's focus. A widget that is not in this group is
		// rejected rather than silently stored, because a focus pointing at
		// something the walk cannot reach is a dead end a player cannot
		// escape. The slot is checked first, so a bad slot throws whatever
		// the widget is.
		//
		// A disabled widget is accepted, and is not that dead end. move()
		// takes `from` as itself rather than as a candidate, so a cursor on a
		// disabled row walks off it normally - which it has to, since the live
		// case puts it there without anyone asking.
		bool set_focused(int slot, const UiWidget* widget);

		// Walks to the nearest widget in `direction` and moves focus there.
		// Returns whether focus actually moved, which is the signal a caller
		// wants for "play the cursor sound".
		//
		// Disabled entries are not candidates and are jumped over rather than
		// stopped at: a disabled row between two live ones costs one press, not
		// two.
		bool move(int slot, Direction direction, bool wrap = true);

		// Steps linearly through enabled, visible entries in registration
		// order by `delta`. Returns whether focus moved.
		bool step(int slot, int delta, bool wrap = true);

		// Runs the focused entry's action, unless it is disabled or hidden
		// (both return Activation::refused). See Activation for what the three
		// answers are for.
		Activation activate(int slot) const;

		// Whether the cursor may land on `widget`, and the setter that decides
		// it. Both answer false for a widget this group does not hold, which is
		// set_focused's rule and for set_focused's reason.
		//
		// A SETTER AND NOT A SECOND add(), because the case that cannot be
		// worked around is the live one. A page whose rows become available
		// while it is open - a fourth player count that needs a fourth pad,
		// and a pad can be plugged in between two frames - cannot express that
		// by choosing what to register: rebuilding the group every frame to
		// track it resets every cursor every frame with it. So enablement is a
		// property that changes, and registering a permanently dead row is the
		// same call made once.
		//
		// DISABLING THE FOCUSED ROW DOES NOT MOVE THE CURSOR. The player's
		// hand is on it and yanking it elsewhere mid-press is worse than
		// sitting on a row that answers `refused` and says why. Nothing here
		// hides a widget either: it stays drawn, in the disabled colour, which
		// is what makes it possible to say the row exists and is not ready.
		bool set_enabled(const UiWidget* widget, bool enabled);
		bool enabled(const UiWidget* widget) const;

		const FocusStyle& style() const;
		void set_style(const FocusStyle& style);

		// Optional per-slot focused colour override (for distinct multi-player
		// cursors). Throws std::out_of_range for an invalid slot. When multiple
		// slots focus the same widget, the lowest-indexed override wins.
		void set_slot_focused_colour(int slot, const Colour& colour);
		void clear_slot_focused_colour(int slot);

		// Controls whether add/remove/set_focused/move/step/set_enabled/
		// set_style automatically invoke refresh_style(). Defaults to true.
		void set_auto_paint(bool enabled);
		bool auto_paint() const;

		// Repaints every widget from the current focus of every slot, and from
		// whether it is enabled at all. Called automatically by add,
		// set_focused, move, set_style and set_enabled; exposed because a page
		// that recolours a widget for its own reasons - a team tint - has to
		// put the focus paint back afterwards.
		//
		// A disabled row is NOT the other example, though it looks like one:
		// what this offers it is a repaint fighting a repaint, and the group
		// wins every time, because the next add() or move() paints all of them
		// back to the style's focused, unfocused or disabled colour.
		//
		// Not const: it writes the colour of every widget the group holds.
		void refresh_style();

	private:
		int index_of(const UiWidget* widget) const;

		// The widgets a cursor may reach, which is what the walk is given.
		// navigation.h asks for a candidate list and says what belongs in one -
		// "hidden widgets are the caller's business, pass the set that should
		// be reachable" - so an entry is skipped by not being offered, rather
		// than by a test inside the walk.
		std::vector<UiWidget*> enabled_visuals() const;

		std::vector<Button> buttons_;
		// One focused index per slot; -1 is "nothing", which only happens
		// before the first add() or after clear().
		std::vector<int> focused_;
		std::vector<std::optional<Colour>> slot_focused_colours_;
		FocusStyle style_;
		bool auto_paint_ = true;
	};
}
