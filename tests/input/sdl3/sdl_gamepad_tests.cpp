#include <doctest/doctest.h>

#include "engine/input/gamepad.h"
#include "engine/input/gamepad_reader.h"
#include "engine/input/sdl3/sdl_gamepad.h"

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <array>
#include <cstdint>
#include <utility>

using namespace labrador;

TEST_SUITE("SdlGamepadTests")
{
	TEST_CASE("disconnected snapshot returns a completely neutral state")
	{
		SdlGamepadSnapshot snapshot;
		snapshot.connected = false;
		snapshot.left_x = 32767;
		snapshot.left_trigger = 32767;
		snapshot.south = true;

		const GamepadState state = gamepad_state_from_sdl(snapshot);
		CHECK_FALSE(state.connected);
		CHECK(state.left_stick == Vector2F::zero);
		CHECK(state.right_stick == Vector2F::zero);
		CHECK(state.left_trigger == 0.0f);
		CHECK(state.right_trigger == 0.0f);
		CHECK(state.buttons == 0u);
	}

	TEST_CASE("axes normalize without backend deadzone and keep +y down")
	{
		SdlGamepadSnapshot snapshot;
		snapshot.connected = true;
		snapshot.left_x = -32768;
		snapshot.left_y = 32767;
		snapshot.right_x = 100;
		snapshot.right_y = -100;
		snapshot.left_trigger = 32767;
		snapshot.right_trigger = -500;

		const GamepadState state = gamepad_state_from_sdl(snapshot);
		CHECK(state.connected);
		CHECK(state.left_stick.x == doctest::Approx(-1.0f));
		CHECK(state.left_stick.y == doctest::Approx(1.0f));
		CHECK(state.right_stick.x == doctest::Approx(100.0f / 32767.0f));
		CHECK(state.right_stick.y == doctest::Approx(-100.0f / 32768.0f));
		CHECK(state.left_trigger == doctest::Approx(1.0f));
		CHECK(state.right_trigger == 0.0f);
	}

	TEST_CASE("all 14 positional buttons map to their GamepadButton bits")
	{
		SdlGamepadSnapshot snapshot;
		snapshot.connected = true;
		snapshot.south = true;
		snapshot.east = true;
		snapshot.west = true;
		snapshot.north = true;
		snapshot.left_shoulder = true;
		snapshot.right_shoulder = true;
		snapshot.left_stick = true;
		snapshot.right_stick = true;
		snapshot.back = true;
		snapshot.start = true;
		snapshot.dpad_up = true;
		snapshot.dpad_down = true;
		snapshot.dpad_left = true;
		snapshot.dpad_right = true;

		const GamepadState state = gamepad_state_from_sdl(snapshot);
		CHECK(state.buttons == 0x3FFFu);
		CHECK((state.buttons & gamepad_button_bit(GamepadButton::a)) != 0u);
		CHECK((state.buttons & gamepad_button_bit(GamepadButton::b)) != 0u);
		CHECK((state.buttons & gamepad_button_bit(GamepadButton::x)) != 0u);
		CHECK((state.buttons & gamepad_button_bit(GamepadButton::y)) != 0u);
	}

	TEST_CASE("slot assignment preserves connected slots and reuses the lowest free slot")
	{
		SdlGamepadSlots slots = {};
		const std::array<SDL_JoystickID, 2> initial = { 10, 20 };
		assign_sdl_gamepad_slots(slots, initial);
		CHECK(slots == SdlGamepadSlots{ 10, 20, 0, 0 });

		// Pad 10 leaves; pad 20 stays in slot 1.
		const std::array<SDL_JoystickID, 1> after_leave = { 20 };
		assign_sdl_gamepad_slots(slots, after_leave);
		CHECK(slots == SdlGamepadSlots{ 0, 20, 0, 0 });

		// Pad 30 arrives and takes the lowest free slot (slot 0).
		const std::array<SDL_JoystickID, 2> after_join = { 20, 30 };
		assign_sdl_gamepad_slots(slots, after_join);
		CHECK(slots == SdlGamepadSlots{ 30, 20, 0, 0 });

		// Five pads present: fifth waits unseen until a slot frees.
		const std::array<SDL_JoystickID, 5> five = { 20, 30, 40, 50, 60 };
		assign_sdl_gamepad_slots(slots, five);
		CHECK(slots == SdlGamepadSlots{ 30, 20, 40, 50 });

		const std::array<SDL_JoystickID, 4> four_after_drop = { 20, 40, 50, 60 };
		assign_sdl_gamepad_slots(slots, four_after_drop);
		CHECK(slots == SdlGamepadSlots{ 60, 20, 40, 50 });
	}

	TEST_CASE("rumble helpers clamp levels and durations")
	{
		CHECK(sdl_rumble_level(-0.5f) == 0u);
		CHECK(sdl_rumble_level(0.0f) == 0u);
		CHECK(sdl_rumble_level(1.0f) == 65535u);
		CHECK(sdl_rumble_level(2.0f) == 65535u);
		CHECK(sdl_rumble_duration_ms(-1.0f) == 0u);
		CHECK(sdl_rumble_duration_ms(0.25f) == 250u);
	}

	TEST_CASE("GamepadReader lifecycle works without a physical controller")
	{
		GamepadReader reader;
		reader.sample();
		reader.suspend();
		reader.sample();
		CHECK_FALSE(reader.read(0).connected);
		CHECK_FALSE(reader.vibrate(0, Vibration{ 0.5f, 0.5f, 0.1f }));
		reader.resume();
		reader.stop_vibration(0);

		GamepadReader moved(std::move(reader));
		moved.sample();
		CHECK_FALSE(moved.read(-1).connected);
		CHECK_FALSE(moved.read(Gamepads::max_count).connected);
	}

#if defined(_WIN32)
	TEST_CASE("SDL3 GamepadReader preserves a pending Win32 WM_QUIT message")
	{
		PostQuitMessage(42);
		{
			GamepadReader reader;
			reader.sample();
		}
		MSG message = {};
		REQUIRE(PeekMessageW(&message, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) != FALSE);
		CHECK(message.message == WM_QUIT);
		CHECK(static_cast<int>(message.wParam) == 42);
	}
#endif
}
