#include "engine/render/resource_factory.h"

#include "engine/render/block_decode.h"
#include "engine/render/gl/backend.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/texture_data.h"
#include "engine/render/texture_format.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// The S3TC internal formats, which are an extension rather than core GL
		// on both contexts (Renderer::Impl::block_compression says which
		// context asks under which name). Spelt as the extension's names plus
		// gl_functions.h's suffix, so they compile beside any header that
		// defines them.
		const GLenum GL_COMPRESSED_RGBA_S3TC_DXT1_EXT_ = 0x83F1;
		const GLenum GL_COMPRESSED_RGBA_S3TC_DXT3_EXT_ = 0x83F2;
		const GLenum GL_COMPRESSED_RGBA_S3TC_DXT5_EXT_ = 0x83F3;

		// Which S3TC format a block-compressed texture is uploaded as, on a
		// context that has S3TC. Every enumerator is listed and none falls
		// through a default label, so a new block format is a -Wswitch error
		// under clang and a refusal by name here, never a DXT5 upload.
		GLenum compressed_format(TextureFormat format, const std::string& name)
		{
			switch (format)
			{
			case TextureFormat::bc1_unorm: return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT_;
			case TextureFormat::bc2_unorm: return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT_;
			case TextureFormat::bc3_unorm: return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT_;
			case TextureFormat::r8g8b8a8_unorm:
			case TextureFormat::b8g8r8a8_unorm:
			case TextureFormat::b4g4r4a4_unorm:
				break;
			}

			throw std::runtime_error("Texture '" + name + "' is in a block "
				"format this backend has no S3TC format for (TextureFormat " +
				std::to_string(static_cast<int>(format)) + ").");
		}

		// The uncompressed layouts this backend uploads, and both are given to
		// GL as RGBA.
		//
		// BGRA IS SWAPPED ON THE CPU, ON BOTH CONTEXTS. GL_BGRA has been core
		// since 1.2 and would make b8g8r8a8 a straight upload on the desktop,
		// but it is not an external format GLES accepts, and WebGL2 is GLES.
		// LineSweeper's one texture is b8g8r8a8, so the browser has to swap;
		// the desktop swaps too, because a path only the browser took is one
		// RenderPixelTests never saw. The cost is a pass over the bytes on the
		// load path, for b8g8r8a8 textures only.
		void check_uncompressed(TextureFormat format, const std::string& name)
		{
			switch (format)
			{
			case TextureFormat::r8g8b8a8_unorm:
			case TextureFormat::b8g8r8a8_unorm:
				return;
			case TextureFormat::b4g4r4a4_unorm:
			case TextureFormat::bc1_unorm:
			case TextureFormat::bc2_unorm:
			case TextureFormat::bc3_unorm:
				break;
			}

			throw std::runtime_error("Texture '" + name + "' is " +
				format_name(format) + ", a pixel format this backend cannot "
				"upload (texture_format.h). "
				"b4g4r4a4 is the one this reaches: GL's nearest packing puts "
				"the channels in a different order, so it is a conversion "
				"rather than a constant and is not written until a file "
				"needs it.");
		}

		// The pixels of a b8g8r8a8 texture, every level, as r8g8b8a8. Swapped
		// per level so non-4-byte-aligned level offsets stay intact.
		std::vector<unsigned char> rgba_from_bgra(const TextureData& bgra)
		{
			std::vector<unsigned char> rgba(bgra.pixels);
			for (const TextureLevel& level : bgra.levels)
			{
				const std::size_t end = level.offset + level.size;
				for (std::size_t i = level.offset; i + 3 < end; i += 4)
				{
					std::swap(rgba[i], rgba[i + 2]);
				}
			}
			return rgba;
		}

		// The decoder's refusal, with the texture's name in front of it, which
		// the decoder has no way to know and resource_factory.h promises.
		TextureData decoded_for(const TextureData& texture,
			const std::string& name)
		{
			try
			{
				return decode_block_compressed(texture);
			}
			catch (const std::runtime_error& error)
			{
				throw std::runtime_error("Texture '" + name + "': " +
					error.what());
			}
		}

		struct TextureOwner
		{
			const Renderer::Impl* owner = nullptr;
			std::shared_ptr<GlContextToken> token;
			GLuint name = 0;

			TextureOwner(const Renderer::Impl* owner,
				std::shared_ptr<GlContextToken> token, GLuint name)
				: owner(owner), token(std::move(token)), name(name) {}

			~TextureOwner()
			{
				if (this->name != 0 && this->owner != nullptr &&
					this->owner->context_ready() && this->token &&
					this->token->alive && this->token->is_current())
				{
					glDeleteTextures(1, &this->name);
				}
			}

			// One owner per name: a copy would delete it twice.
			TextureOwner(const TextureOwner&) = delete;
			TextureOwner& operator=(const TextureOwner&) = delete;
		};
	}

	void add_texture_asset(Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		const TextureData& texture)
	{
		// The renderer is named only so that this cannot be called before the
		// context exists - there is no per-device handle to fetch, because in
		// GL the current context is ambient rather than an argument.
		if (renderer.impl()->context == nullptr)
		{
			throw std::runtime_error("Texture '" + name + "' was loaded before "
				"create_device made a context.");
		}
		if (!renderer.impl()->context_ready())
		{
			throw std::runtime_error("Texture '" + name + "' was loaded while "
				"the GL context is lost or awaiting restoration.");
		}
		check_texture_dimension_limit(name, texture.width, texture.height,
			renderer.texture_dimension_limit());
		check_texture_data(name, texture);

		// GL QUEUES ERRORS AND HANDS THEM OUT ONE AT A TIME, so an error raised
		// by anything earlier is still waiting and the check below would report
		// it as this texture's. Drained first, which is the difference between
		// a message naming the real problem and one naming the last innocent
		// caller.
		while (glGetError() != GL_NO_ERROR)
		{

		}

		// A CONTEXT WITHOUT S3TC IS HANDED THE PIXELS THE BLOCKS ENCODE, decoded
		// by the engine (block_decode.h) rather than refused. Compressed art
		// is the common case and every font atlas is block compressed
		// (texture_format.h), so refusing would leave such a context with
		// little art and no text - and such a context is the usual one in a
		// browser on a phone, GLES 3.0 itself having no S3TC. The decoded copy
		// is uploaded exactly as an r8g8b8a8 texture from a file would be, so
		// the path is the uncompressed one below and not a third. Decoding
		// before anything is allocated keeps a refusal here leaving GL as it
		// found it, like the format check.
		const auto s3tc_dimensions_aligned = [](const TextureData& data) -> bool
		{
			for (std::size_t i = 0; i < data.levels.size(); ++i)
			{
				const TextureLevel& level = data.levels[i];
				const bool width_ok = (level.width % 4) == 0 || (i > 0 && level.width <= 2);
				const bool height_ok = (level.height % 4) == 0 || (i > 0 && level.height <= 2);
				if (!width_ok || !height_ok)
				{
					return false;
				}
			}
			return true;
		};

		const bool decode = is_block_compressed(texture.format) &&
			(!renderer.impl()->block_compression || !s3tc_dimensions_aligned(texture));
		const TextureData decoded = decode
			? decoded_for(texture, name)
			: TextureData();
		const TextureData& source = decode ? decoded : texture;

		const bool compressed = is_block_compressed(source.format);
		GLenum compressed_upload = 0;
		if (compressed)
		{
			compressed_upload = compressed_format(source.format, name);
		}
		else
		{
			check_uncompressed(source.format, name);
		}

		// Swapped before anything is allocated, so a refusal above and an
		// allocation failure here both leave GL as they found it.
		const std::vector<unsigned char> swapped =
			source.format == TextureFormat::b8g8r8a8_unorm
			? rgba_from_bgra(source)
			: std::vector<unsigned char>();
		const std::vector<unsigned char>& pixels =
			swapped.empty() ? source.pixels : swapped;

		const std::shared_ptr<GlContextToken> token =
			renderer.impl()->current_context_token();
		TextureOwner pending{ renderer.impl(), token, 0 };
		glGenTextures(1, &pending.name);
		glBindTexture(GL_TEXTURE_2D, pending.name);

		// The level range, stated rather than left at the default. GL's default
		// max level is 1000, and a texture whose chain stops earlier than the
		// sampler expects is incomplete - which draws black rather than
		// failing, and is the classic way a single-level texture disappears.
		//
		// It is belt and braces, because this backend's min filters are the
		// non-mipmap ones and so ask for no level this could be wrong about.
		// It stays because completeness is a property of the texture rather
		// than of whoever samples it, and the day a sampler here changes is
		// not the day to rediscover that.
		glTexParameteri(GL_TEXTURE_2D, static_cast<GLenum>(
			GL_TEXTURE_BASE_LEVEL_), 0);
		glTexParameteri(GL_TEXTURE_2D, static_cast<GLenum>(
			GL_TEXTURE_MAX_LEVEL_),
			static_cast<GLint>(source.levels.size()) - 1);

		// Rows are packed, which is what both readers produce and is not GL's
		// default of four-byte alignment.
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

		for (std::size_t i = 0; i < source.levels.size(); i++)
		{
			const TextureLevel& level = source.levels[i];
			const void* bytes = pixels.data() + level.offset;

			if (compressed)
			{
				glCompressedTexImage2D(GL_TEXTURE_2D, static_cast<GLint>(i),
					compressed_upload,
					static_cast<GLsizei>(level.width),
					static_cast<GLsizei>(level.height), 0,
					static_cast<GLsizei>(level.size), bytes);
			}
			else
			{
				glTexImage2D(GL_TEXTURE_2D, static_cast<GLint>(i), GL_RGBA8,
					static_cast<GLsizei>(level.width),
					static_cast<GLsizei>(level.height), 0,
					GL_RGBA, GL_UNSIGNED_BYTE,
					bytes);
			}
		}

		glBindTexture(GL_TEXTURE_2D, 0);

		GLenum first_error = GL_NO_ERROR;
		for (GLenum err = glGetError(); err != GL_NO_ERROR; err = glGetError())
		{
			if (first_error == GL_NO_ERROR)
			{
				first_error = err;
			}
		}
		if (first_error != GL_NO_ERROR)
		{
			throw std::runtime_error("The driver rejected texture '" + name +
				"' (" + format_name(texture.format) + ") at " +
				std::to_string(texture.width) + "x" +
				std::to_string(texture.height) + " with GL error " +
				std::to_string(static_cast<unsigned int>(first_error)) + ".");
		}

		std::unique_ptr<GlTexture> owned = std::make_unique<GlTexture>(
			pending.name, texture.width, texture.height, 0,
			token, token ? token->generation : 0u);
		pending.name = 0;
		resources.impl()->add_texture(name, std::move(owned));
		resources.forget_render_target_named(name);
	}

	TextureHandle add_render_target(Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		int width,
		int height)
	{
		Renderer::Impl& impl = *renderer.impl();
		check_render_target_request(name, width, height,
			impl.context != nullptr, impl.frame_begun,
			renderer.texture_dimension_limit());
		if (!impl.context_ready())
		{
			throw std::runtime_error("Render target '" + name +
				"' cannot be created while the OpenGL context is lost.");
		}

		const float transparent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		const std::string label = "Render target '" + name + "'";
		const GlOffscreenTarget created = create_gl_offscreen_target(
			width, height, transparent, label.c_str());

		const std::shared_ptr<GlContextToken> token =
			impl.current_context_token();
		struct TargetOwner
		{
			const Renderer::Impl* owner = nullptr;
			std::shared_ptr<GlContextToken> token;
			GLuint texture = 0;
			GLuint framebuffer = 0;

			TargetOwner(const Renderer::Impl* owner,
				std::shared_ptr<GlContextToken> token,
				GLuint texture, GLuint framebuffer)
				: owner(owner), token(std::move(token)),
				  texture(texture), framebuffer(framebuffer) {}

			~TargetOwner()
			{
				const bool can_delete = this->owner != nullptr &&
					this->owner->context_ready() && this->token &&
					this->token->alive && this->token->is_current();
				if (can_delete && this->framebuffer != 0)
				{
					glDeleteFramebuffers(1, &this->framebuffer);
				}
				if (can_delete && this->texture != 0)
				{
					glDeleteTextures(1, &this->texture);
				}
			}

			TargetOwner(const TargetOwner&) = delete;
			TargetOwner& operator=(const TargetOwner&) = delete;
		};
		TargetOwner owner{ &impl, token, created.texture, created.framebuffer };

		std::unique_ptr<GlTexture> owned = std::make_unique<GlTexture>(
			owner.texture, width, height, owner.framebuffer,
			token, token ? token->generation : 0u);
		owner.texture = 0;
		owner.framebuffer = 0;
		resources.impl()->add_texture(name, std::move(owned));
		const TextureHandle handle = resources.resolve_texture(name);
		resources.record_render_target(name, handle, width, height);
		return handle;
	}
}
