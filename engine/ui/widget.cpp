#include "engine/ui/widget.h"

#include <cmath>
#include <stdexcept>
#include "engine/render/sprite_geometry.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// UiContainer's child list, named once so that its loops can spell it.
		using Children = std::vector<std::pair<std::string, UiObject*>>;
	}

	UiObject::UiObject(const std::string& name, bool hidden) :
		name_(name), hidden_(hidden)
	{

	}
	const std::string& UiObject::name() const
	{
		return this->name_;
	}
	void UiObject::set_hidden(bool hidden)
	{
		this->hidden_ = hidden;
	}
	bool UiObject::hidden() const
	{
		return this->hidden_;
	}
	void UiObject::set_colour(const Colour& /*colour*/)
	{
		// Nothing, and deliberately not pure: see the header. A container
		// forwards to children it knows as UiObjects, and one of those having
		// no colour is an answer rather than a case to detect.
	}

	UiWidget::UiWidget(const std::string& name, bool hidden) :
		UiObject(name, hidden)
	{

	}

	UiContainer::UiContainer(const std::string& name) :
		UiWidget(name)
	{

	}
	void UiContainer::add_child(UiObject* child)
	{
		if (child == nullptr)
		{
			throw std::invalid_argument("UiContainer::add_child: null child");
		}
		this->children_.push_back(std::make_pair(child->name(), child));
	}
	void UiContainer::remove_child(const std::string& name)
	{
		for (Children::iterator it = this->children_.begin();
			it != this->children_.end(); ++it)
		{
			if (it->first == name)
			{
				this->children_.erase(it);
				return;
			}
		}
	}
	void UiContainer::remove_child(const UiObject* child)
	{
		for (Children::iterator it = this->children_.begin();
			it != this->children_.end(); ++it)
		{
			if (it->second == child)
			{
				this->children_.erase(it);
				return;
			}
		}
	}
	size_t UiContainer::child_count() const
	{
		return this->children_.size();
	}
	const std::vector<std::pair<std::string, UiObject*>>& UiContainer::children() const
	{
		return this->children_;
	}
	void UiContainer::update(float dt)
	{
		for (const Children::value_type& child : this->children_)
		{
			child.second->update(dt);
		}
	}
	void UiContainer::draw(DrawList& draw_list) const
	{
		// A hidden container draws none of its children, like every other
		// widget that early-outs on hidden(). Hiding a subtree is the only
		// reason a container would carry the flag.
		if (this->hidden())
		{
			return;
		}
		for (const Children::value_type& child : this->children_)
		{
			child.second->draw(draw_list);
		}
	}
	namespace
	{
		bool is_valid_box(const RectangleF& box)
		{
			return std::isfinite(box.x) && std::isfinite(box.y) &&
				std::isfinite(box.width) && std::isfinite(box.height) &&
				std::isfinite(box.right()) && std::isfinite(box.bottom()) &&
				box.width > 0.0f && box.height > 0.0f;
		}
	}

	RectangleF UiContainer::bounds() const
	{
		RectangleF result = RectangleF::zero;
		bool any = false;
		for (const Children::value_type& child : this->children_)
		{
			if (child.second->hidden())
			{
				continue;
			}
			const RectangleF child_bounds = child.second->bounds();
			if (!is_valid_box(child_bounds))
			{
				continue;
			}
			result = any ? RectangleF::union_of(result, child_bounds)
				: child_bounds;
			any = true;
		}
		return result;
	}
	RectangleF UiContainer::cull_bounds(float units_per_pixel) const
	{
		// The union of the visible children's boxes with positive finite area.
		// An empty container occupies nothing.
		//
		// Empty-boxed and hidden children are skipped rather than unioned.
		// RectangleF::zero is a point at the world origin, so unioning an empty
		// nested container drags its parent's box all the way back to (0,0) - a
		// parent of one label at (900,400) and one empty container reporting a
		// box from the origin to the label. Culling reads this, and so does the
		// navigation walk, which is why the harmless-looking union is not
		// harmless.
		RectangleF result = RectangleF::zero;
		bool any = false;
		for (const Children::value_type& child : this->children_)
		{
			if (child.second->hidden())
			{
				continue;
			}
			const RectangleF child_bounds = child.second->cull_bounds(units_per_pixel);
			if (!is_valid_box(child_bounds))
			{
				continue;
			}
			result = any ? RectangleF::union_of(result, child_bounds)
				: child_bounds;
			any = true;
		}
		return result;
	}
	void UiContainer::set_colour(const Colour& colour)
	{
		// No hidden() check, unlike draw(). A hidden subtree that is about to
		// be shown should already be the colour it was told to be, and a focus
		// group has no idea which of the widgets it holds are visible.
		for (const Children::value_type& child : this->children_)
		{
			child.second->set_colour(colour);
		}
	}

	UiTexture::UiTexture(const std::string& name,
		const std::string& sheet_name,
		const std::string& frame_name,
		const RectangleF& rectangle,
		RenderResources* render_resources,
		const Colour& colour,
		bool hidden,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		float layer_depth) :
		UiWidget(name, hidden),
		TextureObject(sheet_name, frame_name,
			render_resources, colour, rotation, origin, flip, layer_depth),
		rectangle_(rectangle)
	{

	}
	void UiTexture::update(float /*dt*/)
	{
		return;
	}
	RectangleF UiTexture::bounds() const
	{
		return this->cull_bounds(0.0f);
	}
	RectangleF UiTexture::cull_bounds(float units_per_pixel) const
	{
		if (this->render_resources() == nullptr) return this->rectangle_;
		// Read current geometry/frame so every setter and derived-class origin
		// or rotation change is reflected without a stale cache.
		const SpriteFrame& frame = this->sprite_sheet()->sprite_frame(this->frame());
		return sprite_world_bounds(this->rectangle_, frame.source_rectangle(),
			this->draw_rotation(), frame.origin() + this->origin(), units_per_pixel);
	}
	void UiTexture::set_sprite_frame(const std::string& frame_name)
	{
		this->set_frame(frame_name);
	}
	void UiTexture::set_colour(const Colour& colour)
	{
		this->SpriteSheetObject::set_colour(colour);
	}
	void UiTexture::draw(DrawList& draw_list) const
	{
		if (this->hidden() || this->render_resources() == nullptr)
		{
			return;
		}
		this->TextureObject::draw(draw_list, this->rectangle_);
	}
	const RectangleF& UiTexture::rectangle() const
	{
		return this->rectangle_;
	}
	void UiTexture::set_position(const Vector2F& position)
	{
		this->rectangle_.set_position(position);
	}
	void UiTexture::set_position_at_center(const Vector2F& position)
	{
		this->rectangle_.set_position_at_center(position);
	}
	void UiTexture::set_width(float width)
	{
		this->rectangle_.set_width(width);
	}
	void UiTexture::set_height(float height)
	{
		this->rectangle_.set_height(height);
	}
	void UiTexture::set_size(const Vector2F& size)
	{
		this->rectangle_.set_size(size);
	}

	UiText::UiText(const std::string& name,
		const std::wstring& text,
		const std::string& font_name,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		bool hidden,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth) :
		UiWidget(name, hidden),
		Text(text, font_name, position,
			render_resources, colour,
			scale, rotation, origin, layer_depth)
	{

	}

	UiText::UiText(const std::string& name,
		std::string_view utf8_text,
		const std::string& font_name,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		bool hidden,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth) :
		UiWidget(name, hidden),
		Text(utf8_text, font_name, position,
			render_resources, colour,
			scale, rotation, origin, layer_depth)
	{

	}
	void UiText::draw(DrawList& draw_list) const
	{
		if (this->hidden() || this->render_resources() == nullptr)
		{
			return;
		}
		this->Text::draw(draw_list);
	}
	void UiText::update(float /*dt*/)
	{
	}
	RectangleF UiText::bounds() const
	{
		return this->text_bounds();
	}
	void UiText::set_colour(const Colour& colour)
	{
		this->Text::set_colour(colour);
	}
}
