#pragma once

#include "engine/render/renderer.h"

#include <string>

namespace labrador
{
	class Renderer;
	class RenderResources;
	struct SpriteFontFile;
	struct TextureData;
	struct TrueTypeFontOptions;

	// Builds the resources that only exist on a device, and puts them in the
	// table.
	//
	// THE LOADERS ARE THE ENGINE'S AND add_texture_asset IS THE BACKEND'S, and
	// the line between them is the point of the file: load_texture_asset,
	// load_font_asset and add_white_texture are the engine's. Loading a
	// texture is: work out the path, read the file, put the result in the
	// table. Only the third step names a graphics type. So the first two are
	// written once, in resource_factory.cpp, and a backend supplies
	// add_texture_asset and nothing else - which is the whole of what a port
	// owes for content, and costs what the API charges.
	// engine/render/SEAM.md#4 orders the backends by it.
	//
	// Nothing declared here names a graphics type, so a caller compiles against
	// it with no backend header in scope. Asking for a backend that was not built
	// is a missing symbol at link rather than a failure at run time (T5).
	//
	// THE FILE EXTENSION IS NOT A PARAMETER, AND IT IS NOT THE BACKEND'S. A kind
	// owns its own file naming (resource_loader.h), and ".dds", ".png" and
	// ".spritefont" are not what a backend decodes: the readers are
	// engine/render/dds_file.*, png_file.* and sprite_font_file.*, so every
	// backend reads the same files the same way and no extension appears in
	// engine/render/<backend>/ at all.

	// Loads the texture named by `directory` and `name` onto the renderer's
	// device, and adds it to `resources` under `name`. The file is
	// `name`.dds or `name`.png, whichever exists (png_file.h says what a PNG
	// costs against a .dds).
	//
	// Throws std::out_of_range naming both paths if neither exists, and
	// std::runtime_error naming both if both do: which one the artist last
	// exported is not something a loader can know. A file that is there and
	// will not decode throws std::runtime_error naming the path and the
	// problem (T6). One throw carrying an eight-digit HRESULT makes
	// "the artist has not exported it yet" and "the artist exported a cube map"
	// the same message.
	void load_texture_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& directory,
		const std::string& name);

	// The same for a font, and it installs the stand-in glyph drawn for a
	// character the font does not have.
	//
	// It also adds the font's atlas to the texture table, under "font:<name>" -
	// a name no manifest can produce, because a colon cannot appear in a
	// filename. A font is engine data over a texture handle (font.h), and its
	// atlas has to be in the table like any other texture so that a device loss
	// empties it and a reload refills the same slot.
	void load_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& directory,
		const std::string& name);

	// Installs a decoded or baked SpriteFontFile onto the renderer's device
	// under `name` (storing its atlas under "font:<name>") and installs the
	// stand-in glyph.
	void add_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		const SpriteFontFile& file);

	// Bakes the TrueType/OpenType font at UTF-8 `path` using `options` and
	// installs it into `resources` under `name` via add_font_asset.
	void load_truetype_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& path,
		const std::string& name,
		const TrueTypeFontOptions& options);

	// The name the engine's own white texture is in the table under: one
	// opaque white texel, which is what a solid rectangle is drawn from -
	// draw_sprite over source RectangleI(0, 0, 1, 1), tinted. The seam has no
	// rectangle call because a rectangle is a sprite; this is the sprite, so
	// a game draws a bar with no content file of its own.
	//
	// The colon is the font atlas's argument again: no manifest can name it,
	// so it never collides with a game's texture.
	inline constexpr const char* white_texture_name = "engine:white";

	// Adds the white texture to `resources` under white_texture_name, on the
	// renderer's device, by the same rules as add_texture_asset.
	//
	// Application calls it once the table is set and again after a device
	// restore, so a game run by the shell only resolves the name. A caller
	// that builds its own Renderer and table - a test, a tool - calls it
	// itself, after create_device.
	void add_white_texture(const Renderer& renderer, RenderResources& resources);

	// THE ONE LINE OF ALL THIS THAT A BACKEND WRITES. Makes a texture on the
	// renderer's device from bytes the engine has already decoded
	// (engine/render/texture_data.h), and puts it in the table under `name`.
	//
	// The engine functions above call it, so a backend never sees a file; a
	// test or a tool may call it directly to install TextureData it built
	// itself. An unsupported format throws std::runtime_error naming `name`
	// and the format, which is the answer a backend that cannot
	// upload block compression owes rather than a blank texture.
	// A width or height above renderer.texture_dimension_limit(), when known,
	// throws std::runtime_error naming the texture, requested dimensions and
	// limit before allocating or replacing a resource. This check does not
	// replace the backend's format, image-data or allocation checks.
	// GL also refuses an upload by name while its context is lost or awaiting
	// restoration; a lost context cannot create a resource.
	//
	// AFTER create_device, AND THAT IS A RULE OF THE SEAM RATHER THAN ONE
	// BACKEND'S PREFERENCE. `renderer` is named here only because a texture is
	// made on a device, so there has to be one; a call before there is throws
	// std::runtime_error naming `name`. The ordering is fixed the other way
	// round from set_resources, which is why it is easy to get wrong: the
	// device comes first, then the table, then the content.
	//
	// AND NOT BETWEEN begin_frame AND submit, WHICH IS THE OTHER HALF OF THE
	// SAME RULE. Re-loading a name is ordinary and supported - the table
	// writes the new texture into the slot the name already holds, so every
	// handle resolved from it stays valid, and RenderPixelTests pins that
	// three hundred times over. What is not supported is doing it while a
	// frame is open. A recorded draw holds whatever its backend calls a
	// texture, taken at draw time and not owned: an ID3D11ShaderResourceView*,
	// a GL texture name, a const VulkanTexture* - and a
	// rasterising backend does not look at it again until submit(), by which
	// time the re-load has released it. The null backend reads the texture at
	// draw time and records a size, so it answers differently, which is what
	// makes this undefined rather than merely dangerous: the backends behave
	// two ways, and no caller could tell them apart on purpose. Load content
	// between frames.
	void add_texture_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		const TextureData& texture);

	// Creates a game-owned offscreen render target (8-bit UNORM, premultiplied,
	// top-row-first on every backend) and registers it in `resources` under
	// `name` so later views can sample it with DrawList::draw_sprite.
	//
	// Must be called after create_device and outside an open frame
	// (std::logic_error otherwise). Throws std::invalid_argument for an empty
	// or NUL-containing name or non-positive dimensions, and std::runtime_error
	// if dimensions exceed renderer.texture_dimension_limit() or the backend
	// refuses creation. Recorded in `resources` so restore_render_targets can
	// recreate it empty after device loss.
	TextureHandle add_render_target(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		int width,
		int height);

	// Recreates every game-owned render target recorded in `resources` empty
	// after a device restore. Application calls this automatically in
	// on_device_restored().
	void restore_render_targets(const Renderer& renderer,
		RenderResources& resources);
}
