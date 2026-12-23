#include "samples/components/gallery/gallery_binding.h"
#include "samples/components/binding_label.h"
#include "samples/components/gallery/gallery_pad.h"

#include <string>
#include <string_view>
#include <utility>

using namespace labrador;

namespace components
{
	namespace
	{
		std::wstring action_title(GalleryAction action)
		{
			return action == GalleryAction::restart_previews ? L"Restart" : L"Reset difficulty";
		}

		std::wstring action_token(GalleryAction action)
		{
			return action == GalleryAction::restart_previews ? L"restart_previews" : L"reset_difficulty";
		}

		std::wstring key_token(Key key)
		{
			const std::string_view token = key_name(key);
			return std::wstring(token.begin(), token.end());
		}

		std::wstring label_source(BindingLabelSource source)
		{
			switch (source)
			{
			case BindingLabelSource::layout: return L"layout";
			case BindingLabelSource::token_unavailable: return L"unavailable";
			case BindingLabelSource::token_font: return L"font fallback";
			case BindingLabelSource::token_width: return L"width fallback";
			}
			return L"unavailable";
		}
	}

	GalleryBindingController::GalleryBindingController(StatusChanged on_status,
		StatusChanged on_binding_label) :
		on_status_(std::move(on_status)),
		on_binding_label_(std::move(on_binding_label))
	{
	}

	void GalleryBindingController::attach(BindingRow* row, UiText* status,
		UiText* label_info, UiText* animation_help, FontHandle font)
	{
		this->row_ = row;
		this->status_ = status;
		this->label_info_ = label_info;
		this->animation_help_ = animation_help;
		this->font_ = font;
	}

	bool GalleryBindingController::capturing() const
	{
		return this->row_ != nullptr && this->row_->capturing();
	}

	Key GalleryBindingController::key(GalleryAction action) const
	{
		return this->bindings_.key(action);
	}

	void GalleryBindingController::refresh_if_needed(const Keyboard& keyboard,
		const RenderResources& resources)
	{
		if (this->label_revision_ != keyboard.label_revision())
		{
			this->refresh(keyboard, resources);
		}
	}

	void GalleryBindingController::refresh(const Keyboard& keyboard,
		const RenderResources& resources)
	{
		const auto display = [&](GalleryAction action)
			{
				const Key bound = this->bindings_.key(action);
				return binding_key_label(keyboard.label(bound), key_name(bound),
					resources, this->font_, 120.0f);
			};
		const BindingKeyLabel selected = display(this->action_);
		this->row_->set_value(action_title(this->action_) + L": " +
			selected.text);
		const std::wstring info = L"Label: " + selected.text + L" / token " +
			key_token(this->bindings_.key(this->action_)) + L" (" +
			label_source(selected.source) + L")";
		if (this->label_info_->text() != info)
		{
			this->label_info_->set_text(info);
			if (this->on_binding_label_)
			{
				this->on_binding_label_(info);
			}
		}
		if (this->animation_help_ != nullptr)
		{
			this->animation_help_->set_text(
				L"Restart: " + display(GalleryAction::restart_previews).text +
				L" / pad X; difficulty reset: " +
				display(GalleryAction::reset_difficulty).text);
		}
		this->label_revision_ = keyboard.label_revision();
	}

	void GalleryBindingController::set_status(const std::wstring& text)
	{
		this->status_->set_text(text);
		if (this->on_status_)
		{
			this->on_status_(text);
		}
	}

	bool GalleryBindingController::begin_capture()
	{
		if (this->row_ == nullptr || this->row_->capturing())
		{
			return false;
		}
		this->row_->begin_capture();
		this->set_status(L"Binding capture: release held keys; Esc/B cancels.");
		return true;
	}

	bool GalleryBindingController::cancel_capture(const Keyboard& keyboard,
		const RenderResources& resources, const std::wstring& reason)
	{
		if (this->row_ == nullptr || !this->row_->capturing())
		{
			return false;
		}
		this->row_->cancel_capture();
		this->refresh(keyboard, resources);
		this->set_status(reason);
		return true;
	}

	bool GalleryBindingController::adjust_selection(Direction direction,
		const Keyboard& keyboard, const RenderResources& resources)
	{
		if (this->row_->capturing() ||
			(direction != Direction::left && direction != Direction::right))
		{
			return false;
		}
		this->action_ = this->action_ == GalleryAction::restart_previews
			? GalleryAction::reset_difficulty : GalleryAction::restart_previews;
		this->refresh(keyboard, resources);
		this->set_status(L"Binding action: " + action_token(this->action_));
		return true;
	}

	BindingUpdateResult GalleryBindingController::update_input(
		const Keyboard& keyboard, const Gamepads& pads,
		const RenderResources& resources, bool row_focused)
	{
		BindingUpdateResult outcome;
		if (!this->row_->capturing())
		{
			if (row_focused && keyboard.pressed(Key::backspace))
			{
				this->bindings_.reset();
				this->refresh(keyboard, resources);
				this->set_status(L"Bindings reset: restart_previews=r, reset_difficulty=d.");
				outcome.handled = true;
			}
			return outcome;
		}

		outcome.handled = true;
		if (keyboard.pressed(Key::escape) || any_pad_pressed(pads, GamepadButton::b))
		{
			outcome.ended_capture = this->cancel_capture(keyboard, resources,
				L"Binding capture cancelled.");
			return outcome;
		}
		// A can open this keyboard-only row too. Keep its initial neutral
		// keyboard snapshot unarmed until that opener has been released.
		if (keyboard.state().focused && this->row_->waiting_for_release() &&
			any_pad_held(pads, GamepadButton::a))
		{
			return outcome;
		}
		const CaptureStep step = this->row_->update_capture(keyboard.state(),
			keyboard.previous_state());
		if (step.kind == CaptureKind::focus_lost)
		{
			outcome.lost_focus = true;
			this->set_status(L"Binding capture cancelled: focus lost.");
		}
		else if (step.kind == CaptureKind::multiple)
		{
			this->set_status(L"Binding rejected: press one key, then release all keys.");
		}
		else if (step.kind == CaptureKind::key)
		{
			const BindingResult result = this->bindings_.try_bind(this->action_,
				step.key);
			if (result == BindingResult::changed || result == BindingResult::unchanged)
			{
				this->refresh(keyboard, resources);
				this->row_->cancel_capture();
				outcome.ended_capture = true;
				this->set_status(L"Binding saved: " + action_token(this->action_) +
					L"=" + key_token(step.key));
			}
			else if (result == BindingResult::duplicate)
			{
				this->set_status(L"Binding rejected: duplicate " + key_token(step.key) +
					L"; choose another key.");
			}
			else
			{
				this->set_status(L"Binding rejected: protected key; use a letter or number.");
			}
		}
		return outcome;
	}
}
