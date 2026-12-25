#include "engine/core/state_context.h"

#include <memory>
#include <utility>

namespace labrador
{
	namespace
	{
		// Restore the enclosing callback's deferral, including on exceptions.
		// A nested notification must never release its caller's protection.
		class Deferral
		{
		public:
			explicit Deferral(bool& deferring) :
				deferring_(deferring), previous_(deferring)
			{
				this->deferring_ = true;
			}
			~Deferral() { this->deferring_ = this->previous_; }
			Deferral(const Deferral&) = delete;
			Deferral& operator=(const Deferral&) = delete;

		private:
			bool& deferring_;
			bool previous_;
		};
	}

	StateContext::StateContext() = default;

	// clear(), for clear()'s order: states are destroyed top down, in
	// dependency order, for every owner, so a state pushed above a screen
	// never outlives the screen it borrows from. The vector's own element
	// order would destroy the bottom state first. Application also calls
	// clear(), because its call has to run before Application's members go
	// and this one runs after.
	StateContext::~StateContext()
	{
		this->clear();
	}

	void StateContext::update(float dt)
	{
		if (this->frames_.empty())
		{
			return;
		}

		// Only the top. Everything under it was told on_suspend() when it was
		// covered and will be told on_resume() when it is uncovered again.
		{
			const Deferral deferral(this->deferring_);
			this->frames_.back().state->update(dt);
		}

		// After update() returns, so a state that transitioned or popped is
		// destroyed with nothing of its own on the call stack.
		this->apply_pending();
	}

	void StateContext::draw(Renderer& renderer) const
	{
		// Walk down for the topmost state that fills the frame on its own, then
		// draw from there up. With one state that is the state; with a pause
		// menu over a match it is the match, and neither of the two has to know
		// the other is there.
		size_t first = 0;
		for (size_t i = this->frames_.size(); i > 0; i--)
		{
			if (this->frames_[i - 1].state->covers_screen())
			{
				first = i - 1;
				break;
			}
		}

		for (size_t i = first; i < this->frames_.size(); i++)
		{
			this->frames_[i].state->draw(renderer);
		}
	}

	void StateContext::transition_to(std::unique_ptr<State> state)
	{
		if (state == nullptr)
		{
			throw std::invalid_argument(
				"StateContext::transition_to(nullptr) - a context with no state "
				"is what an empty stack already is.");
		}

		PendingOp op;
		op.kind = PendingOp::Kind::transition;
		op.state = std::move(state);
		this->queue(std::move(op));
	}

	void StateContext::push(std::unique_ptr<State> state)
	{
		this->push_frame(std::move(state), nullptr);
	}

	void StateContext::push(std::unique_ptr<State> state,
		std::function<void()> on_closed)
	{
		if (!on_closed)
		{
			throw std::invalid_argument(
				"StateContext::push(state, on_closed) requires a non-empty callback.");
		}
		// Whatever the pop carried is dropped, which is the contract: this
		// overload asked to be told, not to be told something.
		this->push_frame(std::move(state),
			[callback = std::move(on_closed)](const std::any&) { callback(); });
	}

	void StateContext::pop()
	{
		this->pop_frame(std::any());
	}

	void StateContext::clear() noexcept
	{
		// QUEUED STATES FIRST, LIFO. A pending push holds a state the client has
		// already constructed and this context has never entered - no
		// set_context, no init - and it is the most recently built thing here,
		// so it is the one most likely to borrow from a state still on the
		// stack or an earlier queued state. It dies before them, newest first.
		//
		// Not defensive padding: the queue is empty whenever a public call has
		// returned, so the one way to arrive here with something in it is a
		// drain that did not finish - an init() or an on_result that threw,
		// carrying the exception out through update() and leaving whatever was
		// issued behind it still waiting. Deferral RAII already restores
		// deferring_ during unwinding; resetting it here keeps clear() explicit
		// about leaving the context in its initial state.
		while (!this->pending_.empty())
		{
			this->pending_.pop_back();
		}
		this->deferring_ = false;
		this->push_in_flight_ = false;
		if (!this->activation_walk_active_)
		{
			this->desired_active_ = this->active_;
		}

		// TOP DOWN, AND EXPLICITLY NOT frames_.clear(), which destroys front to
		// back - the BOTTOM state first. The stack is ordered by dependency:
		// what a screen pushes above itself may borrow what it owns, and
		// ColourWars is exactly that shape, with every menu page above the
		// bottom state borrowing the menu context that state holds. Draining
		// bottom-first would trade one dangling reference for another and look
		// like a fix.
		while (!this->frames_.empty())
		{
			this->frames_.pop_back();
		}
	}

	void StateContext::notify_activation(bool active)
	{
		// Record the latest requested state. If an activation walk is already
		// running, it will finish its current top-down pass and then run a
		// follow-up pass when desired_active_ differs from active_.
		this->desired_active_ = active;
		if (this->activation_walk_active_)
		{
			return;
		}

		// The edge. Two messages saying the same thing is one piece of news,
		// and the second of them is not an event a state should be able to
		// hear.
		if (this->desired_active_ == this->active_)
		{
			return;
		}

		{
			struct ActivationReset
			{
				bool& desired;
				const bool& active;
				bool dismissed = false;
				~ActivationReset()
				{
					if (!this->dismissed)
					{
						this->desired = this->active;
					}
				}
			};

			const Deferral walk(this->activation_walk_active_);
			const Deferral deferral(this->deferring_);
			ActivationReset reset{ this->desired_active_, this->active_ };

			while (this->desired_active_ != this->active_)
			{
				// Before the walk, so a state asking active() from inside its
				// own callback is told what it is being told.
				const bool target = this->desired_active_;
				this->active_ = target;

				// TOP DOWN: push's order reversed, which is clear()'s order
				// too. What is on top is what the player was last looking at,
				// so it answers first. Deferring spans the whole sequence so
				// callbacks cannot resize frames_ mid-walk.
				for (size_t i = this->frames_.size(); i > 0; i--)
				{
					State* state = this->frames_[i - 1].state.get();
					if (target)
					{
						state->on_activated();
					}
					else
					{
						state->on_deactivated();
					}
				}
			}

			reset.dismissed = true;
		}

		this->apply_pending();
	}

	bool StateContext::active() const
	{
		return this->active_;
	}

	void StateContext::notify_window_size_changed(int width, int height)
	{
		if (width <= 0 || height <= 0)
		{
			return;
		}
		{
			const Deferral deferral(this->deferring_);
			for (size_t i = this->frames_.size(); i > 0; i--)
			{
				this->frames_[i - 1].state->on_window_size_changed(
					width, height);
			}
		}
		this->apply_pending();
	}

	bool StateContext::notify_close_requested()
	{
		if (this->close_request_active_)
		{
			return false;
		}
		if (this->frames_.empty())
		{
			return true;
		}

		const Deferral request(this->close_request_active_);
		bool allow_close;
		{
			const Deferral deferral(this->deferring_);
			allow_close = this->frames_.back().state->on_close_requested();
		}
		this->apply_pending();
		return allow_close;
	}

	int StateContext::depth() const
	{
		// The applied stack. Operations queued during this update are not in it
		// yet, which is the same thing transition_to has always meant.
		return static_cast<int>(this->frames_.size());
	}

	void StateContext::push_frame(std::unique_ptr<State> state,
		std::function<void(const std::any&)> on_result)
	{
		if (state == nullptr)
		{
			throw std::invalid_argument("StateContext::push(nullptr).");
		}

		PendingOp op;
		op.kind = PendingOp::Kind::push;
		op.state = std::move(state);
		op.on_result = std::move(on_result);
		this->queue(std::move(op));
	}

	void StateContext::pop_frame(std::any result)
	{
		// Compute projected depth including pending operations (and any
		// in-flight push whose on_suspend() is currently running) so
		// push/transition followed by pop succeeds, and excessive queued pops
		// fail loudly at the call site.
		size_t projected_depth = this->frames_.size() +
			(this->push_in_flight_ ? 1u : 0u);
		for (const PendingOp& pending : this->pending_)
		{
			switch (pending.kind)
			{
			case PendingOp::Kind::transition:
				if (projected_depth == 0)
				{
					projected_depth = 1;
				}
				break;
			case PendingOp::Kind::push:
				++projected_depth;
				break;
			case PendingOp::Kind::pop:
				if (projected_depth > 0)
				{
					--projected_depth;
				}
				break;
			}
		}
		if (projected_depth == 0)
		{
			throw std::logic_error(
				"StateContext::pop with nothing on the stack.");
		}

		PendingOp op;
		op.kind = PendingOp::Kind::pop;
		op.result = std::move(result);
		this->queue(std::move(op));
	}

	void StateContext::queue(PendingOp op)
	{
		// A transition says who occupies the top frame. Saying it twice in one
		// update does not make two occupants, so the second overwrites the
		// first and the first never becomes live - it never runs init(), which
		// for a menu page is a widget tree and a sound.
		//
		// Only against another pending transition: a transition after a push is
		// about a different frame, and collapsing those would silently drop an
		// operation.
		if (op.kind == PendingOp::Kind::transition &&
			!this->pending_.empty() &&
			this->pending_.back().kind == PendingOp::Kind::transition)
		{
			this->pending_.back() = std::move(op);
		}
		else
		{
			this->pending_.push_back(std::move(op));
		}

		if (!this->deferring_)
		{
			this->apply_pending();
		}
	}

	void StateContext::apply_pending()
	{
		if (this->deferring_)
		{
			return;
		}

		// Deferring through the drain itself: init() and on_resume() run in
		// here, and anything they ask for joins the back of this queue rather
		// than reentering.
		const Deferral deferral(this->deferring_);
		while (!this->pending_.empty())
		{
			PendingOp op = std::move(this->pending_.front());
			this->pending_.erase(this->pending_.begin());

			switch (op.kind)
			{
			case PendingOp::Kind::transition:
				this->apply_transition(std::move(op.state));
				break;
			case PendingOp::Kind::push:
				this->apply_push(std::move(op.state), std::move(op.on_result));
				break;
			case PendingOp::Kind::pop:
				this->apply_pop(op.result);
				break;
			}
		}
	}

	void StateContext::apply_transition(std::unique_ptr<State> state)
	{
		if (this->frames_.empty())
		{
			this->frames_.emplace_back();
		}

		// The frame's result callback survives the transition, and that is the
		// point of the callback living on the frame: the pause menu's
		// confirmation page replaces its initial page and then pops with the
		// answer the *pause menu* was pushed for.
		//
		// This assignment is what destroys the outgoing state, and by now it
		// has nothing of its own on the call stack.
		this->frames_.back().state = std::move(state);
		this->enter(this->frames_.back().state.get());
	}

	void StateContext::apply_push(std::unique_ptr<State> state,
		std::function<void(const std::any&)> on_result)
	{
		if (!this->frames_.empty())
		{
			const Deferral in_flight(this->push_in_flight_);
			this->frames_.back().state->on_suspend();
		}

		Frame frame;
		frame.state = std::move(state);
		frame.on_result = std::move(on_result);
		this->frames_.push_back(std::move(frame));

		this->enter(this->frames_.back().state.get());
	}

	void StateContext::apply_pop(const std::any& result)
	{
		if (this->frames_.empty())
		{
			throw std::logic_error(
				"StateContext::pop with nothing on the stack.");
		}

		Frame frame = std::move(this->frames_.back());
		this->frames_.pop_back();

		// Destroyed before anyone is told, so both the resumed state and the
		// callback run with it already gone.
		frame.state.reset();

		if (!this->frames_.empty())
		{
			this->frames_.back().state->on_resume();
		}

		if (frame.on_result)
		{
			frame.on_result(result);
		}
	}

	void StateContext::enter(State* state)
	{
		state->set_context(this);
		state->init();
	}
}
