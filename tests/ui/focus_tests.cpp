#include <doctest/doctest.h>

#include "engine/ui/focus.h"
#include "tests/ui/stub_widget.h"

#include <memory>
#include <stdexcept>
#include <vector>

using labrador::Direction;
using labrador::FocusGroup;
using labrador::Activation;
using labrador::FocusStyle;

namespace
{
	FocusStyle test_style()
	{
		FocusStyle style;
		style.focused = labrador::Colour::red;
		style.unfocused = labrador::Colour::blue;
		style.disabled = labrador::Colour::green;
		return style;
	}
}

TEST_CASE("a group starts focused on its first widget")
{
	StubWidget play(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget options(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&play);
	group.add(&options);

	CHECK(group.focused(0) == &play);
	CHECK(group.size() == 2);
	CHECK(group.slot_count() == 1);
}

TEST_CASE("default focus paint orders focused above unfocused above disabled")
{
	StubWidget play(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget options(0.0f, 100.0f, 100.0f, 50.0f);
	StubWidget unavailable(0.0f, 200.0f, 100.0f, 50.0f);
	FocusGroup group;
	group.add(&play);
	group.add(&options);
	group.add(&unavailable);
	REQUIRE(group.set_enabled(&unavailable, false));

	const auto luminance = [](const labrador::Colour& colour)
		{
			return 0.2126f * colour.r + 0.7152f * colour.g + 0.0722f * colour.b;
		};
	CHECK(luminance(play.colour()) > luminance(options.colour()));
	CHECK(luminance(options.colour()) > luminance(unavailable.colour()));

	// Disabled paint wins even when a cursor is placed on that row.
	REQUIRE(group.set_focused(0, &unavailable));
	CHECK(luminance(options.colour()) > luminance(unavailable.colour()));
	REQUIRE(group.set_enabled(&unavailable, true));
	CHECK(luminance(unavailable.colour()) > luminance(options.colour()));
}

TEST_CASE("refresh_style puts the focus paint back after a page recolours a row")
{
	StubWidget play(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget options(0.0f, 100.0f, 100.0f, 50.0f);
	StubWidget unavailable(0.0f, 200.0f, 100.0f, 50.0f);

	FocusGroup group(1, test_style());
	group.add(&play);
	group.add(&options);
	group.add(&unavailable);
	REQUIRE(group.set_enabled(&unavailable, false));

	// A page's own tint, applied over the group's paint.
	play.set_colour(labrador::Colour::yellow);
	options.set_colour(labrador::Colour::yellow);
	unavailable.set_colour(labrador::Colour::yellow);

	group.refresh_style();

	CHECK(play.colour() == labrador::Colour::red);
	CHECK(options.colour() == labrador::Colour::blue);
	CHECK(unavailable.colour() == labrador::Colour::green);
}

TEST_CASE("moving focus repaints both widgets")
{
	StubWidget play(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget options(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group(1, test_style());
	group.add(&play);
	group.add(&options);

	CHECK(play.colour() == labrador::Colour::red);
	CHECK(options.colour() == labrador::Colour::blue);

	CHECK(group.move(0, Direction::down));

	CHECK(group.focused(0) == &options);
	CHECK(play.colour() == labrador::Colour::blue);
	CHECK(options.colour() == labrador::Colour::red);
}

TEST_CASE("move reports whether focus actually moved")
{
	StubWidget only(0.0f, 0.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&only);

	// Nowhere to go, wrap or not: a caller keying the cursor sound off this
	// stays silent instead of clicking at a wall.
	CHECK_FALSE(group.move(0, Direction::down));
	CHECK_FALSE(group.move(0, Direction::none));
	CHECK(group.focused(0) == &only);
}

TEST_CASE("activate runs the focused widget's action and nothing else")
{
	StubWidget play(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget options(0.0f, 100.0f, 100.0f, 50.0f);

	int plays = 0;
	int opens = 0;

	FocusGroup group;
	group.add(&play, [&plays] { plays++; });
	group.add(&options, [&opens] { opens++; });

	CHECK(group.activate(0) == Activation::ran);
	CHECK(plays == 1);
	CHECK(opens == 0);

	group.move(0, Direction::down);
	CHECK(group.activate(0) == Activation::ran);
	CHECK(plays == 1);
	CHECK(opens == 1);
}

TEST_CASE("a widget with no action is focusable and activating it is a no-op")
{
	// The rows that change a value on left/right and mean nothing on A.
	StubWidget resolution(0.0f, 0.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&resolution);

	CHECK(group.activate(0) == Activation::none);
}

TEST_CASE("a disabled row is registered, painted apart, and jumped over")
{
	// Mode Select: four modes advertised, one built. Leaving the other three
	// unregistered works and costs the beep - there is no way to be on
	// Deathmatch, so there is no press to answer and no way to say why it is
	// unavailable.
	StubWidget standard(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget deathmatch(0.0f, 100.0f, 100.0f, 50.0f);
	StubWidget capture(0.0f, 200.0f, 100.0f, 50.0f);

	FocusGroup group(1, test_style());
	group.add(&standard);
	group.add(&deathmatch);
	group.add(&capture);

	CHECK(group.set_enabled(&deathmatch, false));
	CHECK_FALSE(group.enabled(&deathmatch));

	// Registered, so it is still in the group and still drawn - in a colour
	// that says what it is.
	CHECK(group.size() == 3);
	CHECK(deathmatch.colour() == labrador::Colour::green);

	// Jumped over rather than stopped at: one press from the top row reaches
	// the third, not the second.
	CHECK(group.move(0, Direction::down));
	CHECK(group.focused(0) == &capture);
}

TEST_CASE("activating a disabled row is refused rather than ignored")
{
	StubWidget standard(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget deathmatch(0.0f, 100.0f, 100.0f, 50.0f);

	int standards = 0;
	int deathmatches = 0;

	FocusGroup group(1, test_style());
	group.add(&standard, [&standards] { standards++; });
	// An action bound and unreachable, which is the ordinary case: the row is
	// waiting on something, not empty.
	group.add(&deathmatch, [&deathmatches] { deathmatches++; });
	group.set_enabled(&deathmatch, false);

	CHECK(group.set_focused(0, &deathmatch));

	// The whole of the ask. `none` would have been indistinguishable from a
	// row that simply has nothing bound, and the page needs to tell those
	// apart to say why - which it does by asking who is focused.
	CHECK(group.activate(0) == Activation::refused);
	CHECK(deathmatches == 0);
	CHECK(group.focused(0) == &deathmatch);

	CHECK(group.set_focused(0, &standard));
	CHECK(group.activate(0) == Activation::ran);
	CHECK(standards == 1);
}

TEST_CASE("a row switched off under the cursor keeps the cursor and the exit")
{
	// Player Count, which cannot use Mode Select's trick: its rows become
	// available while the page is open, because a pad can be plugged in
	// between two frames, and a page that re-registered its group every frame
	// to track that would reset every cursor every frame with it.
	StubWidget two(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget three(0.0f, 100.0f, 100.0f, 50.0f);
	StubWidget four(0.0f, 200.0f, 100.0f, 50.0f);

	FocusGroup group(1, test_style());
	group.add(&two);
	group.add(&three);
	group.add(&four);

	group.move(0, Direction::down);
	group.move(0, Direction::down);
	REQUIRE(group.focused(0) == &four);

	// The fourth pad is unplugged with the player sitting on that row.
	group.set_enabled(&four, false);

	// The cursor stays. Yanking it elsewhere mid-press is worse than a row
	// that answers and says why.
	CHECK(group.focused(0) == &four);

	// Disabled outranks focused in the paint, and it has to: painting it
	// focused would be the screen offering a row at the moment it refuses to
	// be picked.
	CHECK(four.colour() == labrador::Colour::green);
	CHECK(group.activate(0) == Activation::refused);

	// And it is not a dead end. `from` is passed to the walk as itself rather
	// than as a candidate, so the cursor walks off a row it is not allowed to
	// be on.
	CHECK(group.move(0, Direction::up));
	CHECK(group.focused(0) == &three);
	CHECK(three.colour() == labrador::Colour::red);

	// Plugged back in between two frames: the row is live again, in every
	// sense, with no cursor disturbed.
	group.set_enabled(&four, true);
	CHECK(four.colour() == labrador::Colour::blue);
	CHECK(group.move(0, Direction::down));
	CHECK(group.focused(0) == &four);
	CHECK(group.activate(0) == Activation::none);
}

TEST_CASE("enablement answers false for a widget the group does not hold")
{
	StubWidget inside(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget outside(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&inside);

	CHECK_FALSE(group.set_enabled(&outside, false));
	CHECK_FALSE(group.set_enabled(nullptr, false));
	CHECK_FALSE(group.enabled(&outside));
	CHECK_FALSE(group.enabled(nullptr));

	// The one it does hold is enabled, because a row a page went to the
	// trouble of registering is one it means to offer.
	CHECK(group.enabled(&inside));
}

TEST_CASE("a group with nothing left enabled stops moving and refuses")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget b(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group(1, test_style());
	group.add(&a, [] {});
	group.add(&b, [] {});
	group.set_enabled(&a, false);
	group.set_enabled(&b, false);

	// No candidates, so nowhere to go - and the cursor is still on something,
	// so there is still a press to answer. A page in this state has a sentence
	// to say and the engine leaves it able to say it.
	CHECK_FALSE(group.move(0, Direction::down));
	CHECK(group.focused(0) == &a);
	CHECK(group.activate(0) == Activation::refused);
	CHECK(a.colour() == labrador::Colour::green);
	CHECK(b.colour() == labrador::Colour::green);
}

TEST_CASE("set_focused rejects a widget the group does not hold")
{
	StubWidget inside(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget outside(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&inside);

	CHECK_FALSE(group.set_focused(0, &outside));
	CHECK_FALSE(group.set_focused(0, nullptr));
	CHECK(group.focused(0) == &inside);
}

TEST_CASE("two slots hold independent cursors over one widget set")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget b(0.0f, 100.0f, 100.0f, 50.0f);
	StubWidget c(0.0f, 200.0f, 100.0f, 50.0f);

	FocusGroup group(2, test_style());
	group.add(&a);
	group.add(&b);
	group.add(&c);

	CHECK(group.move(0, Direction::down));
	CHECK(group.focused(0) == &b);
	// Slot 1 has not moved: each player's cursor is its own, which is what
	// PHILOSOPHY promises for split-screen.
	CHECK(group.focused(1) == &a);

	CHECK(group.move(1, Direction::down));
	CHECK(group.move(1, Direction::down));
	CHECK(group.focused(1) == &c);
	CHECK(group.focused(0) == &b);
}

TEST_CASE("a widget stays painted focused while any slot is still on it")
{
	StubWidget shared(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget other(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group(2, test_style());
	group.add(&shared);
	group.add(&other);

	// Both slots start on `shared`. Slot 0 leaves; slot 1 is still there.
	CHECK(group.move(0, Direction::down));

	CHECK(group.focused(0) == &other);
	CHECK(group.focused(1) == &shared);
	// Incremental repainting - unpaint what I left, paint what I entered -
	// would have blanked `shared` here even though slot 1 is on it.
	CHECK(shared.colour() == labrador::Colour::red);
	CHECK(other.colour() == labrador::Colour::red);
}

TEST_CASE("changing the style repaints from the current focus")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget b(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&a);
	group.add(&b);
	group.move(0, Direction::down);

	group.set_style(test_style());

	CHECK(a.colour() == labrador::Colour::blue);
	CHECK(b.colour() == labrador::Colour::red);
}

TEST_CASE("a slot index outside the group throws rather than clamping")
{
	StubWidget only(0.0f, 0.0f, 100.0f, 50.0f);

	FocusGroup group(2);
	group.add(&only);

	CHECK_THROWS_AS(group.focused(2), std::out_of_range);
	CHECK_THROWS_AS(group.focused(-1), std::out_of_range);
	CHECK_THROWS_AS(group.move(2, Direction::down), std::out_of_range);
	CHECK_THROWS_AS(group.activate(2), std::out_of_range);
}

TEST_CASE("set_focused checks the slot before the widget")
{
	// The same caller mistake gets the same answer whichever widget it
	// passes: a bad slot throws, held widget or not.
	StubWidget held(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget outside(0.0f, 100.0f, 100.0f, 50.0f);

	FocusGroup group(2);
	group.add(&held);

	CHECK_THROWS_AS(group.set_focused(2, &held), std::out_of_range);
	CHECK_THROWS_AS(group.set_focused(2, &outside), std::out_of_range);
	CHECK_THROWS_AS(group.set_focused(-1, nullptr), std::out_of_range);

	CHECK(group.set_focused(1, &held));
	CHECK_FALSE(group.set_focused(1, &outside));
	CHECK(group.focused(1) == &held);
}

TEST_CASE("a group must have at least one slot, and widgets must be real")
{
	CHECK_THROWS_AS(FocusGroup(0), std::invalid_argument);

	FocusGroup group;
	CHECK_THROWS_AS(group.add(nullptr), std::invalid_argument);
}

TEST_CASE("clear empties the group and focus reports nothing")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);

	FocusGroup group;
	group.add(&a);
	group.clear();

	CHECK(group.size() == 0);
	CHECK(group.focused(0) == nullptr);
	CHECK(group.activate(0) == Activation::none);
	CHECK_FALSE(group.move(0, Direction::down));
}

TEST_CASE("an action survives rebuilding its focus group")
{
	StubWidget original(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget replacement(0.0f, 100.0f, 100.0f, 50.0f);
	FocusGroup group;
	std::shared_ptr<int> captured = std::make_shared<int>(42);
	const std::weak_ptr<int> lifetime = captured;
	int replacement_calls = 0;
	group.add(&original, [&, captured]()
		{
			group.clear();
			CHECK_FALSE(lifetime.expired());
			CHECK(*captured == 42);
			group.add(&replacement, [&]() { replacement_calls++; });
		});
	captured.reset();
	CHECK(group.activate(0) == Activation::ran);
	CHECK(lifetime.expired());
	CHECK(group.focused(0) == &replacement);
	CHECK(group.activate(0) == Activation::ran);
	CHECK(replacement_calls == 1);
}

TEST_CASE("vector growth during activation preserves mutable action state")
{
	StubWidget original(0.0f, 0.0f, 100.0f, 50.0f);
	std::vector<std::unique_ptr<StubWidget>> added;
	added.reserve(64);
	for (int i = 0; i < 64; i++)
	{
		added.push_back(std::make_unique<StubWidget>(0.0f, 100.0f + static_cast<float>(i), 100.0f, 50.0f));
	}
	FocusGroup group;
	int observed = 0;
	group.add(&original, [&, count = 0]() mutable
		{
			if (count == 0)
			{
				for (const std::unique_ptr<StubWidget>& widget : added)
				{
					group.add(widget.get());
				}
			}
			observed = ++count;
		});
	CHECK(group.activate(0) == Activation::ran);
	CHECK(observed == 1);
	CHECK(group.activate(0) == Activation::ran);
	CHECK(observed == 2);
}

TEST_CASE("FocusGroup::add rejects duplicate widget pointers")
{
	StubWidget widget(0.0f, 0.0f, 100.0f, 50.0f);
	FocusGroup group;
	group.add(&widget);
	CHECK_THROWS_AS(group.add(&widget), std::invalid_argument);
	CHECK(group.size() == 1);
}

TEST_CASE("copying a button retains independent mutable action state")
{
	int observed = 0;
	labrador::Button original(nullptr, [&, count = 0]() mutable { observed = ++count; });
	labrador::Button copy = original;
	CHECK(original.activate());
	CHECK(original.activate());
	CHECK(observed == 2);
	CHECK(copy.activate());
	CHECK(observed == 1);
	copy = original;
	CHECK(copy.activate());
	CHECK(observed == 3);
	CHECK(original.activate());
	CHECK(observed == 3);
}

TEST_CASE("focus ties follow enabled registration order")
{
	StubWidget from(0.0f, 0.0f, 10.0f, 10.0f);
	StubWidget left(-20.0f, 20.0f, 10.0f, 10.0f);
	StubWidget right(20.0f, 20.0f, 10.0f, 10.0f);
	FocusGroup group;
	group.add(&from);
	group.add(&left);
	group.add(&right);
	REQUIRE(group.move(0, Direction::down, false));
	CHECK(group.focused(0) == &left);

	group.clear();
	group.add(&from);
	group.add(&right);
	group.add(&left);
	REQUIRE(group.move(0, Direction::down, false));
	CHECK(group.focused(0) == &right);

	REQUIRE(group.set_enabled(&right, false));
	REQUIRE(group.set_focused(0, &from));
	REQUIRE(group.move(0, Direction::down, false));
	CHECK(group.focused(0) == &left);
	REQUIRE(group.set_enabled(&right, true));
	REQUIRE(group.set_focused(0, &from));
	REQUIRE(group.move(0, Direction::down, false));
	CHECK(group.focused(0) == &right);
}

TEST_CASE("FocusGroup supports slot actions, hidden skipping, remove, step, slot colours, and auto_paint")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 30.0f);
	StubWidget b(0.0f, 50.0f, 100.0f, 30.0f);
	StubWidget c(0.0f, 100.0f, 100.0f, 30.0f);

	int activated_slot = -1;
	FocusGroup group(2, test_style());
	group.set_slot_focused_colour(0, labrador::Colour::yellow);
	group.set_slot_focused_colour(1, labrador::Colour::cyan);
	group.add_slot_action(&a, [&activated_slot](int slot) { activated_slot = slot; });
	group.add(&b);
	group.add(&c);

	// Slot 0 override wins when both focus `a`.
	CHECK(a.colour() == labrador::Colour::yellow);
	CHECK(group.activate(1) == Activation::ran);
	CHECK(activated_slot == 1);

	group.clear_slot_focused_colour(0);
	CHECK(a.colour() == labrador::Colour::cyan);

	// Hidden widget is skipped by move/step and refused by activate.
	// Stepping +1 off hidden middle widget `b` lands on `c` in registration
	// order, then wraps to `a`.
	b.set_hidden(true);
	CHECK(group.step(0, 1, true));
	CHECK(group.focused(0) == &c);
	CHECK(group.set_focused(0, &b));
	CHECK(group.activate(0) == Activation::refused);
	CHECK(group.step(0, 1, true));
	CHECK(group.focused(0) == &c);
	CHECK(group.step(0, 1, true));
	CHECK(group.focused(0) == &a);

	// remove shifts indices cleanly; removing a focused entry picks the next
	// reachable widget.
	CHECK(group.set_focused(0, &b));
	CHECK(group.remove(&b));
	CHECK(group.size() == 2);
	CHECK(group.focused(0) == &c);
	CHECK(group.focused(1) == &a);

	// auto_paint = false defers repaint until refresh_style().
	group.set_auto_paint(false);
	CHECK_FALSE(group.auto_paint());
	c.set_colour(labrador::Colour::magenta);
	CHECK(group.set_focused(0, &a));
	CHECK(c.colour() == labrador::Colour::magenta);
	group.refresh_style();
	CHECK(c.colour() == labrador::Colour::blue);
}

TEST_CASE("FocusGroup preserves non-null focus invariant when all remaining widgets are disabled and steps relative to current index")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 20.0f);
	StubWidget b(0.0f, 40.0f, 100.0f, 20.0f);
	StubWidget c(0.0f, 80.0f, 100.0f, 20.0f);

	FocusGroup group(1, test_style());
	group.add(&a);
	group.add(&b);
	group.add(&c);
	group.set_enabled(&b, false);
	REQUIRE(group.set_focused(0, &b));

	// Stepping off disabled middle widget b moves to adjacent reachable entry in registration order.
	CHECK(group.step(0, 1, false));
	CHECK(group.focused(0) == &c);
	REQUIRE(group.set_focused(0, &b));
	CHECK(group.step(0, -1, false));
	CHECK(group.focused(0) == &a);

	// Removing focused widget when all remaining widgets are disabled keeps a non-null focus.
	group.set_enabled(&a, false);
	group.set_enabled(&c, false);
	REQUIRE(group.set_focused(0, &b));
	CHECK(group.remove(&b));
	CHECK(group.focused(0) != nullptr);
	CHECK(group.activate(0) == Activation::refused);
}

TEST_CASE("default-constructed widgets carry empty name and Button(widget, nullptr) compiles unambiguously")
{
	const labrador::UiContainer empty;
	CHECK(empty.name().empty());
	StubWidget w(0.0f, 0.0f, 10.0f, 10.0f);
	const labrador::Button button(&w, nullptr);
	CHECK_FALSE(button.activate());
}

TEST_CASE("FocusGroup handles SlotAction reentrancy, self-remove, teardown, index shift, and error bounds")
{
	SUBCASE("SlotAction clears group safely during activate")
	{
		StubWidget a(0.0f, 0.0f, 50.0f, 20.0f);
		StubWidget b(0.0f, 30.0f, 50.0f, 20.0f);
		FocusGroup group(1, test_style());
		bool ran = false;
		group.add_slot_action(&a, [&group, &ran](int)
			{
				ran = true;
				group.clear();
			});
		group.add(&b);
		CHECK(group.activate(0) == Activation::ran);
		CHECK(ran);
		CHECK(group.size() == 0);
	}

	SUBCASE("action removes itself and destroys owning FocusGroup safely")
	{
		StubWidget a(0.0f, 0.0f, 50.0f, 20.0f);
		StubWidget b(0.0f, 30.0f, 50.0f, 20.0f);
		std::unique_ptr<FocusGroup> owned = std::make_unique<FocusGroup>(1, test_style());
		FocusGroup* raw = owned.get();
		raw->add_slot_action(&a, [raw, &a](int) { raw->remove(&a); });
		raw->add_slot_action(&b, [&owned](int) { owned.reset(); });
		CHECK(raw->activate(0) == Activation::ran);
		REQUIRE(raw->focused(0) == &b);
		CHECK(raw->activate(0) == Activation::ran);
		CHECK(owned == nullptr);
	}

	SUBCASE("remove shifts higher slot indices and step/slot methods check bounds")
	{
		StubWidget a(0.0f, 0.0f, 50.0f, 20.0f);
		StubWidget b(0.0f, 30.0f, 50.0f, 20.0f);
		StubWidget c(0.0f, 60.0f, 50.0f, 20.0f);
		StubWidget orphan(0.0f, 90.0f, 50.0f, 20.0f);
		FocusGroup group(2, test_style());
		CHECK_FALSE(group.remove(nullptr));
		CHECK_FALSE(group.remove(&orphan));
		CHECK_FALSE(group.step(0, 1, true));

		group.add(&a);
		group.add(&b);
		group.add(&c);
		CHECK(group.set_focused(0, &a));
		CHECK(group.set_focused(1, &c));
		// Removing index 0 shifts slot 1 (focusing c, index 2 -> 1).
		CHECK(group.remove(&a));
		CHECK(group.focused(1) == &c);
		CHECK_FALSE(group.step(0, 0, true));
		CHECK_THROWS_AS(group.step(-1, 1, true), std::out_of_range);
		CHECK_THROWS_AS(group.set_slot_focused_colour(2, labrador::Colour::red), std::out_of_range);
		CHECK_THROWS_AS(group.clear_slot_focused_colour(-1), std::out_of_range);
		CHECK(group.set_focused(0, &b));
		CHECK_FALSE(group.step(0, -1, false));
		CHECK(group.remove(&b));
		CHECK(group.remove(&c));
		CHECK(group.size() == 0);
	}
}
