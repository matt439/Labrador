#include "samples/components/gallery/gallery_text.h"
#include "samples/components/gallery/gallery_pad.h"

#include "engine/render/text_encoding.h"

#include <string>
#include <tuple>
#include <utility>

using namespace labrador;

namespace components
{
	GalleryNameEditor::GalleryNameEditor(StatusChanged on_status) :
		on_status_(std::move(on_status))
	{
	}

	void GalleryNameEditor::attach(TextField* field, UiText* status)
	{
		this->field_ = field;
		this->status_ = status;
	}

	bool GalleryNameEditor::editing() const
	{
		return this->field_ != nullptr && this->field_->editing();
	}

	void GalleryNameEditor::begin()
	{
		if (this->field_ != nullptr && this->field_->begin_edit())
		{
			this->set_status(L"Name editing: " + widen(this->field_->draft()));
		}
	}

	bool GalleryNameEditor::cancel()
	{
		if (this->field_ != nullptr && this->field_->cancel())
		{
			this->set_status(L"Name kept: " + widen(this->field_->value()));
			return true;
		}
		return false;
	}

	void GalleryNameEditor::set_status(const std::wstring& text)
	{
		if (this->status_->text() == text)
		{
			return;
		}
		this->status_->set_text(text);
		if (this->on_status_)
		{
			this->on_status_(text);
		}
	}

	bool GalleryNameEditor::update(const Keyboard& keyboard,
		const Gamepads& pads, bool field_focused)
	{
		if (!keyboard.focused() || !field_focused ||
			keyboard.pressed(Key::escape) || any_pad_pressed(pads, GamepadButton::b))
		{
			return this->cancel();
		}
		// Commands and typed text are separate snapshots. Cancellation wins;
		// Backspace wins the remaining bucket, without claiming event ordering.
		if (keyboard.pressed(Key::backspace))
		{
			if (this->field_->backspace())
			{
				this->set_status(L"Name editing: " + widen(this->field_->draft()));
			}
			return false;
		}
		std::string typed;
		for (char byte : keyboard.typed())
		{
			const unsigned char value = static_cast<unsigned char>(byte);
			// Win32 can deliver WM_CHAR for Enter and other command keys.
			// UTF-8 continuation bytes remain intact for the field to validate.
			if (value >= 0x20 && value != 0x7F)
			{
				typed.push_back(byte);
			}
		}
		const TextEdit result = this->field_->append(typed);
		switch (result)
		{
		case TextEdit::accepted:
			this->set_status(L"Name editing: " + widen(this->field_->draft()));
			break;
		case TextEdit::unchanged:
			break;
		case TextEdit::invalid_utf8:
			this->set_status(L"Name: invalid UTF-8");
			return false;
		case TextEdit::unsupported_character:
			this->set_status(L"Name: single-line BMP only");
			return false;
		case TextEdit::missing_glyph:
			this->set_status(L"Name: missing font glyph");
			return false;
		case TextEdit::length_limit:
			this->set_status(L"Name: 12 chars maximum");
			return false;
		case TextEdit::width_limit:
			this->set_status(L"Name: field is full");
			return false;
		case TextEdit::inactive:
			return false;
		}
		if (keyboard.pressed(Key::enter) || any_pad_pressed(pads, GamepadButton::a))
		{
			std::ignore = this->field_->confirm();
			this->set_status(L"Name saved: " + widen(this->field_->value()));
			return true;
		}
		return false;
	}
}
