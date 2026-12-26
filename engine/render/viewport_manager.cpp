#include "engine/render/viewport_manager.h"

#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	ViewportManager::ViewportManager(ResolutionManager* resolution_manager) :
		resolution_manager_(resolution_manager)
	{
		if (this->resolution_manager_ == nullptr)
		{
			throw std::invalid_argument(
				"ViewportManager requires a non-null ResolutionManager.");
		}
	}

	Viewport ViewportManager::fullscreen_viewport() const
	{
		const Vector2F resolution = this->resolution_manager_->resolution_vec();
		return { 0.0f, 0.0f, resolution.x, resolution.y };
	}

	void ViewportManager::set_layout(ScreenLayout layout)
	{
		std::ignore = this->viewport_count_from_layout(layout);
		this->layout_ = layout;
	}

	Viewport ViewportManager::player_viewport(int player_index) const
	{
		const int count = this->viewport_count_from_layout(this->layout_);
		if (player_index < 0 || player_index >= count)
		{
			throw std::out_of_range("ViewportManager::player_viewport: index " +
				std::to_string(player_index) + " is outside this layout's " +
				std::to_string(count) + " viewports");
		}
		return this->calculate_viewport(
			this->layout_, player_index, this->resolution_manager_->resolution_vec());
	}

	// Every viewport the layout covers the screen with, which is not the same
	// as one per player: a three-player split leaves a quadrant nobody is in,
	// and a caller drawing the whole screen still has to draw it. Element i
	// is player_viewport(i), so the counts and the indices are the same ones
	// calculate_viewport() knows.
	std::vector<Viewport> ViewportManager::all_viewports() const
	{
		const int count = this->viewport_count_from_layout(this->layout_);
		std::vector<Viewport> result;
		result.reserve(static_cast<size_t>(count));
		for (int i = 0; i < count; i++)
		{
			result.push_back(this->player_viewport(i));
		}
		return result;
	}

	int ViewportManager::player_count_from_layout(ScreenLayout layout) const
	{
		switch (layout)
		{
		case ScreenLayout::one_player:
			return 1;
		case ScreenLayout::two_player:
			return 2;
		case ScreenLayout::three_player:
			return 3;
		case ScreenLayout::four_player:
			return 4;
		default:
			throw std::invalid_argument("Invalid screen layout");
		}
	}

	int ViewportManager::viewport_count_from_layout(ScreenLayout layout) const
	{
		// Three players, four quadrants.
		if (layout == ScreenLayout::three_player)
		{
			return 4;
		}
		return this->player_count_from_layout(layout);
	}

	std::vector<RectangleF> ViewportManager::viewport_dividers() const
	{
		std::vector<RectangleF> result;
		const Vector2F resolution = this->resolution_manager_->resolution_vec();
		ScreenLayout layout = this->layout_;

		if (layout == ScreenLayout::one_player)
		{
			return result;
		}
		else if (layout == ScreenLayout::two_player)
		{
			result.push_back(RectangleF(0.0f, resolution.y / 2.0f - divider_thickness / 2.0f,
				resolution.x, divider_thickness));
			return result;
		}
		else if (layout == ScreenLayout::three_player ||
			layout == ScreenLayout::four_player)
		{
			result.push_back(RectangleF(0.0f, resolution.y / 2.0f - divider_thickness / 2.0f,
				resolution.x, divider_thickness));
			result.push_back(RectangleF(resolution.x / 2.0f - divider_thickness / 2.0f, 0.0f,
				divider_thickness, resolution.y));
			return result;
		}
		else
		{
			throw std::invalid_argument("Invalid screen layout");
		}
	}

	// Pure arithmetic on a layout, an index and a size; no member is read.
	//
	// Every layout returns from its own block, because inner switches that
	// fall through chain the layouts together: two_player's invalid-index
	// `default: break` lands in three_player's cases, three_player's in
	// four_player's, and four_player's in the fullscreen fallback. An
	// out-of-range index would not fail; it would silently answer from the
	// *next* layout down.
	Viewport ViewportManager::calculate_viewport(ScreenLayout layout,
		int player_index, const Vector2F& screen_size) const
	{
		const float half_width = screen_size.x / 2.0f;
		const float half_height = screen_size.y / 2.0f;

		// Quadrants, in the order the four-player layout numbers them.
		const Viewport top_left = { 0.0f, 0.0f, half_width, half_height };
		const Viewport top_right = { half_width, 0.0f, half_width, half_height };
		const Viewport bottom_left = { 0.0f, half_height, half_width, half_height };
		const Viewport bottom_right =
			{ half_width, half_height, half_width, half_height };
		const Viewport fullscreen = { 0.0f, 0.0f, screen_size.x, screen_size.y };

		switch (layout)
		{
		case ScreenLayout::one_player:
			return fullscreen;

		case ScreenLayout::two_player:
			switch (player_index)
			{
			case 0:
				return { 0.0f, 0.0f, screen_size.x, half_height };
			case 1:
				return { 0.0f, half_height, screen_size.x, half_height };
			default:
				return fullscreen;
			}

		case ScreenLayout::three_player:
			switch (player_index)
			{
			case 0:
				return top_left;
			case 1:
				return bottom_right;
			case 2:
				return bottom_left;
			// Three players occupy three quadrants; index 3 is the one nobody
			// is in. It is a real viewport rather than an error because
			// callers that cover the whole screen still have to draw it.
			case 3:
				return top_right;
			default:
				return fullscreen;
			}

		case ScreenLayout::four_player:
			switch (player_index)
			{
			case 0:
				return top_left;
			case 1:
				return top_right;
			case 2:
				return bottom_left;
			case 3:
				return bottom_right;
			default:
				return fullscreen;
			}

		default:
			throw std::invalid_argument("Invalid screen layout");
		}
	}
}
