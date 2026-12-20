#pragma once

#include "engine/input/direction.h"
#include "engine/input/gamepads.h"
#include "engine/input/keyboard.h"
#include "engine/render/render_resources.h"
#include "engine/ui/widget.h"

#include "samples/components/binding_row.h"
#include "samples/components/gallery/gallery_bindings.h"

#include <cstdint>
#include <functional>
#include <string>

namespace components
{
	struct BindingUpdateResult
	{
		bool handled = false;
		bool ended_capture = false;
		bool lost_focus = false;
	};

	// Modal key-binding capture and key-label display controller owned by
	// GalleryState. Caches the font handle resolved once in init().
	class GalleryBindingController
	{
	public:
		using StatusChanged = std::function<void(const std::wstring& text)>;

		GalleryBindingController(StatusChanged on_status = nullptr,
			StatusChanged on_binding_label = nullptr);

		void attach(BindingRow* row, labrador::UiText* status,
			labrador::UiText* label_info, labrador::UiText* animation_help,
			labrador::FontHandle font);

		bool capturing() const;
		labrador::Key key(GalleryAction action) const;

		void refresh_if_needed(const labrador::Keyboard& keyboard,
			const labrador::RenderResources& resources);
		void refresh(const labrador::Keyboard& keyboard,
			const labrador::RenderResources& resources);

		// Returns true when capture started.
		bool begin_capture();
		// Returns true when an active capture was cancelled.
		bool cancel_capture(const labrador::Keyboard& keyboard,
			const labrador::RenderResources& resources,
			const std::wstring& reason);
		bool adjust_selection(labrador::Direction direction,
			const labrador::Keyboard& keyboard,
			const labrador::RenderResources& resources);
		BindingUpdateResult update_input(const labrador::Keyboard& keyboard,
			const labrador::Gamepads& pads,
			const labrador::RenderResources& resources, bool row_focused);

	private:
		void set_status(const std::wstring& text);

		BindingRow* row_ = nullptr;
		labrador::UiText* status_ = nullptr;
		labrador::UiText* label_info_ = nullptr;
		labrador::UiText* animation_help_ = nullptr;
		labrador::FontHandle font_;
		uint64_t label_revision_ = 0;
		GalleryBindings bindings_;
		GalleryAction action_ = GalleryAction::restart_previews;
		StatusChanged on_status_;
		StatusChanged on_binding_label_;
	};
}
