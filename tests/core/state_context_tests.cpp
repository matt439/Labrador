#include <doctest/doctest.h>

#include "engine/core/state_context.h"
#include "engine/render/renderer.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using labrador::Renderer;
using labrador::State;
using labrador::StateContext;

namespace
{
	// Records what ran, in order, into a log the test owns - so a state that
	// is destroyed mid-call cannot take the evidence with it.
	class RecordingState : public State
	{
	public:
		RecordingState(std::string name, std::vector<std::string>* log) :
			name_(std::move(name)), log_(log)
		{
		}
		~RecordingState() override
		{
			this->log_->push_back(this->name_ + ":dtor");
		}

		void init() override
		{
			this->log_->push_back(this->name_ + ":init");
			if (this->on_init_)
			{
				this->on_init_();
			}
		}
		void update(float /*dt*/) override
		{
			this->log_->push_back(this->name_ + ":update-enter");
			if (this->on_update_)
			{
				this->on_update_();
			}
			// A statement after the transition, which a state that
			// transitions from its own update may well have. If the
			// transition above destroyed this object, this touches freed
			// memory and the line below never appears in the log.
			this->touched_ = true;
			this->log_->push_back(this->name_ + ":update-exit");
		}
		void draw(Renderer& /*renderer*/) const override
		{
			this->log_->push_back(this->name_ + ":draw");
		}

		bool covers_screen() const override
		{
			return this->covers_screen_;
		}
		void on_suspend() override
		{
			this->log_->push_back(this->name_ + ":suspend");
			if (this->on_suspension_) { this->on_suspension_(); }
		}
		void on_resume() override
		{
			this->log_->push_back(this->name_ + ":resume");
			if (this->on_resumption_) { this->on_resumption_(); }
		}
		void on_activated() override
		{
			this->log_->push_back(this->name_ + ":activated");
		}
		void on_deactivated() override
		{
			this->log_->push_back(this->name_ + ":deactivated");
			if (this->on_deactivation_)
			{
				this->on_deactivation_();
			}
		}
		bool on_close_requested() override
		{
			this->log_->push_back(this->name_ + ":close-enter");
			const bool allow_close = this->on_close_ ? this->on_close_() :
				State::on_close_requested();
			this->log_->push_back(this->name_ + ":close-exit");
			return allow_close;
		}

		void on_init(std::function<void()> action)
		{
			this->on_init_ = std::move(action);
		}
		void on_update(std::function<void()> action)
		{
			this->on_update_ = std::move(action);
		}
		// Named for the event rather than the callback, because on_deactivated
		// is the override.
		void on_deactivation(std::function<void()> action)
		{
			this->on_deactivation_ = std::move(action);
		}
		void set_covers_screen(bool covers_screen)
		{
			this->covers_screen_ = covers_screen;
		}
		void on_suspension(std::function<void()> action)
		{
			this->on_suspension_ = std::move(action);
		}
		void on_resumption(std::function<void()> action)
		{
			this->on_resumption_ = std::move(action);
		}
		void on_window_size_changed(int width, int height) override
		{
			this->log_->push_back(this->name_ + ":size");
			if (this->on_window_size_)
			{
				this->on_window_size_(width, height);
			}
		}
		void on_close(std::function<bool()> action)
		{
			this->on_close_ = std::move(action);
		}
		void on_window_size(std::function<void(int, int)> action)
		{
			this->on_window_size_ = std::move(action);
		}

	private:
		std::string name_;
		std::vector<std::string>* log_ = nullptr;
		std::function<void()> on_init_;
		std::function<void()> on_update_;
		std::function<void()> on_deactivation_;
		std::function<void()> on_suspension_;
		std::function<void()> on_resumption_;
		std::function<bool()> on_close_;
		std::function<void(int, int)> on_window_size_;
		bool covers_screen_ = true;
		bool touched_ = false;
	};

	// Two unrelated result types, so "popped with the wrong type" is a case the
	// tests can actually reach.
	enum class Answer
	{
		yes,
		no,
	};
	enum class Colour
	{
		red,
	};

	bool ran_before(const std::vector<std::string>& log,
		const std::string& first, const std::string& second)
	{
		const std::vector<std::string>::const_iterator a =
			std::find(log.begin(), log.end(), first);
		const std::vector<std::string>::const_iterator b =
			std::find(log.begin(), log.end(), second);
		return a != log.end() && b != log.end() && a < b;
	}

	// A state that sees every frame, whatever the game has on top: it owns
	// the game's stack rather than sitting on it. state_context.h describes
	// the pattern, and this is it written the way an adopter writes it.
	class RootState : public State
	{
	public:
		explicit RootState(std::vector<std::string>* log) : log_(log) {}

		// Where the game's states go: push, pop and transition_to here, never
		// on the Application.
		StateContext& game() { return this->game_; }

		void init() override
		{
			// Built while the application is in the background, the owned
			// stack has to start out knowing it.
			this->game_.notify_activation(this->context()->active());
		}

		void update(float dt) override
		{
			this->log_->push_back("root:before");
			this->game_.update(dt);
			// The game's update has finished, so this is where a capture goes.
			this->log_->push_back("root:after");
		}

		void draw(Renderer& renderer) const override
		{
			this->game_.draw(renderer);
			// And the overlay, over whatever the game drew.
			this->log_->push_back("root:draw");
		}

		void on_activated() override { this->game_.notify_activation(true); }
		void on_deactivated() override { this->game_.notify_activation(false); }
		bool on_close_requested() override { return this->game_.notify_close_requested(); }

	private:
		std::vector<std::string>* log_ = nullptr;
		StateContext game_;
	};
}

TEST_CASE("transition_to outside update takes effect immediately")
{
	std::vector<std::string> log;
	StateContext context;
	// A Renderer needs no device to be constructed.
	Renderer renderer;

	context.transition_to(std::make_unique<RecordingState>("a", &log));

	// init() has already run, so the state is drawable before the first
	// update, which is what a state that owns a nested StateContext relies
	// on when it fills that context in its own init().
	CHECK(log == std::vector<std::string>{"a:init"});

	context.draw(renderer);
	CHECK(log.back() == "a:draw");
}

TEST_CASE("a state transitioning from its own update survives the call")
{
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	std::unique_ptr<RecordingState> outgoing = std::make_unique<RecordingState>("a", &log);
	RecordingState* outgoing_raw = outgoing.get();
	context.transition_to(std::move(outgoing));

	outgoing_raw->on_update([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("b", &log));
		});

	context.update(0.0f);

	// The whole point: "a" finished its own update() before it was destroyed.
	CHECK(ran_before(log, "a:update-enter", "a:update-exit"));
	CHECK(ran_before(log, "a:update-exit", "a:dtor"));

	// And the incoming state is live and initialised by the time update()
	// returns, so the draw that follows in the same frame draws "b".
	CHECK(ran_before(log, "a:dtor", "b:init"));
	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"b:draw"});
}

TEST_CASE("the last transition in one update wins")
{
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	std::unique_ptr<RecordingState> outgoing = std::make_unique<RecordingState>("a", &log);
	RecordingState* outgoing_raw = outgoing.get();
	context.transition_to(std::move(outgoing));

	outgoing_raw->on_update([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("b", &log));
			context.transition_to(std::make_unique<RecordingState>("c", &log));
		});

	log.clear();
	context.update(0.0f);

	// "b" never became live, so it never ran init().
	CHECK(std::find(log.begin(), log.end(), "b:init") == log.end());
	CHECK(std::find(log.begin(), log.end(), "c:init") != log.end());

	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"c:draw"});
}

TEST_CASE("a state transitioning from its own init survives the call")
{
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	std::unique_ptr<RecordingState> first = std::make_unique<RecordingState>("a", &log);
	RecordingState* first_raw = first.get();
	first_raw->on_init([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("b", &log));
		});

	context.transition_to(std::move(first));

	// "a" ran its init() to completion, then was replaced.
	CHECK(ran_before(log, "a:init", "a:dtor"));
	CHECK(ran_before(log, "a:dtor", "b:init"));

	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"b:draw"});
}

TEST_CASE("an empty context updates and draws without a state")
{
	StateContext context;
	Renderer renderer;
	context.update(0.0f);
	context.draw(renderer);
	CHECK(context.depth() == 0);
}

TEST_CASE("a push suspends what is below it and only the top updates")
{
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::unique_ptr<RecordingState> menu = std::make_unique<RecordingState>("menu", &log);
	// A pause menu is a box over a running match, so the match under it keeps
	// drawing.
	menu->set_covers_screen(false);
	context.push(std::move(menu));

	CHECK(context.depth() == 2);
	CHECK(ran_before(log, "level:suspend", "menu:init"));

	log.clear();
	context.update(0.0f);
	CHECK(log == std::vector<std::string>{"menu:update-enter", "menu:update-exit"});

	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"level:draw", "menu:draw"});
}

TEST_CASE("a state that covers the screen hides everything below it")
{
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	context.transition_to(std::make_unique<RecordingState>("menu", &log));
	// A match pushed over the menu that started it: the menu is still there to
	// come back to, and none of it is drawn while the match is up.
	context.push(std::make_unique<RecordingState>("level", &log));

	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"level:draw"});
}

TEST_CASE("pop hands a typed result to whoever pushed the state")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::vector<Answer> answers;
	context.push<Answer>(std::make_unique<RecordingState>("menu", &log),
		[&](const Answer& answer) { answers.push_back(answer); });

	context.pop(Answer::no);

	CHECK(answers == std::vector<Answer>{Answer::no});
	CHECK(context.depth() == 1);

	// The popped state is destroyed first, then the state below is told it is
	// the top again, and only then does the callback run - so the callback sees
	// a stack that has finished changing shape.
	CHECK(ran_before(log, "menu:dtor", "level:resume"));
}

TEST_CASE("a state popping from its own update survives the call")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::unique_ptr<RecordingState> menu = std::make_unique<RecordingState>("menu", &log);
	RecordingState* menu_raw = menu.get();

	std::vector<Answer> answers;
	context.push<Answer>(std::move(menu),
		[&](const Answer& answer) { answers.push_back(answer); });

	menu_raw->on_update([&]() { context.pop(Answer::yes); });

	log.clear();
	context.update(0.0f);

	// The same hazard transition_to had, one shape along: pop destroys the
	// state whose update() is on the call stack.
	CHECK(ran_before(log, "menu:update-enter", "menu:update-exit"));
	CHECK(ran_before(log, "menu:update-exit", "menu:dtor"));
	CHECK(answers == std::vector<Answer>{Answer::yes});
	CHECK(context.depth() == 1);
}

TEST_CASE("a transition inside a pushed frame keeps the frame's result channel")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::vector<Answer> answers;
	context.push<Answer>(std::make_unique<RecordingState>("initial", &log),
		[&](const Answer& answer) { answers.push_back(answer); });

	// The pause menu's confirmation page replacing its initial page. The
	// callback belongs to the frame, not to the page that happened to be in it,
	// which is why it is still there to answer with.
	context.transition_to(std::make_unique<RecordingState>("confirm", &log));
	CHECK(context.depth() == 2);

	context.pop(Answer::yes);

	CHECK(answers == std::vector<Answer>{Answer::yes});
	CHECK(context.depth() == 1);
}

TEST_CASE("popping with a type the push did not ask for throws")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));
	context.push<Answer>(std::make_unique<RecordingState>("menu", &log),
		[](const Answer&) {});

	CHECK_THROWS_AS(context.pop(Colour::red), std::logic_error);
}

TEST_CASE("popping an empty stack throws where it was written")
{
	StateContext context;
	CHECK_THROWS_AS(context.pop(), std::logic_error);
}

TEST_CASE("activation reaches every frame, from the top down")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("menu", &log));
	context.push(std::make_unique<RecordingState>("match", &log));
	std::unique_ptr<RecordingState> pause = std::make_unique<RecordingState>("pause", &log);
	pause->set_covers_screen(false);
	context.push(std::move(pause));
	REQUIRE(context.depth() == 3);

	log.clear();
	context.notify_activation(false);

	// NOT THE TOP FRAME ALONE, which is the difference between this and every
	// other thing the stack does. The match under the pause menu is not being
	// updated and is the state holding the music and the looping weapon voice,
	// so it is both the frame furthest from the top and the one this exists
	// for.
	CHECK(log == std::vector<std::string>{
		"pause:deactivated", "match:deactivated", "menu:deactivated"});

	log.clear();
	context.notify_activation(true);
	CHECK(log == std::vector<std::string>{
		"pause:activated", "match:activated", "menu:activated"});
}

TEST_CASE("only a change is an edge, and only an edge is reported")
{
	std::vector<std::string> log;
	StateContext context;
	context.transition_to(std::make_unique<RecordingState>("level", &log));

	// A window given the foreground on creation is never told it has it.
	CHECK(context.active());

	log.clear();
	context.notify_activation(true);
	CHECK(log.empty());

	// Alt-tab away and then minimise: two messages, both meaning "not in front
	// of the player", and one piece of news. A client left to pair these up
	// itself cannot - SoundBank::pause_effect carries no depth, so the second
	// pause and the first are the same state and one resume answers both.
	context.notify_activation(false);
	context.notify_activation(false);
	CHECK(log == std::vector<std::string>{"level:deactivated"});
	CHECK(context.active() == false);

	log.clear();
	context.notify_activation(true);
	CHECK(log == std::vector<std::string>{"level:activated"});
	CHECK(context.active());
}

TEST_CASE("a state that arrives after the edge asks for the level instead")
{
	std::vector<std::string> log;
	StateContext context;

	// Told with nothing on the stack, which is reachable rather than
	// defensive: the window is up from initialize() and the first state does
	// not arrive until run(), so a player who clicks away during a manifest
	// load lands exactly here.
	context.notify_activation(false);
	CHECK(context.active() == false);

	bool active_at_init = true;
	std::unique_ptr<RecordingState> level = std::make_unique<RecordingState>("level", &log);
	level->on_init([&]() { active_at_init = context.active(); });
	context.transition_to(std::move(level));

	// It cannot be told an edge that happened before it existed, and the stack
	// keeps updating in the background so states are still built there. The
	// level survives the state that was not there to hear it.
	CHECK(active_at_init == false);
	CHECK(log == std::vector<std::string>{"level:init"});
}

TEST_CASE("what a deactivated state asks for applies after the walk")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::unique_ptr<RecordingState> menu = std::make_unique<RecordingState>("menu", &log);
	RecordingState* menu_raw = menu.get();
	context.push(std::move(menu));

	// A page that closes itself when the player looks away.
	menu_raw->on_deactivation([&]() { context.pop(); });

	log.clear();
	context.notify_activation(false);

	// The walk is indexing frames_, so the pop cannot take effect inside it.
	// Every frame is told first - the one below included, which would have
	// been skipped if the stack had shrunk mid-loop - and the shape changes
	// afterwards.
	CHECK(ran_before(log, "menu:deactivated", "level:deactivated"));
	CHECK(ran_before(log, "level:deactivated", "menu:dtor"));
	CHECK(context.depth() == 1);
}

TEST_CASE("clear destroys the live states from the top down")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("menu", &log));
	context.push(std::make_unique<RecordingState>("match", &log));
	context.push(std::make_unique<RecordingState>("pause", &log));
	REQUIRE(context.depth() == 3);

	log.clear();
	context.clear();

	// THE ORDER IS THE WHOLE POINT, and it is the opposite of what
	// frames_.clear() does. The stack is ordered by dependency - what a screen
	// pushes above itself may borrow what that screen owns - so the bottom
	// state has to be the last one standing. A vector destroys front to back,
	// which would have destroyed it first.
	CHECK(log == std::vector<std::string>{
		"pause:dtor", "match:dtor", "menu:dtor"});
	CHECK(context.depth() == 0);
}

TEST_CASE("leaving scope destroys the live states from the top down too")
{
	// The same order, without anyone asking for it. A context that is not an
	// Application's base - a nested one, this one - has nobody calling
	// clear() on its behalf, and a defaulted destructor let the vector go
	// front to back: "menu", then "match", then "pause", each one destroyed
	// before the state above it that borrowed from it had finished
	// (docs/review/INDEX.md, G6-02; frozen review on tag archive/reviews-2026).
	std::vector<std::string> log;
	{
		StateContext context;
		context.transition_to(std::make_unique<RecordingState>("menu", &log));
		context.push(std::make_unique<RecordingState>("match", &log));
		context.push(std::make_unique<RecordingState>("pause", &log));
		REQUIRE(context.depth() == 3);
		log.clear();
	}

	CHECK(log == std::vector<std::string>{
		"pause:dtor", "match:dtor", "menu:dtor"});
}

namespace
{
	// The one reachable way to have something queued when a context ends: a
	// drain that did not finish. "level" goes live; its next update pushes
	// "bad", whose init() throws, and queues "never" behind it. The update
	// carries the exception out and leaves "never" waiting.
	void arm_failing_drain(StateContext& context, std::vector<std::string>* log)
	{
		std::unique_ptr<RecordingState> level =
			std::make_unique<RecordingState>("level", log);
		RecordingState* level_raw = level.get();
		context.transition_to(std::move(level));

		level_raw->on_update([&context, log]()
			{
				std::unique_ptr<RecordingState> bad =
					std::make_unique<RecordingState>("bad", log);
				bad->on_init([]() { throw std::runtime_error("init failed"); });
				context.push(std::move(bad));
				context.push(std::make_unique<RecordingState>("never", log));
			});
	}
}

TEST_CASE("leaving scope drops a queued state ahead of the live ones")
{
	// clear()'s other half, reached the same way: a drain that did not
	// finish, then the scope ends.
	std::vector<std::string> log;
	{
		StateContext context;
		arm_failing_drain(context, &log);

		CHECK_THROWS_AS(context.update(0.0f), std::runtime_error);
		log.clear();
	}

	CHECK(log == std::vector<std::string>{
		"never:dtor", "bad:dtor", "level:dtor"});
}

TEST_CASE("clear fires no result callbacks")
{
	std::vector<std::string> log;
	StateContext context;

	context.transition_to(std::make_unique<RecordingState>("level", &log));

	std::vector<Answer> answers;
	context.push<Answer>(std::make_unique<RecordingState>("menu", &log),
		[&](const Answer& answer) { answers.push_back(answer); });

	context.clear();

	// A callback is the answer to a pop, and a shutdown is not an answer.
	// Firing them here would re-enter push() from inside teardown - a game
	// that closes its match frame by reopening the menu pushes from its
	// callback - and rebuild the stack being drained.
	CHECK(answers.empty());
	CHECK(context.depth() == 0);
}

TEST_CASE("clear on an empty context is a no-op, twice over")
{
	StateContext context;

	context.clear();
	CHECK(context.depth() == 0);
	context.clear();
	CHECK(context.depth() == 0);
}

TEST_CASE("clear drops a queued state that never became live")
{
	// A client unwinding out of main from a failed drain destroys the
	// Application, which calls clear().
	std::vector<std::string> log;
	StateContext context;
	arm_failing_drain(context, &log);

	log.clear();
	CHECK_THROWS_AS(context.update(0.0f), std::runtime_error);

	// "bad" reached the stack and ran a failing init. "never" was queued behind
	// it and was never entered.
	CHECK(std::find(log.begin(), log.end(), "never:init") == log.end());

	context.clear();

	// Everything constructed is destroyed, the one that never became live
	// included - and it goes first, because it is the newest thing here and the
	// likeliest to borrow from a state still on the stack.
	CHECK(ran_before(log, "never:dtor", "bad:dtor"));
	CHECK(ran_before(log, "bad:dtor", "level:dtor"));
	CHECK(context.depth() == 0);
}

TEST_CASE("menu, match, pause and confirmation compose on one stack")
{
	// menu -> match -> pause menu -> confirmation, each frame answering in its
	// own type, and every operation issued from inside a state's own update().
	// The individual mechanisms are pinned above; this is the composition.
	std::vector<std::string> log;
	StateContext context;
	Renderer renderer;

	// The menu, at the bottom for the whole session.
	std::unique_ptr<RecordingState> menu = std::make_unique<RecordingState>("menu", &log);
	RecordingState* menu_raw = menu.get();
	context.transition_to(std::move(menu));

	std::vector<Answer> match_results;
	RecordingState* match_raw = nullptr;

	// The menu starts a match, from its own update().
	menu_raw->on_update([&]()
		{
			std::unique_ptr<RecordingState> match = std::make_unique<RecordingState>("match", &log);
			match_raw = match.get();
			context.push<Answer>(std::move(match),
				[&](const Answer& answer) { match_results.push_back(answer); });
		});
	context.update(0.0f);
	menu_raw->on_update(nullptr);

	CHECK(context.depth() == 2);
	CHECK(ran_before(log, "menu:suspend", "match:init"));

	// A match fills the frame, so the menu under it is not drawn.
	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"match:draw"});

	// The match opens a pause menu, which does not fill the frame. Quitting from
	// it leaves the match too, and that is a decision the *match* makes when it
	// is told what the menu answered - the menu knows nothing about it.
	RecordingState* pause_raw = nullptr;
	std::vector<Colour> pause_results;
	match_raw->on_update([&]()
		{
			std::unique_ptr<RecordingState> pause = std::make_unique<RecordingState>("pause", &log);
			pause->set_covers_screen(false);
			pause_raw = pause.get();
			context.push<Colour>(std::move(pause),
				[&](const Colour& colour)
				{
					pause_results.push_back(colour);
					context.pop(Answer::no);
				});
		});
	context.update(0.0f);
	match_raw->on_update(nullptr);

	CHECK(context.depth() == 3);
	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"match:draw", "pause:draw"});

	// Its confirmation page replaces it in the same frame. The frame is still
	// the pause menu's, and so is the result channel.
	RecordingState* confirm_raw = nullptr;
	pause_raw->on_update([&]()
		{
			std::unique_ptr<RecordingState> confirm = std::make_unique<RecordingState>("confirm", &log);
			confirm->set_covers_screen(false);
			confirm_raw = confirm.get();
			context.transition_to(std::move(confirm));
		});
	context.update(0.0f);

	CHECK(context.depth() == 3);
	REQUIRE(confirm_raw != nullptr);

	// "Quit": the confirmation answers the pause frame, and the match leaves in
	// the same drain, answering the menu in a different type entirely. One
	// update(), two frames unwound, two result types, and no state touched
	// after it was destroyed.
	log.clear();
	confirm_raw->on_update([&]() { context.pop(Colour::red); });

	context.update(0.0f);

	CHECK(pause_results == std::vector<Colour>{Colour::red});
	CHECK(match_results == std::vector<Answer>{Answer::no});
	CHECK(context.depth() == 1);

	// Both frames unwound in one update, and the menu is drawing again.
	log.clear();
	context.draw(renderer);
	CHECK(log == std::vector<std::string>{"menu:draw"});
}

TEST_CASE("nested activation preserves update deferral before and after notification")
{
	for (const int transition_at : { 0, 1, 2 })
	{
		std::vector<std::string> log;
		StateContext context;
		std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
		auto transition = [&]()
			{
				context.transition_to(std::make_unique<RecordingState>("b", &log));
			};
		if (transition_at == 1) { state->on_deactivation(transition); }
		state->on_update([&]()
			{
				if (transition_at == 0) { transition(); }
				context.notify_activation(false);
				if (transition_at == 2) { transition(); }
				CHECK(std::find(log.begin(), log.end(), "a:dtor") == log.end());
			});
		context.transition_to(std::move(state));
		context.update(0.0f);
		CHECK(ran_before(log, "a:update-exit", "a:dtor"));
		CHECK(ran_before(log, "a:dtor", "b:init"));
	}
}

TEST_CASE("nested activation inside init keeps the current drain nonreentrant")
{
	for (const bool transition_before : { false, true })
	{
		std::vector<std::string> log;
		StateContext context;
		std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
		state->on_init([&]()
			{
				if (transition_before)
				{
					context.transition_to(std::make_unique<RecordingState>("b", &log));
				}
				context.notify_activation(false);
				if (!transition_before)
				{
					context.transition_to(std::make_unique<RecordingState>("b", &log));
				}
				log.push_back("a:init-exit");
			});
		context.transition_to(std::move(state));
		CHECK(ran_before(log, "a:init-exit", "a:dtor"));
		CHECK(ran_before(log, "a:dtor", "b:init"));
	}
}

TEST_CASE("nested activation in suspend resume and result callbacks cannot reenter a drain")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> base = std::make_unique<RecordingState>("base", &log);
	RecordingState* base_raw = base.get();
	context.transition_to(std::move(base));

	SUBCASE("suspend queues against the stack after the push finishes")
	{
		base_raw->on_suspension([&]()
			{
				context.notify_activation(false);
				context.transition_to(std::make_unique<RecordingState>("replacement", &log));
				log.push_back("suspend-exit");
			});
		context.push(std::make_unique<RecordingState>("overlay", &log));
		CHECK(context.depth() == 2);
		CHECK(ran_before(log, "suspend-exit", "overlay:init"));
		CHECK(ran_before(log, "overlay:init", "overlay:dtor"));
		CHECK(ran_before(log, "overlay:dtor", "replacement:init"));
	}
	SUBCASE("suspend counts the in-flight push when projecting pop depth")
	{
		base_raw->on_suspension([&]()
			{
				context.pop();
				context.pop();
			});
		context.push(std::make_unique<RecordingState>("overlay", &log));
		CHECK(context.depth() == 0);
	}
	SUBCASE("resume and result both finish before the resumed state is replaced")
	{
		base_raw->on_resumption([&]()
			{
				context.notify_activation(false);
				context.transition_to(std::make_unique<RecordingState>("replacement", &log));
				log.push_back("resume-exit");
			});
		context.push(std::make_unique<RecordingState>("overlay", &log), [&]()
			{
				context.notify_activation(true);
				log.push_back("result-exit");
			});
		context.pop();
		CHECK(ran_before(log, "resume-exit", "result-exit"));
		CHECK(ran_before(log, "result-exit", "base:dtor"));
		CHECK(ran_before(log, "base:dtor", "replacement:init"));
	}
	SUBCASE("result may queue a transition after a nested notification")
	{
		context.push(std::make_unique<RecordingState>("overlay", &log), [&]()
			{
				context.notify_activation(false);
				context.transition_to(std::make_unique<RecordingState>("replacement", &log));
				log.push_back("result-exit");
			});
		context.pop();
		CHECK(ran_before(log, "result-exit", "base:dtor"));
	}
}

TEST_CASE("throwing callbacks restore deferral without draining during unwinding")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
	state->on_deactivation([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("queued", &log));
			throw std::runtime_error("activation failed");
		});
	state->on_update([&]() { context.notify_activation(false); });
	context.transition_to(std::move(state));
	CHECK_THROWS_AS(context.update(0.0f), std::runtime_error);
	CHECK(std::find(log.begin(), log.end(), "a:dtor") == log.end());
	CHECK(std::find(log.begin(), log.end(), "queued:init") == log.end());
	context.clear();
	CHECK(std::find(log.begin(), log.end(), "a:dtor") != log.end());
}

TEST_CASE("StateContext::notify_window_size_changed handles re-entrancy, deferral, and throws")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> base = std::make_unique<RecordingState>("base", &log);
	base->on_window_size([&](int, int)
		{
			context.push(std::make_unique<RecordingState>("pushed", &log));
		});
	context.transition_to(std::move(base));
	context.notify_window_size_changed(800, 600);
	CHECK(context.depth() == 2);
	CHECK(std::find(log.begin(), log.end(), "pushed:init") != log.end());

	std::unique_ptr<RecordingState> thrower = std::make_unique<RecordingState>("thrower", &log);
	thrower->on_window_size([](int, int) { throw std::runtime_error("resize boom"); });
	context.push(std::move(thrower));
	CHECK_THROWS_AS(context.notify_window_size_changed(640, 480), std::runtime_error);
	context.clear();
	CHECK(context.depth() == 0);
}

TEST_CASE("a state that owns a StateContext is updated every frame whatever its own stack holds")
{
	std::vector<std::string> log;
	// Standing in for the Application, which is a StateContext.
	StateContext application;
	Renderer renderer;

	std::unique_ptr<RootState> owned = std::make_unique<RootState>(&log);
	RootState* root = owned.get();
	application.transition_to(std::move(owned));

	root->game().transition_to(
		std::make_unique<RecordingState>("level", &log));
	std::unique_ptr<RecordingState> pause =
		std::make_unique<RecordingState>("pause", &log);
	RecordingState* pause_raw = pause.get();
	pause->set_covers_screen(false);
	root->game().push(std::move(pause));

	// The game's stack is two deep, with the level suspended under the pause
	// menu; the Application's is the root alone.
	CHECK(ran_before(log, "level:suspend", "pause:init"));
	CHECK(application.depth() == 1);
	CHECK(root->game().depth() == 2);

	SUBCASE("the root's own update runs around the game's top state")
	{
		log.clear();
		application.update(1.0f / 60.0f);
		CHECK(log == std::vector<std::string>{"root:before",
			"pause:update-enter", "pause:update-exit", "root:after"});
	}

	SUBCASE("a pop inside the game's update waits for that update, not the root's")
	{
		pause_raw->on_update([&]() { root->game().pop(); });

		log.clear();
		application.update(1.0f / 60.0f);

		// Deferred past the pause menu's own update, and applied before the
		// root's frame resumes: the owned stack drains on its own.
		CHECK(ran_before(log, "pause:update-exit", "pause:dtor"));
		CHECK(ran_before(log, "pause:dtor", "root:after"));
		CHECK(ran_before(log, "level:resume", "root:after"));
		CHECK(root->game().depth() == 1);
		CHECK(application.depth() == 1);
	}

	SUBCASE("activation forwarded by the root reaches every frame, top first")
	{
		log.clear();
		application.notify_activation(false);
		CHECK(log == std::vector<std::string>{
			"pause:deactivated", "level:deactivated"});
		CHECK_FALSE(root->game().active());

		log.clear();
		application.notify_activation(true);
		CHECK(log == std::vector<std::string>{
			"pause:activated", "level:activated"});
		CHECK(root->game().active());
	}

	SUBCASE("the game's stack draws first, and the root draws over it")
	{
		log.clear();
		application.draw(renderer);
		CHECK(log == std::vector<std::string>{
			"level:draw", "pause:draw", "root:draw"});
	}
}

TEST_CASE("a root built while the application is inactive leaves its stack inactive")
{
	std::vector<std::string> log;
	StateContext application;
	application.notify_activation(false);

	std::unique_ptr<RootState> owned = std::make_unique<RootState>(&log);
	RootState* root = owned.get();
	application.transition_to(std::move(owned));

	// The root missed the edge by being younger than it, and its init()
	// asked for the level instead, so the stack it owns starts out knowing.
	CHECK_FALSE(root->game().active());
}

TEST_CASE("close requests allow by default and ask only the current top")
{
	std::vector<std::string> log;
	StateContext context;
	CHECK(context.notify_close_requested());
	context.transition_to(std::make_unique<RecordingState>("base", &log));
	CHECK(context.notify_close_requested());
	std::unique_ptr<RecordingState> question = std::make_unique<RecordingState>("question", &log);
	question->on_close([]() { return false; });
	context.push(std::move(question));
	log.clear();
	CHECK_FALSE(context.notify_close_requested());
	CHECK_FALSE(context.notify_close_requested());
	CHECK(log == std::vector<std::string>{"question:close-enter", "question:close-exit",
		"question:close-enter", "question:close-exit"});
	CHECK(context.depth() == 2);
}

TEST_CASE("close callbacks keep their state alive through transitions and nested notification")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
	state->on_close([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("b", &log));
			CHECK_FALSE(context.notify_close_requested());
			CHECK(context.depth() == 1);
			return false;
		});
	context.transition_to(std::move(state));
	CHECK_FALSE(context.notify_close_requested());
	CHECK(ran_before(log, "a:close-exit", "a:dtor"));
	CHECK(ran_before(log, "a:dtor", "b:init"));
	CHECK(context.notify_close_requested());
}

TEST_CASE("a close request inside update preserves the enclosing state's lifetime")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
	state->on_close([&]()
		{
			context.transition_to(std::make_unique<RecordingState>("b", &log));
			return false;
		});
	state->on_update([&]() { CHECK_FALSE(context.notify_close_requested()); });
	context.transition_to(std::move(state));
	context.update(0.0f);
	CHECK(ran_before(log, "a:close-exit", "a:update-exit"));
	CHECK(ran_before(log, "a:update-exit", "a:dtor"));
}

TEST_CASE("a throwing close callback restores notification and stack deferral")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("a", &log);
	state->on_close([]() -> bool { throw std::runtime_error("close failed"); });
	context.transition_to(std::move(state));
	CHECK_THROWS_WITH_AS(context.notify_close_requested(), "close failed", std::runtime_error);
	context.transition_to(std::make_unique<RecordingState>("b", &log));
	CHECK(log.back() == "b:init");
	CHECK(context.notify_close_requested());
}

TEST_CASE("a root forwards close requests to its owned stack")
{
	std::vector<std::string> log;
	StateContext application;
	std::unique_ptr<RootState> state = std::make_unique<RootState>(&log);
	RootState* root = state.get();
	application.transition_to(std::move(state));
	std::unique_ptr<RecordingState> question = std::make_unique<RecordingState>("question", &log);
	question->on_close([]() { return false; });
	root->game().transition_to(std::move(question));
	CHECK_FALSE(application.notify_close_requested());
}

TEST_CASE("StateContext::push rejects empty callbacks and pop_frame tracks pending depth")
{
	std::vector<std::string> log;
	StateContext context;
	CHECK_THROWS_AS(context.push(std::make_unique<RecordingState>("a", &log),
		std::function<void()>()), std::invalid_argument);
	CHECK_THROWS_AS(context.push<int>(std::make_unique<RecordingState>("a", &log),
		std::function<void(const int&)>()), std::invalid_argument);

	// Excessive deferred pops fail loudly at the call site.
	std::unique_ptr<RecordingState> state = std::make_unique<RecordingState>("only", &log);
	state->on_update([&]()
		{
			context.pop();
			CHECK_THROWS_AS(context.pop(), std::logic_error);
		});
	context.transition_to(std::move(state));
	context.update(0.0f);
	CHECK(context.depth() == 0);
}

TEST_CASE("re-entrant notify_activation finishes each pass before delivering the latest edge")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> base = std::make_unique<RecordingState>("base", &log);
	std::unique_ptr<RecordingState> top = std::make_unique<RecordingState>("top", &log);
	bool triggered = false;
	top->on_deactivation([&]()
		{
			if (!triggered)
			{
				triggered = true;
				context.notify_activation(true);
				CHECK_FALSE(context.active());
			}
		});
	context.push(std::move(base), []() {});
	context.push(std::move(top), []() {});
	context.notify_activation(false);
	CHECK(context.active());
	CHECK(ran_before(log, "top:deactivated", "base:deactivated"));
	CHECK(ran_before(log, "base:deactivated", "top:activated"));
	CHECK(ran_before(log, "top:activated", "base:activated"));
}

TEST_CASE("StateContext::clear destroys pending queued states LIFO")
{
	std::vector<std::string> log;
	StateContext context;
	std::unique_ptr<RecordingState> root = std::make_unique<RecordingState>("root", &log);
	root->on_update([&]()
		{
			context.push(std::make_unique<RecordingState>("first_pending", &log), []() {});
			context.push(std::make_unique<RecordingState>("second_pending", &log), []() {});
			throw std::runtime_error("abort drain");
		});
	context.transition_to(std::move(root));
	CHECK_THROWS_WITH_AS(context.update(0.0f), "abort drain", std::runtime_error);
	context.clear();
	CHECK(ran_before(log, "second_pending:dtor", "first_pending:dtor"));
	CHECK(ran_before(log, "first_pending:dtor", "root:dtor"));
}

TEST_CASE("notify_window_size_changed broadcasts top-down including covered states")
{
	struct ResizeState : State
	{
		std::string name;
		std::vector<std::string>* log = nullptr;
		ResizeState(std::string n, std::vector<std::string>* l) :
			name(std::move(n)), log(l) {}
		void init() override {}
		void update(float) override {}
		void draw(Renderer&) const override {}
		void on_window_size_changed(int width, int height) override
		{
			this->log->push_back(this->name + ":" + std::to_string(width) +
				"x" + std::to_string(height));
		}
	};

	std::vector<std::string> log;
	StateContext context;
	context.push(std::make_unique<ResizeState>("base", &log));
	context.push(std::make_unique<ResizeState>("modal", &log));

	context.notify_window_size_changed(0, 720);
	context.notify_window_size_changed(1280, -1);
	CHECK(log.empty());

	context.notify_window_size_changed(1600, 900);
	CHECK(log == std::vector<std::string>{ "modal:1600x900", "base:1600x900" });
}
