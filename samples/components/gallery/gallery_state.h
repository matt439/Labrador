#pragma once

#include "engine/app/application.h"
#include "engine/core/state.h"
#include "engine/input/direction.h"
#include "engine/scene/scene.h"
#include "engine/ui/focus.h"
#include "engine/ui/pointer_target.h"
#include "engine/ui/widget.h"

#include "samples/components/animation_preview.h"
#include "samples/components/binding_row.h"
#include "samples/components/gallery/gallery_binding.h"
#include "samples/components/gallery/gallery_text.h"
#include "samples/components/option_row.h"
#include "samples/components/pointer_capture.h"
#include "samples/components/slider.h"
#include "samples/components/text_field.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace components
{
	// Settings components on one screen, with a separate held-touch page:
	// option rows, sliders, animations, text and binding entry and a way out.
	// main.cpp and main_web.cpp both run it.
	//
	// It is also the page half a component leaves to its game. A component
	// reads no input, so this is where up and down move the cursor, where left
	// and right reach the focused row, where a click or a tap finds a row and
	// a drag moves a slider, and where changes reach the game.
	// The window row requests Application's mode and follows its reports;
	// difficulty and volume changes illustrate callbacks through a status line.
	class GalleryState final : public labrador::State
	{
	public:
		// Told every line the status shows, the first during init(), for a
		// page that reports it; main_web.cpp writes each to the console.
		using StatusChanged = std::function<void(const std::wstring& text)>;

		explicit GalleryState(labrador::Application* app,
			StatusChanged on_status = nullptr, StatusChanged on_binding_label = nullptr);
		~GalleryState() override;

		void init() override;
		void update(float dt) override;
		void draw(labrador::Renderer& renderer) const override;
		void on_deactivated() override;
		void on_suspend() override;
		void on_resume() override;

	private:
		// Which way the player is pushing, from the arrows and either pad
		// direction, for the repeat below to turn into presses.
		labrador::Direction held_direction() const;

		// Sends left or right to whichever component the cursor is on.
		//
		// BY COMPARING POINTERS, because the page built every row and holds
		// each one already: asking the focus group which widget it is on and
		// matching it here needs no cast and no table. A page with many rows
		// of one kind would loop over a list of them instead.
		bool adjust_focused(labrador::Direction direction);
		bool move_row(labrador::Direction direction);

		// What one tick's pointer did to the rows: a press focuses the row
		// under it and starts dragging a slider; a release completes a click
		// or a tap only on the row it began on (pointer_capture.h).
		void update_pointer();

		// The page owns hover/capture cues; components read no pointer device
		// and choose no system cursor for their callers.
		void update_cursor();
		void begin_name_edit();
		void cancel_name_edit();
		void begin_binding_capture();
		void cancel_binding_capture(const std::wstring& reason);

		// The world point under a client pixel, through the camera the page
		// draws with.
		labrador::Vector2F world_point(const labrador::Vector2I& client) const;

		void set_status(const std::wstring& text);

		void refresh_view();

		// Borrowed. The shell built every service before this existed and
		// outlives it.
		labrador::Application* app_ = nullptr;

		// Owns the panel, labels and rows. The widget pointers and focus targets
		// below are loans into it; the scene, declared first, dies last.
		std::unique_ptr<labrador::Scene> scene_ = nullptr;

		// Values borrowing Application's resource table. The scene's const
		// overlay draws them through each view without advancing their clocks.
		std::optional<AnimationPreview> loop_preview_;
		std::optional<AnimationPreview> once_preview_;

		OptionRow* difficulty_ = nullptr;
		OptionRow* window_mode_ = nullptr;
		Slider* music_ = nullptr;
		Slider* effects_ = nullptr;
		labrador::UiText* status_ = nullptr;
		labrador::UiText* animation_help_ = nullptr;
		BindingRow* binding_ = nullptr;
		TextField* name_ = nullptr;
		GalleryNameEditor name_editor_;
		GalleryBindingController binding_controller_;

		// A completed click/tap closes the gallery. Name and Binding have separate actions.
		labrador::UiText* quit_ = nullptr;
		bool quit_requested_ = false;
		// A separate page entry reachable via F2, click/tap, or focus traversal.
		labrador::UiText* touch_entry_ = nullptr;
		bool touch_requested_ = false;
		bool pointer_wait_for_clear_ = false;

		labrador::FocusGroup focus_;
		labrador::DirectionRepeat repeat_;

		// Single descriptor table keeping widget, hit band, and focus order in
		// sync.
		struct RowEntry
		{
			labrador::UiWidget* widget = nullptr;
			labrador::RectangleF target = labrador::RectangleF::zero;
		};
		std::vector<RowEntry> rows_;
		std::vector<labrador::PointerTarget> pointer_targets_;

		// The one contact followed, and the row it began on.
		PointerCapture pointer_;
		labrador::UiWidget* pressed_row_ = nullptr;
		Slider* dragging_ = nullptr;

		StatusChanged on_status_;
		std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
	};
}
