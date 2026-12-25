#include <doctest/doctest.h>

#include "engine/ui/focus.h"
#include "engine/ui/widget.h"
#include "tests/ui/stub_widget.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

using labrador::Activation;
using labrador::Colour;
using labrador::DrawList;
using labrador::FocusGroup;
using labrador::FocusStyle;
using labrador::RectangleF;
using labrador::UiContainer;
using labrador::UiObject;
using labrador::UiText;
using labrador::UiTexture;
using labrador::UiWidget;

namespace
{
	// A UiObject that is drawn and has no colour, which is the case
	// UiObject::set_colour's no-op exists for. Nothing in the samples is one
	// today; the point is that a container holding one still works.
	class ColourlessObject final : public UiObject
	{
	public:
		ColourlessObject() : UiObject("colourless") {}

		void update(float /*dt*/) override {}
		void draw(labrador::DrawList& /*draw_list*/) const override {}
		labrador::RectangleF bounds() const override
		{
			return labrador::RectangleF(0.0f, 0.0f, 10.0f, 10.0f);
		}
	};

	// The exhibit, in the smallest form that proves it compiles: a row that is
	// a label and a value side by side, which is a container the cursor can
	// land on. FocusGroup::add takes it because UiContainer is a UiWidget.
	class OptionRow final : public UiContainer
	{
	public:
		OptionRow(const std::string& name, float y) :
			UiContainer(name),
			label_(0.0f, y, 100.0f, 20.0f),
			value_(120.0f, y, 60.0f, 20.0f)
		{
			this->add_child(&this->label_);
			this->add_child(&this->value_);
		}

		const StubWidget& label() const { return this->label_; }
		const StubWidget& value() const { return this->value_; }

	private:
		StubWidget label_;
		StubWidget value_;
	};

	// A leaf with one extra behaviour, which is what "every leaf is final"
	// made impossible: the client's own version composes a UiText
	// and forwards four virtuals to it to add one.
	class CountingTexture final : public UiTexture
	{
	public:
		void update(float dt) override
		{
			this->UiTexture::update(dt);
			this->updates_++;
		}
		int updates() const { return this->updates_; }

	private:
		int updates_ = 0;
	};

	FocusStyle test_style()
	{
		FocusStyle style;
		style.focused = Colour::red;
		style.unfocused = Colour::blue;
		return style;
	}
}

TEST_CASE("a container measures and updates its children")
{
	class RecordingWidget final : public labrador::UiWidget
	{
	public:
		RecordingWidget(float x, float y, float width, float height) :
			bounds_(x, y, width, height)
		{
		}

		void update(float dt) override
		{
			++this->update_calls;
			this->last_dt = dt;
		}

		void draw(labrador::DrawList& /*list*/) const override {}

		labrador::RectangleF bounds() const override { return this->bounds_; }
		void set_colour(const labrador::Colour& /*colour*/) override {}

		int update_calls = 0;
		float last_dt = 0.0f;

	private:
		labrador::RectangleF bounds_;
	};

	RecordingWidget first(0.0f, 0.0f, 100.0f, 50.0f);
	RecordingWidget second(0.0f, 100.0f, 100.0f, 50.0f);

	UiContainer container("rows");
	container.add_child(&first);
	container.add_child(&second);

	CHECK(container.child_count() == 2);
	container.update(0.25f);
	CHECK(first.update_calls == 1);
	CHECK(second.update_calls == 1);
	CHECK(first.last_dt == doctest::Approx(0.25f));
	CHECK(second.last_dt == doctest::Approx(0.25f));

	// The union of the children's boxes, which is what the navigation walk and
	// the culler read.
	const labrador::RectangleF bounds = container.bounds();
	CHECK(bounds.x == doctest::Approx(0.0f));
	CHECK(bounds.y == doctest::Approx(0.0f));
	CHECK(bounds.width == doctest::Approx(100.0f));
	CHECK(bounds.height == doctest::Approx(150.0f));

	container.remove_child(&second);
	CHECK(container.child_count() == 1);
	CHECK(container.bounds().height == doctest::Approx(50.0f));
}

TEST_CASE("children lists names and borrowed pointers in insertion order")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget b(0.0f, 100.0f, 100.0f, 50.0f);
	UiContainer container("rows");
	container.add_child(&a);
	container.add_child(&b);

	// Read through a const container, which is how a check that only looks
	// at a row holds it.
	const UiContainer& reader = container;
	REQUIRE(reader.children().size() == 2);
	CHECK(reader.children()[0].first == "stub");
	CHECK(reader.children()[0].second == &a);
	CHECK(reader.children()[1].second == &b);

	container.remove_child(&a);
	REQUIRE(reader.children().size() == 1);
	CHECK(reader.children()[0].second == &b);
}

TEST_CASE("a texture's width and height setters resize the rectangle it draws at")
{
	UiTexture texture;
	texture.set_position(labrador::Vector2F(5.0f, 6.0f));
	texture.set_size(labrador::Vector2F(40.0f, 20.0f));

	texture.set_width(12.0f);
	CHECK(texture.rectangle() == labrador::RectangleF(5.0f, 6.0f, 12.0f, 20.0f));

	texture.set_height(30.0f);
	CHECK(texture.rectangle() == labrador::RectangleF(5.0f, 6.0f, 12.0f, 30.0f));
	CHECK(texture.bounds() == texture.rectangle());
}

TEST_CASE("an empty container occupies nothing, and an empty child drags nothing")
{
	UiContainer empty("empty");
	CHECK(empty.bounds().width == doctest::Approx(0.0f));
	CHECK(empty.bounds().height == doctest::Approx(0.0f));

	// RectangleF::zero is a point at the world origin, so unioning a nested
	// empty container drags its parent's box back to (0,0). Culling and the
	// navigation walk both read this.
	StubWidget label(900.0f, 400.0f, 100.0f, 50.0f);
	UiContainer parent("parent");
	parent.add_child(&label);
	parent.add_child(&empty);

	CHECK(parent.bounds().x == doctest::Approx(900.0f));
	CHECK(parent.bounds().y == doctest::Approx(400.0f));
}

TEST_CASE("a container refuses a null child")
{
	// As FocusGroup::add does: a named failure at the call, rather than a
	// null read inside it.
	UiContainer container("row");
	CHECK_THROWS_AS(container.add_child(nullptr), std::invalid_argument);
	CHECK(container.child_count() == 0);
}

TEST_CASE("set_colour reaches every child, through nesting and past what has none")
{
	StubWidget a(0.0f, 0.0f, 100.0f, 50.0f);
	StubWidget nested_child(0.0f, 100.0f, 100.0f, 50.0f);
	ColourlessObject colourless;

	UiContainer inner("inner");
	inner.add_child(&nested_child);

	UiContainer outer("outer");
	outer.add_child(&a);
	outer.add_child(&inner);
	// A child with no colour is an answer, not a case to detect: no cast, no
	// skip list, nothing on the path.
	outer.add_child(&colourless);

	outer.set_colour(Colour::green);

	CHECK(a.colour() == Colour::green);
	CHECK(nested_child.colour() == Colour::green);
}

TEST_CASE("a focus group can hold a compound row and paints all of it")
{
	// A row with a value in it that the cursor can land on: the add() below
	// compiles only because UiContainer is a UiWidget.
	OptionRow resolution("resolution", 0.0f);
	OptionRow full_screen("full_screen", 100.0f);

	FocusGroup group(1, test_style());
	group.add(&resolution);
	group.add(&full_screen);

	// Both halves of the focused row are painted, and both halves of the other
	// one are not. Composition is what makes this work: the group calls
	// set_colour on the row, the row calls it on its parts.
	CHECK(resolution.label().colour() == Colour::red);
	CHECK(resolution.value().colour() == Colour::red);
	CHECK(full_screen.label().colour() == Colour::blue);
	CHECK(full_screen.value().colour() == Colour::blue);

	// And it navigates by its own bounds, which are its children's union.
	CHECK(group.move(0, labrador::Direction::down));
	CHECK(group.focused(0) == &full_screen);
	CHECK(full_screen.value().colour() == Colour::red);
	CHECK(resolution.label().colour() == Colour::blue);
}

TEST_CASE("a compound row answers a press like any other entry")
{
	OptionRow row("row", 0.0f);

	int presses = 0;
	FocusGroup group(1, test_style());
	group.add(&row, [&presses] { presses++; });

	CHECK(group.activate(0) == Activation::ran);
	CHECK(presses == 1);

	// Including the third state, which is what a row-with-a-value most wants:
	// a setting that cannot be changed yet is a row, not a missing row.
	group.set_enabled(&row, false);
	CHECK(group.activate(0) == Activation::refused);
	CHECK(presses == 1);
}

TEST_CASE("a leaf can be derived from and still be held as a widget")
{
	// This test is the compile: CountingTexture existing at all is what
	// dropping `final` bought, and the client's exhibit - a line of text plus
	// a rule for building it - is this shape with a different base.
	CountingTexture texture;
	texture.set_size(labrador::Vector2F(40.0f, 20.0f));

	UiWidget* as_widget = &texture;
	as_widget->update(0.016f);
	as_widget->update(0.016f);

	// Through the base pointer, which is how a container and a focus group
	// both hold it.
	CHECK(texture.updates() == 2);
	CHECK(as_widget->bounds().width == doctest::Approx(40.0f));

	std::unique_ptr<UiWidget> owned = std::make_unique<CountingTexture>();
	owned->set_colour(Colour::green);
	// Destroyed through UiWidget*, which is safe because the destructor is
	// virtual from GameObject down.
	owned.reset();
}

TEST_CASE("UiContainer skips NaN boxes regardless of order and separates bounds from cull_bounds")
{
	struct CustomBoundsWidget : UiWidget
	{
		RectangleF layout_box;
		RectangleF cull_box;
		CustomBoundsWidget(const std::string& name, RectangleF b, RectangleF c)
			: UiWidget(name), layout_box(b), cull_box(c) {}
		void update(float /*dt*/) override {}
		void draw(DrawList& /*draw_list*/) const override {}
		void set_colour(const Colour& /*colour*/) override {}
		RectangleF bounds() const override { return this->layout_box; }
		RectangleF cull_bounds(float /*upp*/) const override { return this->cull_box; }
	};

	const float nan = std::numeric_limits<float>::quiet_NaN();
	CustomBoundsWidget poisoned("nan",
		RectangleF(nan, 0.0f, 10.0f, 10.0f),
		RectangleF(nan, 0.0f, 10.0f, 10.0f));
	CustomBoundsWidget valid("ok",
		RectangleF(10.0f, 20.0f, 30.0f, 40.0f),
		RectangleF(0.0f, 0.0f, 100.0f, 100.0f));

	UiContainer container("root");
	container.add_child(&poisoned);
	container.add_child(&valid);

	CHECK(container.bounds() == RectangleF(10.0f, 20.0f, 30.0f, 40.0f));
	CHECK(container.cull_bounds(1.0f) == RectangleF(0.0f, 0.0f, 100.0f, 100.0f));
}

TEST_CASE("default-constructed UiTexture and UiText guard null RenderResources")
{
	UiTexture texture;
	CHECK_THROWS_AS(texture.set_sprite_frame("idle"), std::logic_error);

	struct ExposedText : UiText
	{
		using TextObject::set_font;
	};
	ExposedText text;
	CHECK_THROWS_AS(text.set_font("missing"), std::logic_error);
}

TEST_CASE("UiContainer skips hidden children in bounds and cull_bounds")
{
	StubWidget first(10.0f, 20.0f, 30.0f, 40.0f);
	StubWidget second(200.0f, 300.0f, 50.0f, 60.0f);
	UiContainer container("panel");
	container.add_child(&first);
	container.add_child(&second);

	second.set_hidden(true);
	CHECK(container.bounds() == RectangleF(10.0f, 20.0f, 30.0f, 40.0f));
	CHECK(container.cull_bounds(1.0f) == RectangleF(10.0f, 20.0f, 30.0f, 40.0f));

	first.set_hidden(true);
	CHECK(container.bounds() == RectangleF::zero);
	CHECK(container.cull_bounds(1.0f) == RectangleF::zero);
}
