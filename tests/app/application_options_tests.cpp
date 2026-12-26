#include <doctest/doctest.h>

#include "engine/app/application.h"
#include "engine/app/window.h"
#include "engine/core/step_timer.h"
#include "engine/input/scripted_gamepad_source.h"
#include "engine/math/vector2i.h"

#include <stdexcept>
#include <optional>
#include <string>

using namespace labrador;

// The options are the one engine input a game reads out of a file it does not
// control, so every field that reaches an arithmetic operation is checked
// before a window exists (T6). These pin the checks; the Application
// constructor calls validate() as its first statement, so a throw here is a
// message at startup rather than a divide by zero on the first frame.

TEST_CASE("the defaults are valid")
{
	const ApplicationOptions options;
	CHECK(options.scripted_gamepad_source == nullptr);
	CHECK_FALSE(options.cursor_shape.has_value());
	CHECK_NOTHROW(options.validate());
}

TEST_CASE("an application without a window has unknown display metadata on every backend")
{
	const Application application(ApplicationOptions{});
	const WindowDisplayInfo display = application.display_info();
	CHECK(display.monitor_id.empty());
	CHECK_FALSE(display.nominal_refresh_hz.has_value());
	CHECK_FALSE(display.content_scale.has_value());
}

TEST_CASE("the original positional window fields retain their aggregate positions")
{
	const ApplicationOptions options{ L"FixtureClass", L"Fixture title",
		ScreenResolution::s_1280_720, std::nullopt };
	CHECK(options.window_class_name == L"FixtureClass");
	CHECK(options.window_title == L"Fixture title");
	CHECK(options.scripted_gamepad_source == nullptr);
}

TEST_CASE("the optional icon leaves all prior aggregate fields in place")
{
	ScriptedGamepadSource source;
	const ApplicationOptions application{ L"FixtureClass", L"Fixture title",
		ScreenResolution::s_1280_720, std::nullopt, false, true, true, false,
		60, true, 1, 1, 4, 320, 200, &source };
	CHECK(application.scripted_gamepad_source == &source);
	CHECK_FALSE(application.window_icon_resource.has_value());
	const WindowOptions window{ L"FixtureClass", L"Fixture title", Vector2I(640, 360),
		false, false, true, false, 320, 200 };
	CHECK(window.min_window_height == 200);
	CHECK_FALSE(window.window_icon_resource.has_value());
}

TEST_CASE("the thread ceiling defaults to what the machine reports")
{
	// This number is a property of the MACHINE, and not the renderer's view
	// capacity or the partition count: no one literal serves all three.
	CHECK(default_thread_count() >= 1);

	const ApplicationOptions options;
	CHECK(options.max_threads == default_thread_count());
	CHECK(options.max_threads >= options.min_threads);
}

TEST_CASE("the view capacity is a layout number, and independent of the pool")
{
	// Four-player split-screen is the widest layout either client has, and it
	// does not move when the machine changes. A build on a 32-thread part and a
	// build on a 2-thread part size their per-view recording state identically.
	const ApplicationOptions options;
	CHECK(options.view_capacity == 1);
}

TEST_CASE("a view capacity below one is rejected, naming the field")
{
	ApplicationOptions options;

	options.view_capacity = 0;
	CHECK_THROWS_AS(options.validate(), std::invalid_argument);

	options.view_capacity = -1;
	CHECK_THROWS_AS(options.validate(), std::invalid_argument);

	// Named, not merely rejected: Renderer::create_device throws on the same
	// value, and the difference between the two messages is whether the reader
	// is told which of their own fields to go and look at.
	try
	{
		options.validate();
		FAIL("validate() accepted a view capacity of -1");
	}
	catch (const std::invalid_argument& error)
	{
		const std::string message = error.what();
		CHECK(message.find("view_capacity") != std::string::npos);
	}
}

TEST_CASE("a zero frame rate or thread minimum, inverted thread range, zero window minimum or empty class name is rejected")
{
	// Each of these would otherwise fail after startup: at a divisor, in an
	// inverted thread range or at a window class with no name.
	{
		ApplicationOptions options;
		options.target_fps = 0;
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.min_threads = 0;
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.min_threads = 4;
		options.max_threads = 2;
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.min_window_width = 0;
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.window_class_name.clear();
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
}


TEST_CASE("accepted frame rates always produce an advancing timer period")
{
	ApplicationOptions options;
	options.target_fps = static_cast<int>(StepTimer::TicksPerSecond);
	CHECK_NOTHROW(options.validate());
	CHECK(StepTimer::SecondsToTicks(1.0 / options.target_fps) == 1);
	++options.target_fps;
	CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	StepTimer timer;
	CHECK_THROWS_AS(timer.SetTargetElapsedSeconds(1.0 / options.target_fps), std::invalid_argument);
}

TEST_CASE("the window an Application opens carries every window field of its options")
{
	ApplicationOptions options;
	options.window_class_name = L"WindowOptionsForClass";
	options.window_title = L"Window options for";
	options.window_icon_resource = L"NamedGameIcon";
	options.client_size = Vector2I(900, 500);
	options.fullscreen = true;
	options.visible = false;
	options.cursor_visible = false;
	options.cursor_confined = true;
	options.cursor_shape = CursorShape::hand;
	options.min_window_width = 400;
	options.min_window_height = 300;

	// The size passed, not options.client_size: the caller decides it.
	const WindowOptions window = window_options_for(options, Vector2I(640, 360));
	CHECK(window.window_class_name == options.window_class_name);
	CHECK(window.window_title == options.window_title);
	CHECK(window.window_icon_resource == options.window_icon_resource);
	CHECK(window.client_size == Vector2I(640, 360));
	CHECK(window.fullscreen);
	CHECK_FALSE(window.visible);
	CHECK_FALSE(window.cursor_visible);
	CHECK(window.cursor_confined);
	CHECK(window.cursor_shape == CursorShape::hand);
	CHECK(window.min_window_width == 400);
	CHECK(window.min_window_height == 300);

	// And from the defaults, the window a game that sets nothing gets.
	const ApplicationOptions defaults;
	const WindowOptions plain = window_options_for(defaults, Vector2I(320, 200));
	CHECK(plain.window_class_name == defaults.window_class_name);
	CHECK(plain.window_title == defaults.window_title);
	CHECK_FALSE(plain.window_icon_resource.has_value());
	CHECK(plain.fullscreen == defaults.fullscreen);
	CHECK(plain.visible == defaults.visible);
	CHECK(plain.cursor_visible == defaults.cursor_visible);
	CHECK(plain.cursor_confined == defaults.cursor_confined);
	CHECK(plain.cursor_shape == defaults.cursor_shape);
	CHECK(plain.min_window_width == defaults.min_window_width);
	CHECK(plain.min_window_height == defaults.min_window_height);
}

TEST_CASE("cursor selection is requested state independent of visibility and confinement")
{
	ApplicationOptions options;
	options.max_threads = 1;
	Application app(options);
	CHECK_FALSE(app.cursor_shape().has_value());
	app.set_cursor_visible(false);
	app.set_cursor_confined(true);
	app.set_cursor_shape(CursorShape::text);
	CHECK(app.cursor_shape() == CursorShape::text);
	CHECK_FALSE(app.cursor_visible());
	CHECK(app.cursor_confined());
	app.set_cursor_visible(true);
	CHECK(app.cursor_shape() == CursorShape::text);
	CHECK_THROWS_AS(app.set_cursor_shape(static_cast<CursorShape>(99)), std::invalid_argument);
	CHECK(app.cursor_shape() == CursorShape::text);
	app.set_cursor_shape(std::nullopt);
	CHECK_FALSE(app.cursor_shape().has_value());
	CHECK(app.cursor_confined());
	options.cursor_shape = static_cast<CursorShape>(-1);
	CHECK_THROWS_WITH_AS(options.validate(),
		"cursor_shape must be a supported CursorShape or null.", std::invalid_argument);
	CHECK_THROWS_AS(Application{ options }, std::invalid_argument);
}

TEST_CASE("a client size is optional, and refused below the minimum window size by name")
{
	{
		const ApplicationOptions options;
		CHECK_FALSE(options.client_size.has_value());
	}
	{
		ApplicationOptions options;
		options.client_size = Vector2I(1366, 768);
		CHECK_NOTHROW(options.validate());
		options.client_size = Vector2I(options.min_window_width,
			options.min_window_height);
		CHECK_NOTHROW(options.validate());
	}

	const auto refused_naming = [](const ApplicationOptions& options,
		const char* field)
		{
			try
			{
				options.validate();
				FAIL("validate() accepted a client size below the minimum");
			}
			catch (const std::invalid_argument& error)
			{
				const std::string message = error.what();
				CHECK(message.find("client_size") != std::string::npos);
				CHECK(message.find(field) != std::string::npos);
			}
		};

	ApplicationOptions options;
	options.client_size = Vector2I(options.min_window_width - 1, 600);
	refused_naming(options, "min_window_width");
	options.client_size = Vector2I(800, options.min_window_height - 1);
	refused_naming(options, "min_window_height");
	options.client_size = Vector2I(0, 0);
	refused_naming(options, "min_window_width");
}

TEST_CASE("Application guards run and resolution calls before initialize")
{
	ApplicationOptions options;
	options.max_threads = 1;
	Application app(options);
	CHECK_THROWS_AS(app.run(nullptr), std::logic_error);
	CHECK_NOTHROW(app.set_resolution(ScreenResolution::s_1280_720));
	CHECK_NOTHROW(app.set_resolution(Vector2I(800, 600)));
	CHECK_NOTHROW(app.set_fullscreen(true));
}

TEST_CASE("ApplicationOptions::validate rejects embedded NUL in class name and invalid or undersized resolution")
{
	{
		ApplicationOptions options;
		options.window_class_name = std::wstring(L"Bad\0Name", 8);
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.resolution = static_cast<ScreenResolution>(99);
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
	{
		ApplicationOptions options;
		options.resolution = ScreenResolution::s_1280_720;
		options.min_window_width = 1600;
		CHECK_THROWS_AS(options.validate(), std::invalid_argument);
	}
}
