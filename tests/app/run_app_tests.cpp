#include <doctest/doctest.h>

#include "engine/app/run_app.h"
#include "engine/core/state.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace labrador;

TEST_CASE("run_app reports invalid ApplicationOptions through on_error and returns 1")
{
	report_startup_error({}, std::string_view{}, false);
	ApplicationOptions options;
	options.target_fps = 0;

	std::string reported;
	bool factory_called = false;
	const int exit_code = run_app(
		std::move(options),
		[&](Application&) -> std::unique_ptr<State>
		{
			factory_called = true;
			return nullptr;
		},
		{},
		[&](std::string_view message)
		{
			reported.assign(message.begin(), message.end());
		});

	CHECK(exit_code == 1);
	CHECK_FALSE(factory_called);
	CHECK_FALSE(reported.empty());
}

#if defined(LABRADOR_TEST_APP_NATIVE_NULL) || defined(LABRADOR_TEST_APP_NULL)
namespace
{
	class QuitOnFirstUpdateState final : public State
	{
	public:
		QuitOnFirstUpdateState(Application* app, bool* inited, bool* updated) :
			app_(app), inited_(inited), updated_(updated)
		{
		}

		void init() override
		{
			*this->inited_ = true;
		}

		void update(float /*dt*/) override
		{
			*this->updated_ = true;
			this->app_->quit();
		}

		void draw(Renderer& /*renderer*/) const override {}

	private:
		Application* app_ = nullptr;
		bool* inited_ = nullptr;
		bool* updated_ = nullptr;
	};
}

TEST_CASE("run_app runs a hidden application to clean exit on null backends")
{
	ApplicationOptions options;
	options.window_class_name = L"LabradorRunAppCleanExitClass";
	options.visible = false;
	options.view_capacity = 1;
	options.max_threads = 1;

	bool inited = false;
	bool updated = false;
	bool error_called = false;

	const int exit_code = run_app(
		std::move(options),
		[&](Application& app) -> std::unique_ptr<State>
		{
			return std::make_unique<QuitOnFirstUpdateState>(&app, &inited, &updated);
		},
		{},
		[&](std::string_view)
		{
			error_called = true;
		});

	CHECK(exit_code == 0);
	CHECK(inited);
	CHECK(updated);
	CHECK_FALSE(error_called);
}

TEST_CASE("run_app catches exceptions from the first-state factory")
{
	ApplicationOptions options;
	options.window_class_name = L"LabradorRunAppFactoryThrowClass";
	options.visible = false;
	options.view_capacity = 1;
	options.max_threads = 1;

	std::string reported;
	const int exit_code = run_app(
		std::move(options),
		[](Application&) -> std::unique_ptr<State>
		{
			throw std::runtime_error("boom");
		},
		{},
		[&](std::string_view message)
		{
			reported.assign(message.begin(), message.end());
		});

	CHECK(exit_code == 1);
	CHECK(reported == "boom");
}

TEST_CASE("has_smoke_test_flag recognizes narrow and wide arguments")
{
	CHECK_FALSE(has_smoke_test_flag(0, nullptr));
	CHECK_FALSE(has_smoke_test_flag(2, nullptr));

	const char* const absent[] = { "game.exe", "--windowed" };
	CHECK_FALSE(has_smoke_test_flag(2, absent));

	const char* const prefix[] = { "game.exe", "--smoke-test-extra" };
	CHECK_FALSE(has_smoke_test_flag(2, prefix));

	const char* const first_only[] = { "--smoke-test" };
	CHECK_FALSE(has_smoke_test_flag(1, first_only));

	const char* const present[] = { "game.exe", "--windowed", "--smoke-test" };
	CHECK(has_smoke_test_flag(3, present));

	CHECK_FALSE(has_smoke_test_flag(L""));
	CHECK_FALSE(has_smoke_test_flag(L"   \t  "));
	CHECK_FALSE(has_smoke_test_flag(L"--smoke-test-extra"));
	CHECK_FALSE(has_smoke_test_flag(L"--foo --bar"));
	CHECK(has_smoke_test_flag(L"--smoke-test"));
	CHECK(has_smoke_test_flag(L"  --smoke-test\t"));
	CHECK(has_smoke_test_flag(L"--windowed --smoke-test --other"));
}

TEST_CASE("report_startup_error succeeds without showing a dialog")
{
	CHECK_NOTHROW(report_startup_error("TestTitle", "test message", false));
	CHECK_NOTHROW(report_startup_error("", "fallback title message", false));
}

TEST_CASE("Application rejects a second initialize call")
{
	ApplicationOptions options;
	options.window_class_name = L"LabradorDoubleInitClass";
	options.visible = false;
	options.view_capacity = 1;
	options.max_threads = 1;

	Application app(options);
	app.initialize();
	CHECK_THROWS_AS(app.initialize(), std::logic_error);
}

TEST_CASE("run_app catches non-standard exceptions from the first-state factory")
{
	ApplicationOptions options;
	options.window_class_name = L"LabradorRunAppUnknownThrowClass";
	options.visible = false;
	options.view_capacity = 1;
	options.max_threads = 1;

	std::string reported;
	const int exit_code = run_app(
		std::move(options),
		[](Application&) -> std::unique_ptr<State>
		{
			throw 42;
		},
		{},
		[&](std::string_view message)
		{
			reported.assign(message.begin(), message.end());
		});

	CHECK(exit_code == 1);
	CHECK(reported == "unknown non-standard exception");
}

namespace
{
	class CountingState final : public State
	{
	public:
		CountingState(bool* inited, int* updates, int* draws) :
			inited_(inited), updates_(updates), draws_(draws)
		{
		}

		void init() override { *this->inited_ = true; }
		void update(float /*dt*/) override { ++(*this->updates_); }
		void draw(Renderer& /*renderer*/) const override { ++(*this->draws_); }

	private:
		bool* inited_ = nullptr;
		int* updates_ = nullptr;
		int* draws_ = nullptr;
	};
}

TEST_CASE("wrap_smoke_test_state rejects null and quits after frame_count")
{
	ApplicationOptions options;
	options.window_class_name = L"LabradorWrapSmokeTestClass";
	options.visible = false;
	options.view_capacity = 1;
	options.max_threads = 1;

	bool inited = false;
	int updates = 0;
	int draws = 0;
	bool threw_on_null = false;

	const int exit_code = run_app(
		std::move(options),
		[&](Application& app) -> std::unique_ptr<State>
		{
			try
			{
				(void)wrap_smoke_test_state(app, nullptr, 3);
			}
			catch (const std::invalid_argument&)
			{
				threw_on_null = true;
			}
			return wrap_smoke_test_state(
				app,
				std::make_unique<CountingState>(&inited, &updates, &draws),
				3);
		});

	CHECK(exit_code == 0);
	CHECK(threw_on_null);
	CHECK(inited);
	CHECK(updates >= 1);
	CHECK(draws >= 3);
}
#endif
