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

#if defined(LABRADOR_TEST_APP_NULL)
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
#endif
