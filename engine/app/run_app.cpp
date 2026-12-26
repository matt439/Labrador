#include "engine/app/run_app.h"

#if defined(_WIN32)
#include <Windows.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten/em_js.h>
#endif

#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

namespace labrador
{
	namespace
	{
#if defined(_WIN32)
		std::wstring utf8_to_wide(std::string_view text)
		{
			if (text.empty())
			{
				return {};
			}
			const int required = MultiByteToWideChar(
				CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
			if (required <= 0)
			{
				return {};
			}
			std::wstring wide(static_cast<std::size_t>(required), L'\0');
			MultiByteToWideChar(
				CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), required);
			return wide;
		}
#elif defined(__EMSCRIPTEN__)
		EM_JS(void, labrador_report_page_error, (const char* message), {
			if (typeof Module !== "undefined" && typeof Module.onError === "function") {
				Module.onError(UTF8ToString(message));
			}
		});
#endif

		bool is_command_whitespace(wchar_t ch) noexcept
		{
			return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n';
		}

		class SmokeTestWrapper final : public State
		{
		public:
			SmokeTestWrapper(Application* app, std::unique_ptr<State> inner,
				std::uint64_t frame_count) :
				app_(app), inner_(std::move(inner)), frame_count_(frame_count)
			{
			}

			void init() override
			{
				this->inner_->set_context(this->context());
				this->inner_->init();
			}

			void update(float dt) override
			{
				this->inner_->update(dt);
				if (!this->quit_ &&
					this->app_->frame_timings().frame >= this->frame_count_)
				{
					this->app_->quit();
					this->quit_ = true;
				}
			}

			void draw(Renderer& renderer) const override
			{
				this->inner_->draw(renderer);
			}

			bool covers_screen() const override
			{
				return this->inner_->covers_screen();
			}

			void on_suspend() override { this->inner_->on_suspend(); }
			void on_resume() override { this->inner_->on_resume(); }
			void on_activated() override { this->inner_->on_activated(); }
			void on_deactivated() override { this->inner_->on_deactivated(); }
			bool on_close_requested() override { return this->inner_->on_close_requested(); }

			void on_window_size_changed(int width, int height) override
			{
				this->inner_->on_window_size_changed(width, height);
			}

		private:
			Application* app_ = nullptr;
			std::unique_ptr<State> inner_ = nullptr;
			std::uint64_t frame_count_ = 30;
			bool quit_ = false;
		};
	}

	void report_startup_error(std::string_view title, std::string_view message,
		bool show_dialog) noexcept
	{
		const std::string_view resolved_title =
			title.empty() ? std::string_view("Application failure") : title;
		std::fprintf(stderr, "%.*s: %.*s\n",
			static_cast<int>(resolved_title.size()), resolved_title.data(),
			static_cast<int>(message.size()),
			message.empty() ? "" : message.data());
		std::fflush(stderr);

#if defined(_WIN32)
		try
		{
			const std::wstring wide_title = utf8_to_wide(resolved_title);
			const std::wstring wide_message = utf8_to_wide(message);
			if (IsDebuggerPresent())
			{
				std::wstring debug_line = wide_title;
				debug_line += L": ";
				debug_line += wide_message;
				debug_line += L"\n";
				OutputDebugStringW(debug_line.c_str());
			}
			if (show_dialog && GetConsoleWindow() == nullptr)
			{
				MessageBoxW(nullptr, wide_message.c_str(), wide_title.c_str(),
					MB_OK | MB_ICONERROR);
			}
		}
		catch (...)
		{
		}
#elif defined(__EMSCRIPTEN__)
		(void)show_dialog;
		try
		{
			const std::string line(message);
			labrador_report_page_error(line.c_str());
		}
		catch (...)
		{
		}
#else
		(void)show_dialog;
#endif
	}

	bool has_smoke_test_flag(int argc, const char* const* argv) noexcept
	{
		if (argv == nullptr || argc <= 1)
		{
			return false;
		}
		for (int index = 1; index < argc; ++index)
		{
			if (argv[index] != nullptr && std::string_view(argv[index]) == "--smoke-test")
			{
				return true;
			}
		}
		return false;
	}

	bool has_smoke_test_flag(std::wstring_view command_line) noexcept
	{
		std::size_t index = 0;
		const std::size_t size = command_line.size();
		while (index < size)
		{
			while (index < size && is_command_whitespace(command_line[index]))
			{
				++index;
			}
			if (index >= size)
			{
				break;
			}
			const std::size_t start = index;
			while (index < size && !is_command_whitespace(command_line[index]))
			{
				++index;
			}
			if (command_line.substr(start, index - start) == L"--smoke-test")
			{
				return true;
			}
		}
		return false;
	}

	std::unique_ptr<State> wrap_smoke_test_state(Application& app,
		std::unique_ptr<State> state, std::uint64_t frame_count)
	{
		if (state == nullptr)
		{
			throw std::invalid_argument(
				"wrap_smoke_test_state requires a non-null state");
		}
		return std::make_unique<SmokeTestWrapper>(&app, std::move(state), frame_count);
	}
}
