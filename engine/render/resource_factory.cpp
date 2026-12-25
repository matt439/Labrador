#include "engine/render/resource_factory.h"

#include "engine/core/file_path.h"
#include "engine/render/dds_file.h"
#include "engine/render/font.h"
#include "engine/render/png_file.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/sprite_font_file.h"
#include "engine/render/texture_data.h"
#include "engine/render/truetype_font_file.h"

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// The stand-in glyph a font draws when asked for one it does not have.
		//
		// WITHOUT ONE, A MISSING GLYPH IS AN EXCEPTION. Font::drawn throws when
		// there is no stand-in, and U+0000 - "nobody chose" - is what every
		// .spritefont in this tree carries, because it is what MakeSpriteFont
		// writes by default, along with exactly 95 glyphs, U+0020 to U+007E.
		// Nothing chose that region and nothing records it, so without a
		// stand-in any character a text editor inserts on its own - a curly
		// apostrophe, an en-dash - would kill the process on the frame that
		// first drew it, typically several screens from wherever the string
		// was read.
		//
		// text_encoding.h promises that invalid UTF-8 becomes U+FFFD so that
		// "text about to be drawn should show mojibake, not vanish" - and
		// U+FFFD is outside 32..126, so that promise needs a stand-in to keep.
		//
		// Degradation rather than a throw is also what the audio half of the
		// loader does: a missing optional wave bank becomes a bank that
		// plays nothing rather than a dead process.
		//
		// '?' FIRST, ' ' AFTER IT, and nothing if the font has neither. A
		// question mark says "something was here and could not be drawn", which
		// is the mojibake text_encoding.h asks for; a space says only that the
		// text is oddly spaced, and is the better of the two only when there is
		// no question mark to be had. A font with neither is not a text font -
		// an icon atlas, say - and is left exactly as it was rather than warned
		// about, because there is nothing wrong with it.
		//
		// THE FILE'S OWN CHOICE IS HONOURED FIRST: a .spritefont says which
		// character it would like. It is U+0000 in every font here; a font
		// built by somebody who did choose gets what they chose.
		void install_stand_in(Font& font, char32_t chosen)
		{
			if (chosen != 0 && font.contains(chosen))
			{
				font.set_stand_in(chosen);
				return;
			}
			if (font.contains(U'?'))
			{
				font.set_stand_in(U'?');
				return;
			}
			if (font.contains(U' '))
			{
				font.set_stand_in(U' ');
			}
		}
	}

	namespace
	{
		std::string join_asset_path(const std::string& directory,
			const std::string& filename)
		{
			if (directory.empty() || directory.back() == '/' ||
				directory.back() == '\\')
			{
				return directory + filename;
			}
			return directory + "/" + filename;
		}
	}

	void load_texture_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& directory,
		const std::string& name)
	{
		const std::string dds = join_asset_path(directory, name + ".dds");
		const std::string png = join_asset_path(directory, name + ".png");
		const bool has_dds = std::filesystem::exists(path_from_utf8(dds));
		const bool has_png = std::filesystem::exists(path_from_utf8(png));

		// Both is a content bug with no right answer - which one the artist
		// last exported is not something a loader can know - so it is named
		// rather than resolved by a precedence nobody would remember.
		if (has_dds && has_png)
		{
			throw std::runtime_error("Texture '" + name + "' has two files, " +
				dds + " and " + png + ": delete one.");
		}
		if (has_png)
		{
			add_texture_asset(renderer, resources, name, read_png_file(png));
			return;
		}
		if (!has_dds)
		{
			throw std::out_of_range("No file at " + dds + " or " + png + ".");
		}
		add_texture_asset(renderer, resources, name, read_dds_file(dds));
	}

	void add_white_texture(const Renderer& renderer, RenderResources& resources)
	{
		TextureData texture;
		texture.width = 1;
		texture.height = 1;
		texture.levels.push_back(texture_level(texture.format, 1, 1, 0));
		texture.pixels.assign(4, 255);
		add_texture_asset(renderer, resources, white_texture_name, texture);
		resources.set_white_texture(
			resources.resolve_texture(white_texture_name));
	}

	void add_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		const SpriteFontFile& file)
	{
		// THE ATLAS GOES IN THE TEXTURE TABLE, UNDER A NAME NO MANIFEST CAN
		// PRODUCE. It has to be in there rather than held by the Font: the
		// table is what a device loss empties and a reload refills, and a
		// texture the table has never heard of would survive a loss as a
		// dangling pointer inside a font that nothing thinks is a device
		// resource. The colon is what makes the name safe - it cannot appear in
		// a Windows filename, and every other name in this table is one.
		const std::string atlas_name = "font:" + name;
		add_texture_asset(renderer, resources, atlas_name, file.atlas);

		std::unique_ptr<Font> font = std::make_unique<Font>(
			resources.resolve_texture(atlas_name), file.glyphs,
			file.line_spacing);
		install_stand_in(*font, file.stand_in);

		resources.add_font(name, std::move(font));
	}

	void load_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& directory,
		const std::string& name)
	{
		const SpriteFontFile file =
			read_sprite_font_file(join_asset_path(directory, name + ".spritefont"));
		add_font_asset(renderer, resources, name, file);
	}

	void load_truetype_font_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& path,
		const std::string& name,
		const TrueTypeFontOptions& options)
	{
		const SpriteFontFile file = read_truetype_font_file(path, options);
		add_font_asset(renderer, resources, name, file);
	}

	void restore_render_targets(const Renderer& renderer,
		RenderResources& resources)
	{
		const std::vector<RenderResources::RenderTargetDescriptor> descriptors =
			resources.render_target_descriptors();
		for (const RenderResources::RenderTargetDescriptor& entry : descriptors)
		{
			static_cast<void>(add_render_target(renderer, resources, entry.name,
				entry.width, entry.height));
		}
	}
}
