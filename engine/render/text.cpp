#include "engine/render/text.h"
#include "engine/math/vector2f.h"

#include <string>
#include <string_view>

namespace labrador
{
	Text::Text(const std::wstring& text,
		const std::string& font_name,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth) :
		TextObject(text, font_name, position, render_resources,
			colour, scale, rotation, origin, layer_depth)
	{

	}
	Text::Text(std::string_view utf8_text,
		const std::string& font_name,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth) :
		TextObject(utf8_text, font_name, position, render_resources,
			colour, scale, rotation, origin, layer_depth)
	{
	}
	void Text::set_text(const std::wstring& text)
	{
		this->TextObject::set_text(text);
	}
	void Text::set_text(std::string_view utf8_text)
	{
		this->TextObject::set_text(utf8_text);
	}
	void Text::set_colour(const Colour& colour)
	{
		this->TextObject::set_colour(colour);
	}
	void Text::set_scale(float scale)
	{
		this->TextObject::set_scale(scale);
	}
	void Text::set_position(const Vector2F& position)
	{
		this->TextObject::set_position(position);
	}
}
