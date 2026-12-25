#include "engine/render/sprite_sheet_object.h"
#include "engine/math/vector2f.h"

#include <stdexcept>
#include <string>

namespace labrador
{
	namespace
	{
		RenderResources* require_resources(RenderResources* render_resources,
			const char* caller)
		{
			if (render_resources == nullptr)
			{
				throw std::invalid_argument(std::string(caller) +
					" requires a non-null RenderResources.");
			}
			return render_resources;
		}
	}

	SpriteSheetObject::SpriteSheetObject(const std::string& sheet_name,
		RenderResources* render_resources,
		const Colour& colour,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		float layer_depth) :
		DrawObject(require_resources(render_resources, "SpriteSheetObject"),
			colour, rotation, origin, flip, layer_depth),
		sheet_(render_resources->resolve_sprite_sheet(sheet_name))
	{

	}

	SpriteSheetObject::SpriteSheetObject(
		RenderResources::SpriteSheetHandle sheet,
		RenderResources* render_resources,
		const Colour& colour,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		float layer_depth) :
		DrawObject(require_resources(render_resources, "SpriteSheetObject"),
			colour, rotation, origin, flip, layer_depth),
		sheet_(sheet)
	{

	}

	const SpriteSheet* SpriteSheetObject::sprite_sheet() const
	{
		if (this->render_resources() == nullptr)
		{
			throw std::logic_error(
				"SpriteSheetObject has no attached RenderResources.");
		}
		return this->render_resources()->sprite_sheet(this->sheet_);
	}

	void SpriteSheetObject::set_sprite_sheet(
		RenderResources::SpriteSheetHandle sheet)
	{
		this->sheet_ = sheet;
	}
}
