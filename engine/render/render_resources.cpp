#include "engine/render/render_resources.h"

#include "engine/math/vector2f.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace labrador
{
	// The half of RenderResources that names no backend type, compiled once.
	// Every method here reaches a table, and the two tables that hold engine
	// data are members of RenderResources rather than of Impl, which is a
	// complete type only inside a backend folder; render_resources.h says why.
	//
	// WHAT IS WRITTEN ONCE PER BACKEND, and it is the honest remainder rather
	// than an oversight: the constructor, the destructor, the moves,
	// resolve_texture, release_texture, texture_size, is_render_target and
	// release_device_resources. Each either
	// touches the texture table or needs Impl complete in order to make or
	// destroy one, which is the rule this class states.

	void RenderResources::add_sprite_sheet(const std::string& sprite_sheet_name,
		std::unique_ptr<SpriteSheet> sprite_sheet)
	{
		this->sprite_sheets_.add(sprite_sheet_name, std::move(sprite_sheet));
	}

	void RenderResources::add_font(const std::string& font_name,
		std::unique_ptr<Font> font)
	{
		this->fonts_.add(font_name, std::move(font));
	}

	void RenderResources::release_font(FontHandle font)
	{
		this->fonts_.release(font);
	}

	void RenderResources::release_sprite_sheet(SpriteSheetHandle sprite_sheet)
	{
		this->sprite_sheets_.release(sprite_sheet);
	}

	FontHandle RenderResources::resolve_sprite_font(
		const std::string& font_name) const
	{
		return this->fonts_.resolve(font_name);
	}

	RenderResources::SpriteSheetHandle RenderResources::resolve_sprite_sheet(
		const std::string& sprite_sheet_name) const
	{
		return this->sprite_sheets_.resolve(sprite_sheet_name);
	}

	RenderResources::SheetFrame RenderResources::resolve_sheet_frame(
		const std::string& sheet_name, const std::string& frame_name) const
	{
		const SpriteSheetHandle sheet = this->resolve_sprite_sheet(sheet_name);
		try
		{
			return SheetFrame(sheet,
				this->sprite_sheet(sheet)->resolve_sprite_frame(frame_name));
		}
		catch (const std::out_of_range& missing)
		{
			throw std::out_of_range(std::string(missing.what()) +
				" in sprite sheet '" + sheet_name + "'");
		}
	}

	RenderResources::SheetStrip RenderResources::resolve_sheet_strip(
		const std::string& sheet_name, const std::string& strip_name) const
	{
		const SpriteSheetHandle sheet = this->resolve_sprite_sheet(sheet_name);
		try
		{
			return SheetStrip(sheet,
				this->sprite_sheet(sheet)->resolve_animation_strip(strip_name));
		}
		catch (const std::out_of_range& missing)
		{
			throw std::out_of_range(std::string(missing.what()) +
				" in sprite sheet '" + sheet_name + "'");
		}
	}

	const SpriteSheet* RenderResources::sprite_sheet(
		SpriteSheetHandle sprite_sheet) const
	{
		return this->sprite_sheets_.get(sprite_sheet);
	}

	const SpriteSheet* RenderResources::sprite_sheet(
		const std::string& sprite_sheet_name) const
	{
		return this->sprite_sheets_.get(sprite_sheet_name);
	}

	const Font* RenderResources::font(FontHandle font) const
	{
		return this->fonts_.get(font);
	}

	// The queries below forward to arithmetic in engine/render/font.cpp and
	// perform none themselves. There is one copy because measure_text is a term
	// of the pixel contract; a backend that answered it differently would move
	// every glyph a client had laid out against it.

	Vector2F RenderResources::measure_text(FontHandle font,
		const std::wstring& text) const
	{
		return this->font(font)->measure(text);
	}

	Vector2F RenderResources::measure_text(FontHandle font,
		std::string_view utf8) const
	{
		return this->font(font)->measure(utf8);
	}

	void RenderResources::record_render_target(const std::string& name,
		TextureHandle handle, int width, int height)
	{
		for (RenderTargetDescriptor& entry : this->render_targets_)
		{
			if (entry.name == name)
			{
				entry.handle = handle;
				entry.width = width;
				entry.height = height;
				return;
			}
		}
		this->render_targets_.push_back(
			RenderTargetDescriptor{ name, handle, width, height });
	}

	void RenderResources::forget_render_target(TextureHandle handle)
	{
		for (std::size_t i = 0; i < this->render_targets_.size(); ++i)
		{
			if (this->render_targets_[i].handle == handle)
			{
				this->render_targets_.erase(
					this->render_targets_.begin() + static_cast<std::ptrdiff_t>(i));
				return;
			}
		}
	}

	void RenderResources::forget_render_target_named(std::string_view name)
	{
		for (std::size_t i = 0; i < this->render_targets_.size(); ++i)
		{
			if (this->render_targets_[i].name == name)
			{
				this->render_targets_.erase(
					this->render_targets_.begin() + static_cast<std::ptrdiff_t>(i));
				return;
			}
		}
	}

	std::wstring RenderResources::wrap_text(FontHandle font,
		std::wstring_view text, float width) const
	{
		return this->font(font)->wrap(text, width);
	}

	std::string RenderResources::wrap_text(FontHandle font,
		std::string_view utf8, float width) const
	{
		return this->font(font)->wrap(utf8, width);
	}

	bool RenderResources::can_render(FontHandle font,
		std::wstring_view text) const
	{
		return this->first_unrenderable(font, text) == std::wstring_view::npos;
	}

	bool RenderResources::can_render(FontHandle font,
		std::string_view utf8) const
	{
		return this->first_unrenderable(font, utf8) == std::string_view::npos;
	}

	size_t RenderResources::first_unrenderable(FontHandle font,
		std::wstring_view text) const
	{
		return this->font(font)->first_unrenderable(text);
	}

	size_t RenderResources::first_unrenderable(FontHandle font,
		std::string_view utf8) const
	{
		return this->font(font)->first_unrenderable(utf8);
	}
}
