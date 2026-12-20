#pragma once

#include "engine/input/gamepads.h"
#include "engine/input/keyboard.h"
#include "engine/ui/widget.h"

#include "samples/components/text_field.h"

#include <functional>
#include <string>

namespace components
{
	// Modal name-editing controller owned by GalleryState. Borrows its scene
	// widgets and reports status updates without holding Application or Scene.
	class GalleryNameEditor
	{
	public:
		using StatusChanged = std::function<void(const std::wstring& text)>;

		explicit GalleryNameEditor(StatusChanged on_status = nullptr);

		void attach(TextField* field, labrador::UiText* status);
		bool editing() const;
		void begin();
		// Returns true when an active edit was cancelled.
		bool cancel();
		// Returns true when an active edit ended during this update.
		bool update(const labrador::Keyboard& keyboard,
			const labrador::Gamepads& pads, bool field_focused);

	private:
		void set_status(const std::wstring& text);

		TextField* field_ = nullptr;
		labrador::UiText* status_ = nullptr;
		StatusChanged on_status_;
	};
}
