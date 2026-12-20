#pragma once

#include "engine/render/draw_object.h"
#include "engine/render/colour.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"

#include <string>
#include <string_view>

namespace labrador
{
	// A string drawn in one font.
	//
	// Text is held wide, which the seam requires and renderer.h explains. The
	// short of it: a glyph table is keyed by code unit, so a narrow entry point
	// is a conversion, and a conversion on the draw path is either an
	// allocation per string per view per frame or a buffer shared between
	// workers. widen() in text_encoding.h is where narrow content comes across,
	// once.
	//
	// The font name is resolved to a handle at construction. A handle rather than
	// a cached font pointer, because the registry slot is what survives a device
	// loss: a font is engine data, but its atlas is not, and the reload remakes
	// the font into the same slot. A pointer taken before the loss would dangle
	// after it.
	class TextObject : public DrawObject
	{
	public:
		// Resolves and measures nothing and holds no resource table.
		TextObject() = default;

		// render_resources is borrowed and must outlive this drawable. The
		// constructor resolves and measures through it; later text/font
		// changes measure through the same table.
		TextObject(const std::wstring& text,
			const std::string& font_name,
			const Vector2F& position,
			RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float scale = 1.0f,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			float layer_depth = 0.0f);

		// UTF-8 overload: widens once at construction, off the draw path.
		TextObject(std::string_view utf8_text,
			const std::string& font_name,
			const Vector2F& position,
			RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float scale = 1.0f,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			float layer_depth = 0.0f);

		virtual void draw(DrawList& draw_list) const;

		// Draws with the given colour, position and scale without storing any of
		// them. Drawing a shadow by assigning those three members, drawing, and
		// assigning them back is a save/restore, and a data race the moment two
		// render workers run it on the same object.
		void draw_with(DrawList& draw_list,
			const Colour& colour,
			const Vector2F& position,
			float scale) const;

		// The box this string occupies, for whoever has to cull or index it.
		// Includes both the layout rectangle and every drawn glyph cell, so
		// bearings can extend it above the layout without moving the origin.
		//
		// The measurement is taken in the constructor and in the two setters
		// that can change it, never here. Measuring walks the string, and this
		// is on the culling path: taking it here would be a per-object,
		// per-view, per-frame walk of every label on screen. Caching it lazily
		// instead is not an option - this method is const and every view worker
		// enters it on the same object at the same time, so a mutable cache
		// filled on first read is a data race by construction.
		//
		// Cached across device loss deliberately. The font object is rebuilt,
		// but it is rebuilt from the same font, so the metrics are the same -
		// it is the pointer that goes stale, not the measurement.
		//
		// Turned by draw_rotation(), about the position, because that is
		// what draw() does to every glyph - so for a rotated string this is
		// the axis-aligned box around the turned one, which is the box a cull
		// has to see: a Label is a GameObject, and a rotated one reporting its
		// unrotated box would be culled at the edge of a view it is drawn
		// inside. The arithmetic is sprite_geometry.h's text_quad_bounds,
		// beside the glyph quad it has to agree with, and an unrotated string
		// costs it no trigonometry.
		RectangleF text_bounds() const;

		// The same box for a hypothetical draw at another position and scale,
		// so a derived drawable can size a second draw, such as a shadow,
		// exactly rather than assuming it matches the text.
		RectangleF text_bounds_at(const Vector2F& position,
			float scale) const;

	protected:
		const std::wstring& text() const;
		FontHandle font() const;
		const Vector2F& position() const;
		float scale() const;

		virtual void set_text(const std::wstring& text);
		void set_text(std::string_view utf8_text);
		void set_font(const std::string& font_name);
		virtual void set_position(const Vector2F& position);
		virtual void set_scale(float scale);
	private:
		std::wstring text_ = L"";
		FontHandle font_;
		Vector2F position_ = Vector2F::zero;
		float scale_ = 1.0f;

		// Unscaled layout and glyph-cell envelope of text_ in font_. Its
		// position can differ from the layout's (0, 0). See text_bounds().
		RectangleF measured_bounds_ = RectangleF::zero;
		RectangleF measure_bounds(FontHandle font,
			std::wstring_view text) const;
		void remeasure();
	};
}
