#include <doctest/doctest.h>

#include "engine/input/gamepad.h"
#include "engine/input/gamepad_reader.h"
#include "engine/input/scripted_gamepad_source.h"
#include "engine/input/sdl3/sdl_gamepad.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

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
		const struct ButtonCase
		{
			bool SdlGamepadSnapshot::* field;
			GamepadButton expected;
		} cases[] = {
			{ &SdlGamepadSnapshot::south, GamepadButton::a },
			{ &SdlGamepadSnapshot::east, GamepadButton::b },
			{ &SdlGamepadSnapshot::west, GamepadButton::x },
			{ &SdlGamepadSnapshot::north, GamepadButton::y },
			{ &SdlGamepadSnapshot::left_shoulder, GamepadButton::left_shoulder },
			{ &SdlGamepadSnapshot::right_shoulder, GamepadButton::right_shoulder },
			{ &SdlGamepadSnapshot::left_stick, GamepadButton::left_stick },
			{ &SdlGamepadSnapshot::right_stick, GamepadButton::right_stick },
			{ &SdlGamepadSnapshot::back, GamepadButton::back },
			{ &SdlGamepadSnapshot::start, GamepadButton::start },
			{ &SdlGamepadSnapshot::dpad_up, GamepadButton::dpad_up },
			{ &SdlGamepadSnapshot::dpad_down, GamepadButton::dpad_down },
			{ &SdlGamepadSnapshot::dpad_left, GamepadButton::dpad_left },
			{ &SdlGamepadSnapshot::dpad_right, GamepadButton::dpad_right },
		};
		for (const ButtonCase& button_case : cases)
		{
			SdlGamepadSnapshot snapshot;
			snapshot.connected = true;
			snapshot.*(button_case.field) = true;
			const GamepadState state = gamepad_state_from_sdl(snapshot);
			CHECK(state.buttons == gamepad_button_bit(button_case.expected));
		}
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
		CHECK(sdl_rumble_level(std::numeric_limits<float>::quiet_NaN()) == 0u);
		CHECK(sdl_rumble_level(std::numeric_limits<float>::infinity()) == 0u);
		CHECK(sdl_rumble_level(-std::numeric_limits<float>::infinity()) == 0u);
		CHECK(sdl_rumble_duration_milliseconds(-1.0f) == 0u);
		CHECK(sdl_rumble_duration_milliseconds(0.25f) == 250u);
		CHECK(sdl_rumble_duration_milliseconds(std::numeric_limits<float>::quiet_NaN()) == 0u);
		CHECK(sdl_rumble_duration_milliseconds(std::numeric_limits<float>::infinity()) == 0u);
		CHECK(sdl_rumble_duration_milliseconds(1.0e9f) == static_cast<Uint32>(std::lround(max_vibration_seconds * 1000.0f)));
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

	TEST_CASE("scripted GamepadReader does not initialize SDL gamepad subsystem")
	{
		const bool already_initialized = (SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD) != 0u;
		ScriptedGamepadSource source;
		GamepadReader reader(source);
		reader.sample();
		CHECK_FALSE(reader.read(0).connected);
		if (!already_initialized)
		{
			CHECK((SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD) == 0u);
		}
	}

	TEST_CASE("SDL3 GamepadReader observes a virtual gamepad across connect, suspend, resume, rumble, and detach")
	{
		const bool had_gamepad = (SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD) != 0u;
		if (!had_gamepad)
		{
			REQUIRE(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
		}
		struct CleanupVirtualPad
		{
			SDL_JoystickID id = 0;
			bool quit_subsystem = false;
			void detach()
			{
				if (id != 0)
				{
					SDL_DetachVirtualJoystick(id);
					id = 0;
				}
			}
			~CleanupVirtualPad()
			{
				detach();
				if (quit_subsystem) { SDL_QuitSubSystem(SDL_INIT_GAMEPAD); }
			}
		} cleanup{ 0, !had_gamepad };

		GamepadReader reader;
		reader.sample();
		bool already_connected[Gamepads::max_count] = {};
		for (int index = 0; index < Gamepads::max_count; ++index)
		{
			already_connected[index] = reader.read(index).connected;
		}

		struct RumbleLog
		{
			std::vector<std::pair<Uint16, Uint16>> calls;
		} rumble_log;
		SDL_VirtualJoystickDesc desc;
		SDL_INIT_INTERFACE(&desc);
		desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
		desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
		desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
		desc.name = "Labrador Virtual Test Pad";
		desc.userdata = &rumble_log;
		desc.Rumble = [](void* userdata, Uint16 low, Uint16 high) -> bool
		{
			static_cast<RumbleLog*>(userdata)->calls.emplace_back(low, high);
			return true;
		};
		cleanup.id = SDL_AttachVirtualJoystick(&desc);
		REQUIRE(cleanup.id != 0);

		reader.sample();
		int slot = -1;
		for (int index = 0; index < Gamepads::max_count; ++index)
		{
			if (reader.read(index).connected && !already_connected[index])
			{
				slot = index;
				break;
			}
		}
		REQUIRE(slot >= 0);
		CHECK(reader.vibrate(slot, Vibration{ 0.5f, 0.25f, 0.1f }));
		REQUIRE_FALSE(rumble_log.calls.empty());
		CHECK(rumble_log.calls.back().first > 0);
		CHECK(rumble_log.calls.back().second > 0);
		reader.suspend();
		CHECK(rumble_log.calls.back() == std::pair<Uint16, Uint16>{ 0, 0 });
		reader.sample();
		CHECK_FALSE(reader.read(slot).connected);
		reader.resume();
		reader.sample();
		CHECK(reader.read(slot).connected);
		CHECK(reader.vibrate(slot, Vibration{ 0.4f, 0.4f, 0.2f }));
		reader.stop_vibration(slot);
		CHECK(rumble_log.calls.back() == std::pair<Uint16, Uint16>{ 0, 0 });
		// Detach while vibrating: slot clears cleanly and further vibrate requests are refused.
		CHECK(reader.vibrate(slot, Vibration{ 0.6f, 0.6f, 0.2f }));
		cleanup.detach();
		reader.sample();
		CHECK_FALSE(reader.read(slot).connected);
		CHECK_FALSE(reader.vibrate(slot, Vibration{ 0.6f, 0.6f, 0.2f }));
	}
}
