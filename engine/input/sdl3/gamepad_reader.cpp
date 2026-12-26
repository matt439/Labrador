#include "engine/input/gamepad_reader.h"

#include "engine/core/diagnostic.h"
#include "engine/input/gamepads.h"
#include "engine/input/scripted_gamepad_source.h"
#include "engine/input/sdl3/sdl_gamepad.h"
#include "engine/input/vibration_output.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>

namespace labrador
{
	namespace
	{
#if defined(_WIN32)
		// SDL 3.4.14's HIDAPI_UpdateDiscovery() pumps its hidden notification
		// HWND when SDL_INIT_VIDEO is not initialized via PeekMessage(PM_NOREMOVE)
		// + GetMessageA(hwnd). In Win32, PeekMessage/GetMessage always return a
		// pending WM_QUIT regardless of the HWND filter, so GetMessageA silently
		// dequeues and discards any WM_QUIT posted earlier in the same tick
		// (for example when a state calls Application::quit() during a
		// multi-step fixed update). Pop and re-post any pending WM_QUIT around
		// SDL gamepad subsystem calls so the host Win32 loop still sees it.
		struct PreserveWin32QuitMessage
		{
			bool had_quit = false;
			int exit_code = 0;

			PreserveWin32QuitMessage() noexcept
			{
				MSG message = {};
				if (PeekMessageW(&message, nullptr, WM_QUIT, WM_QUIT,
					PM_REMOVE | PM_NOYIELD) != FALSE &&
					message.message == WM_QUIT)
				{
					this->had_quit = true;
					this->exit_code = static_cast<int>(message.wParam);
				}
			}

			~PreserveWin32QuitMessage()
			{
				if (this->had_quit)
				{
					PostQuitMessage(this->exit_code);
				}
			}

			PreserveWin32QuitMessage(const PreserveWin32QuitMessage&) = delete;
			PreserveWin32QuitMessage& operator=(const PreserveWin32QuitMessage&) = delete;
		};
#endif

		bool init_sdl_gamepad_subsystem()
		{
#if defined(_WIN32)
			const PreserveWin32QuitMessage preserve_quit;
#endif
			return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
		}

		struct SdlGamepadSubsystem
		{
			bool ok = false;

			SdlGamepadSubsystem() :
				ok(init_sdl_gamepad_subsystem())
			{
				if (!this->ok)
				{
					report_diagnostic(
						std::string("SDL_InitSubSystem(SDL_INIT_GAMEPAD) failed: ") +
						SDL_GetError() + "\n");
				}
			}

			~SdlGamepadSubsystem()
			{
				if (this->ok)
				{
#if defined(_WIN32)
					const PreserveWin32QuitMessage preserve_quit;
#endif
					SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
					if (SDL_WasInit(0u) == 0u)
					{
						SDL_Quit();
					}
				}
			}

			SdlGamepadSubsystem(const SdlGamepadSubsystem&) = delete;
			SdlGamepadSubsystem& operator=(const SdlGamepadSubsystem&) = delete;
		};

		struct SdlFreeDeleter
		{
			void operator()(SDL_JoystickID* ids) const noexcept
			{
				SDL_free(ids);
			}
		};

		struct SdlGamepadHandles
		{
			std::array<SDL_Gamepad*, Gamepads::max_count> pads = {};

			SdlGamepadHandles() = default;
			SdlGamepadHandles(const SdlGamepadHandles&) = delete;
			SdlGamepadHandles& operator=(const SdlGamepadHandles&) = delete;

			~SdlGamepadHandles()
			{
				for (SDL_Gamepad*& pad : this->pads)
				{
					if (pad != nullptr)
					{
						SDL_CloseGamepad(pad);
						pad = nullptr;
					}
				}
			}

			void close(int slot)
			{
				if (this->pads[slot] != nullptr)
				{
					SDL_CloseGamepad(this->pads[slot]);
					this->pads[slot] = nullptr;
				}
			}
		};

		struct SdlVibration
		{
			SdlGamepadHandles* handles = nullptr;

			bool send(int slot, const Vibration& vibration)
			{
				SDL_Gamepad* pad = this->handles->pads[slot];
				if (pad == nullptr)
				{
					return false;
				}
				return SDL_RumbleGamepad(pad,
					sdl_rumble_level(vibration.low_frequency),
					sdl_rumble_level(vibration.high_frequency),
					sdl_rumble_duration_milliseconds(vibration.seconds));
			}

			void stop(int slot)
			{
				SDL_Gamepad* pad = this->handles->pads[slot];
				if (pad != nullptr)
				{
					static_cast<void>(SDL_RumbleGamepad(pad, 0, 0, 0));
				}
			}
		};

		SdlGamepadSnapshot read_sdl_pad(SDL_Gamepad* pad)
		{
			SdlGamepadSnapshot snapshot;
			if (pad == nullptr || !SDL_GamepadConnected(pad))
			{
				return snapshot;
			}

			snapshot.connected = true;
			snapshot.left_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
			snapshot.left_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
			snapshot.right_x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
			snapshot.right_y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
			snapshot.left_trigger =
				SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
			snapshot.right_trigger =
				SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

			snapshot.south = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH);
			snapshot.east = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST);
			snapshot.west = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_WEST);
			snapshot.north = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_NORTH);
			snapshot.left_shoulder =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
			snapshot.right_shoulder =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
			snapshot.left_stick =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_STICK);
			snapshot.right_stick =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
			snapshot.back = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK);
			snapshot.start = SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START);
			snapshot.dpad_up =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
			snapshot.dpad_down =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
			snapshot.dpad_left =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
			snapshot.dpad_right =
				SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
			return snapshot;
		}
	}

	struct GamepadReader::Impl
	{
		// Declaration order is load-bearing: vibration stops motors first,
		// then handles close, then SDL_QuitSubSystem(SDL_INIT_GAMEPAD) runs.
		SdlGamepadSubsystem subsystem;
		bool suspended = false;
		bool unobserved_suspend = false;
		std::uint64_t discontinuity_epoch = 0;
		SdlGamepadSlots slot_ids = {};
		SdlGamepadHandles handles;
		GamepadState states[Gamepads::max_count];
		detail::VibrationOutput<SdlVibration> vibration{
			SdlVibration{ &this->handles } };
	};

	GamepadReader::GamepadReader() :
		impl_(std::make_unique<Impl>())
	{
	}

	GamepadReader::GamepadReader(ScriptedGamepadSource& source) :
		scripted_(&source)
	{
		source.attach();
	}

	GamepadReader::~GamepadReader()
	{
		if (this->scripted_)
		{
			this->scripted_->detach();
		}
	}

	GamepadReader::GamepadReader(GamepadReader&& other) noexcept :
		impl_(std::move(other.impl_)),
		scripted_(std::exchange(other.scripted_, nullptr))
	{
	}

	GamepadReader& GamepadReader::operator=(GamepadReader&& other) noexcept
	{
		if (this != &other)
		{
			if (this->scripted_)
			{
				this->scripted_->detach();
			}
			this->impl_ = std::move(other.impl_);
			this->scripted_ = std::exchange(other.scripted_, nullptr);
		}
		return *this;
	}

	void GamepadReader::sample()
	{
		if (this->scripted_)
		{
			this->scripted_->sample();
			return;
		}

		if (this->impl_->suspended)
		{
			this->impl_->unobserved_suspend = false;
			for (GamepadState& state : this->impl_->states)
			{
				state = GamepadState();
			}
			return;
		}

		const double now = detail::vibration_clock_seconds();
		if (!this->impl_->subsystem.ok)
		{
			for (int slot = 0; slot < Gamepads::max_count; ++slot)
			{
				this->impl_->states[slot] = GamepadState();
				this->impl_->vibration.sampled(slot, false, now);
			}
			return;
		}

		{
#if defined(_WIN32)
			const PreserveWin32QuitMessage preserve_quit;
#endif
			SDL_UpdateGamepads();
			// Drain joystick/gamepad events so builds that do not pump SDL's
			// event queue (Win32 window + SDL3 input) cannot hit the 65,535-event cap.
			SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION,
				SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);
		}

		int count = 0;
		const std::unique_ptr<SDL_JoystickID, SdlFreeDeleter> raw_ids(
			SDL_GetGamepads(&count));
		std::span<const SDL_JoystickID> present;
		if (raw_ids && count > 0)
		{
			std::sort(raw_ids.get(), raw_ids.get() + count);
			present = std::span<const SDL_JoystickID>(
				raw_ids.get(), static_cast<std::size_t>(count));
		}

		const SdlGamepadSlots previous_ids = this->impl_->slot_ids;
		SdlGamepadSlots next_ids = previous_ids;
		assign_sdl_gamepad_slots(next_ids, present);

		// Stop vibration on departed or replaced slots BEFORE closing/replacing
		// handles so the stop request hits the old pad, matching Web.
		for (int slot = 0; slot < Gamepads::max_count; ++slot)
		{
			if (next_ids[slot] != previous_ids[slot])
			{
				this->impl_->vibration.sampled(slot, false, now);
			}
		}

		this->impl_->slot_ids = next_ids;

		for (int slot = 0; slot < Gamepads::max_count; ++slot)
		{
			const SDL_JoystickID id = this->impl_->slot_ids[slot];
			if (id != previous_ids[slot])
			{
				this->impl_->handles.close(slot);
				if (id != no_sdl_gamepad)
				{
					this->impl_->handles.pads[slot] = SDL_OpenGamepad(id);
					if (this->impl_->handles.pads[slot] == nullptr)
					{
						this->impl_->slot_ids[slot] = no_sdl_gamepad;
					}
				}
			}

			const SdlGamepadSnapshot snapshot =
				read_sdl_pad(this->impl_->handles.pads[slot]);
			this->impl_->states[slot] = gamepad_state_from_sdl(snapshot);

			const bool same_pad =
				this->impl_->slot_ids[slot] != no_sdl_gamepad &&
				this->impl_->slot_ids[slot] == previous_ids[slot] &&
				this->impl_->states[slot].connected;
			if (this->impl_->slot_ids[slot] == previous_ids[slot])
			{
				this->impl_->vibration.sampled(slot, same_pad, now);
			}
		}
	}

	GamepadState GamepadReader::read(int slot) const
	{
		if (this->scripted_)
		{
			return this->scripted_->read(slot);
		}

		if (slot < 0 || slot >= Gamepads::max_count)
		{
			return GamepadState();
		}
		return this->impl_->states[slot];
	}

	void GamepadReader::suspend()
	{
		if (this->scripted_)
		{
			this->scripted_->suspend();
			return;
		}

		this->impl_->vibration.suspend();
		if (!this->impl_->suspended)
		{
			this->impl_->unobserved_suspend = true;
		}
		this->impl_->suspended = true;
	}

	void GamepadReader::resume()
	{
		if (this->scripted_)
		{
			this->scripted_->resume();
			return;
		}

		if (this->impl_->unobserved_suspend)
		{
			++this->impl_->discontinuity_epoch;
			this->impl_->unobserved_suspend = false;
		}
		this->impl_->suspended = false;
		this->impl_->vibration.resume();
	}

	std::uint64_t GamepadReader::discontinuity_epoch() const
	{
		if (this->scripted_)
		{
			return this->scripted_->discontinuity_epoch();
		}
		return this->impl_->discontinuity_epoch;
	}

	bool GamepadReader::vibrate(int slot, const Vibration& vibration)
	{
		if (this->scripted_)
		{
			return this->scripted_->vibrate(slot, vibration);
		}

		check_vibration(vibration);
		return this->impl_->vibration.start(slot, vibration,
			detail::vibration_clock_seconds());
	}

	void GamepadReader::stop_vibration(int slot)
	{
		if (this->scripted_)
		{
			this->scripted_->stop_vibration(slot);
			return;
		}

		this->impl_->vibration.stop(slot);
	}
}
