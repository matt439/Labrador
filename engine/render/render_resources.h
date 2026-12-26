#pragma once

#include "engine/core/handle.h"
#include "engine/core/registry.h"
#include "engine/render/font.h"
#include "engine/render/renderer.h"
#include "engine/render/sprite_sheet.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace labrador
{
	struct TextureData;
	// Everything drawing reads from, cached by name: the textures the GPU holds,
	// the fonts built from them, and the sheets that index them. Named resources
	// in, handles out - the loader that fills it decides what a name means and
	// where the bytes came from.
	//
	// For renderer writers:
	//
	// BEHIND THE SEAM, and this is why the pimpl: the storage of a texture is
	// whatever the backend calls one, and a translation unit that resolved a
	// name would otherwise compile a graphics API to do it. Without it a
	// headless test could not construct a TextObject, whose constructor
	// resolves a font and measures a string.
	//
	// THE RULE ABOUT WHICH HALF LIVES WHERE, and it is one rule rather than a
	// decision per method: a call whose signature names a backend type is on
	// Impl, in engine/render/<backend>/backend.h, and the resource factory
	// includes that header deliberately; nothing else does. A call whose
	// signature names only engine types is here.
	//
	// The storage follows the same rule. The font and sheet tables are members
	// of this class and only the texture table is on Impl, because a Font and a
	// SpriteSheet are engine data (font.h, sprite_sheet.h) and a texture is not.
	// That is why the methods below are compiled once rather than once per
	// backend, and it costs no indirection: a pimpl is there so a caller
	// resolving a name does not compile a graphics API, and a table of engine
	// data behind one is hidden from nobody. SEAM.md#4 carries the argument.
	class RenderResources
	{
	public:
		// A sheet is engine data - frame rectangles and strip timings over a
		// texture handle - so unlike Texture and Font it is a real type here.
		using SpriteSheetHandle = Handle<SpriteSheet>;

		RenderResources();
		~RenderResources();

		RenderResources(RenderResources&&) noexcept;
		RenderResources& operator=(RenderResources&&) noexcept;
		RenderResources(const RenderResources&) = delete;
		RenderResources& operator=(const RenderResources&) = delete;

		// Load-time. Adding one twice under the same name replaces it, which is
		// what a device restore does to the texture underneath a sheet.
		void add_sprite_sheet(const std::string& sprite_sheet_name,
			std::unique_ptr<SpriteSheet> sprite_sheet);

		// The same, for a font, and it is here beside the sheets rather than on
		// Impl beside the textures for the reason stated above: a Font is engine
		// data (font.h), so its signature names nothing a backend owns.
		//
		// The atlas underneath it is a texture like any other and goes in through
		// Impl, which is the one part of loading a font that does need a device.
		void add_font(const std::string& font_name,
			std::unique_ptr<Font> font);

		// Releases a single resource slot while keeping its name mapping, so
		// existing handles still name the slot and throw std::out_of_range on
		// read until refilled. Throws std::out_of_range for an unresolved
		// handle.
		//
		// PRECONDITION for release_texture: call between frames when the GPU
		// is no longer sampling the texture (for example, during a level or
		// state transition).
		void release_texture(TextureHandle texture);
		void release_font(FontHandle font);
		void release_sprite_sheet(SpriteSheetHandle sprite_sheet);

		// A game does not call this; the shell's device-loss callback does.
		//
		// Drops everything the device owns, leaving the names - and therefore
		// every handle resolved from them - in place, so that a drawable holding
		// one before the loss draws the right thing after the reload refills its
		// slot.
		//
		// PRECONDITION: IT IS THE FIRST HALF OF A DEVICE LOSS, NOT A WAY TO DROP
		// TEXTURES. What may follow it is a device being remade and the names
		// being reloaded into it, which is what DeviceNotify guarantees and what
		// Application::on_device_lost/on_device_restored do.
		//
		// For renderer writers:
		//
		// TEXTURES, AND THAT IS THE WHOLE LIST. The sheets are not device
		// resources: a sheet's device half is its texture, which is a handle. A
		// font's is too - so a device loss takes a font's atlas out of the texture
		// table and leaves the glyphs, the spacing and the handle that names the
		// atlas exactly where they were.
		//
		// IT IS ON THE SEAM RATHER THAN ON Impl, unlike the adds beside it,
		// because its signature names nothing a backend owns and its one caller is
		// the shell - which learns from DeviceNotify that a device it has never
		// heard of has gone away. Making the shell say which *kinds* of resource a
		// loss takes would be the seam telling it what a texture is.
		void release_device_resources();

		// CONSTRAINT: A RenderResources OUTLIVES THE Renderer IT WAS FILLED
		// AGAINST. Members destruct in reverse declaration order, so keeping it
		// means declaring the table BEFORE the renderer - which is the opposite
		// of the order they are CREATED in, and the paragraph on set_resources in
		// renderer.h says why that order is forced the other way. Everything in
		// this repository that holds both keeps it: engine/app/application.h, and
		// every test and benchmark harness that stands in for a shell.
		//
		// For renderer writers:
		//
		// This class holds whatever a backend calls a texture, and on some
		// backends that is a resource the GPU may still be reading - a VkImage
		// on vulkan - whose only wait is ~Renderer::Impl, so a shell that
		// declares its table after its renderer releases every texture ahead of
		// the one wait on the whole shutdown path. The Vulkan validation layers
		// report that as destroying a VkImage while it is still in use.
		//
		// It is stated here rather than only kept, because breaking it costs
		// nothing on any other backend, so a shell built against one of those
		// never finds out.
		//
		// Nothing here needs the renderer to still be alive, and on the Vulkan
		// backend that is true by construction rather than by luck: a VkImage is a
		// handle with no reference in it and vkDestroyImage takes the device as an
		// argument, so every VulkanTexture holds a shared_ptr to the device it was
		// made on - COM's guarantee written out. engine/render/vulkan/
		// device_resources.h carries that argument.

		// Load-time. Each throws std::out_of_range naming the resource if nothing
		// has loaded it, so a misspelt name in a definition file fails while the
		// level is loading rather than on the frame that first drew it.
		//
		// A handle outlives a device loss. It names a slot, and reload_device_
		// resources() refills slots rather than making new ones, so a drawable
		// resolved before the loss draws the right thing after it - which a cached
		// texture or font pointer would not, both being remade.
		TextureHandle resolve_texture(const std::string& texture_name) const;
		FontHandle resolve_sprite_font(const std::string& font_name) const;
		SpriteSheetHandle resolve_sprite_sheet(
			const std::string& sprite_sheet_name) const;

		// The current texture's width and height in texels. Safe for concurrent
		// reads while resources are unchanged. Throws std::out_of_range for an
		// unresolved handle or a released slot. A retained handle reads the
		// replacement texture's dimensions after a reload refills its slot.
		Vector2I texture_size(TextureHandle texture) const;

		// A frame and the sheet it was resolved against, which only
		// resolve_sheet_frame can make - so the pair cannot be mismatched: a
		// frame handle means nothing against any sheet but its own, and this
		// type has no way to say otherwise. It is two handles and costs
		// nothing to copy, which is what lets per-frame code re-point a
		// drawable without touching a string.
		//
		// It is meaningful only against the RenderResources that resolved it.
		// Default-constructed is unresolved, and a drawable given one throws.
		// Like any handle it survives release_device_resources, because both
		// halves name slots; a sheet replaced by add_sprite_sheet with its
		// frames in another order is not the sheet the pair was resolved
		// against.
		class SheetFrame
		{
		public:
			SheetFrame() = default;

			SpriteSheetHandle sheet() const { return this->sheet_; }
			SpriteSheet::FrameHandle frame() const { return this->frame_; }

			bool operator==(const SheetFrame& other) const = default;

		private:
			friend class RenderResources;

			SheetFrame(SpriteSheetHandle sheet,
				SpriteSheet::FrameHandle frame) :
				sheet_(sheet), frame_(frame) {}

			SpriteSheetHandle sheet_;
			SpriteSheet::FrameHandle frame_;
		};

		// The same, for an animation strip: strip() in place of frame(), made
		// only by resolve_sheet_strip.
		class SheetStrip
		{
		public:
			SheetStrip() = default;

			SpriteSheetHandle sheet() const { return this->sheet_; }
			SpriteSheet::StripHandle strip() const { return this->strip_; }

			bool operator==(const SheetStrip& other) const = default;

		private:
			friend class RenderResources;

			SheetStrip(SpriteSheetHandle sheet,
				SpriteSheet::StripHandle strip) :
				sheet_(sheet), strip_(strip) {}

			SpriteSheetHandle sheet_;
			SpriteSheet::StripHandle strip_;
		};

		// Load-time, like the resolves above: each resolves the sheet and then
		// the element in it, and throws std::out_of_range naming whichever of
		// the two names is missing - for a missing element, naming the sheet
		// it was looked for in as well.
		SheetFrame resolve_sheet_frame(const std::string& sheet_name,
			const std::string& frame_name) const;
		SheetStrip resolve_sheet_strip(const std::string& sheet_name,
			const std::string& strip_name) const;

		// Per-draw, and const because they are called from render workers. Throws
		// std::out_of_range if the handle is unresolved.
		//
		// A sheet is not a device resource - a device loss takes its texture, and
		// the texture is a handle - so this one never reports "released".
		const SpriteSheet* sprite_sheet(SpriteSheetHandle sprite_sheet) const;

		// The by-name read, for load-time callers that have a name and want the
		// sheet now. Nothing on the draw path may use it.
		const SpriteSheet* sprite_sheet(const std::string& sprite_sheet_name) const;

		// The same, for a font, and it is the same because a Font is the same kind
		// of thing a SpriteSheet is: engine data over a texture handle.
		//
		// IT DOES NOT MAKE THE QUERIES BELOW REDUNDANT. Those are what a caller
		// wants - its extent, line breaks and glyph coverage - and
		// measure_text is a pinned term of the pixel contract
		// (tests/render/text_pixel_tests.cpp). This is what the engine's own draw path
		// wants, because a glyph walk needs the Font itself.
		const Font* font(FontHandle font) const;

		// The unscaled extent of `text` in `font`.
		//
		// MEASUREMENT IS EAGER, and it lives here rather than on Renderer because
		// measuring needs the font table and this is the font table. The
		// alternative - a cache inside TextObject filled on first read - is
		// unsound rather than merely slower: text_bounds() is const and every view
		// worker enters it on the same object at the same time, so a mutable cache
		// filled on first read is a data race by construction.
		//
		// So a TextObject measures in its constructor, on one thread, through
		// exactly the pointer it already holds.
		Vector2F measure_text(FontHandle font,
			const std::wstring& text) const;
		Vector2F measure_text(FontHandle font,
			std::string_view utf8) const;

		// Font::wrap through the current font in this handle's slot. Returns an
		// owned string; width and break rules are Font::wrap's unscaled contract.
		// Throws std::out_of_range for an unresolved handle, even for empty text,
		// before the font validates width. Recompute when text/font/width changes.
		std::wstring wrap_text(FontHandle font, std::wstring_view text,
			float width) const;
		std::string wrap_text(FontHandle font, std::string_view utf8,
			float width) const;

		// Whether `font` has a glyph for every character in `text`, and where the
		// first character it has none for is - wstring_view::npos for the wide
		// overload, or string_view::npos for the UTF-8 overload, when there is
		// none.
		//
		// ASKED OF THE ATLAS, NOT OF WHAT WOULD HAPPEN. The loader installs a
		// stand-in glyph on every font that offers a candidate - the font's own
		// default character, then '?', then ' '. A missing glyph uses the selected
		// stand-in when drawn, measured or wrapped; without one, those operations
		// throw std::runtime_error. This query asks "will the player read what I
		// wrote", independently of substitution.
		//
		// WHY A CLIENT WANTS TO ASK. Without it a client can only guess, or convert
		// every content string through a hand-written table of what it believes the
		// font holds. With it, a string the font cannot spell can be refused while
		// content loads, rather than shown as question marks when a player reaches
		// the screen that draws it.
		//
		// For the wide overload, indices are per UTF-16 code unit (so a
		// character outside the basic plane is two units on Windows and reports
		// at the first). The UTF-8 overload decodes whole char32_t code points
		// directly and returns the starting byte offset of the unrenderable
		// code point (matching engine/render/font.h).
		//
		// A LINE FEED IS NOT AN UNRENDERABLE CHARACTER. U+000A and U+000D lay text
		// out rather than appearing in it, no atlas holds a glyph for either, and
		// the pen walk answers both itself - so they are skipped here too. Asking
		// the atlas about them condemns strings that draw perfectly well.
		bool can_render(FontHandle font, std::wstring_view text) const;
		bool can_render(FontHandle font, std::string_view utf8) const;
		size_t first_unrenderable(FontHandle font,
			std::wstring_view text) const;
		size_t first_unrenderable(FontHandle font,
			std::string_view utf8) const;

		// The white texture's handle, cached by add_white_texture so
		// DrawList::draw_rect can draw solid rectangles without a per-frame
		// name lookup. Unresolved until add_white_texture runs.
		TextureHandle white_texture() const { return this->white_texture_; }

		// Recorded metadata for game-owned render targets created via
		// add_render_target, preserved across device loss so
		// restore_render_targets can recreate them empty.
		struct RenderTargetDescriptor
		{
			std::string name;
			TextureHandle handle;
			int width = 0;
			int height = 0;
		};

		// Whether `texture` was created as a game-owned render target.
		// Throws std::out_of_range if `texture` is unresolved.
		bool is_render_target(TextureHandle texture) const;

		const std::vector<RenderTargetDescriptor>& render_target_descriptors() const
		{
			return this->render_targets_;
		}

		// The texture table, for the resource factory that fills it. Declared in
		// the backend's own header rather than here - see the class comment.
		class Impl;
		Impl* impl() const { return this->impl_.get(); }

	private:
		friend void add_white_texture(Renderer& renderer,
			RenderResources& resources);
		friend void add_texture_asset(Renderer& renderer,
			RenderResources& resources, const std::string& name,
			const TextureData& texture);
		friend TextureHandle add_render_target(Renderer& renderer,
			RenderResources& resources, const std::string& name,
			int width, int height);

		void set_white_texture(TextureHandle texture) { this->white_texture_ = texture; }
		void record_render_target(const std::string& name, TextureHandle handle,
			int width, int height);
		void forget_render_target(TextureHandle handle);
		void forget_render_target_named(std::string_view name);

		// The two tables whose resource type is an engine type, so neither needs
		// hiding. A device loss touches neither: a font's device half is its
		// atlas, which is a texture handle, and a sheet's is the same.
		Registry<Font> fonts_{ "Font" };
		Registry<SpriteSheet> sprite_sheets_{ "SpriteSheet" };
		TextureHandle white_texture_;
		std::vector<RenderTargetDescriptor> render_targets_;

		std::unique_ptr<Impl> impl_;
	};
}
