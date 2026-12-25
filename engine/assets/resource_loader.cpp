#include "engine/assets/resource_loader.h"

#include "engine/assets/sound_bank_loader.h"
#include "engine/assets/sprite_sheet_loader.h"
#include "engine/assets/truetype_font_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/music_stream.h"
#include "engine/audio/wav_file.h"
#include "engine/core/diagnostic.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"

#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace labrador
{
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

		void reject_embedded_nul(const std::string& value, const char* what)
		{
			if (value.find('\0') != std::string::npos)
			{
				throw std::invalid_argument(std::string("ResourceLoader: ") +
					what + " must not contain embedded NUL characters.");
			}
		}
	}
	ResourceLoader::ResourceLoader(RenderResources* render_resources,
		const Renderer* renderer, AudioResources* audio_resources,
		AudioDevice* audio_device) :
		render_resources_(render_resources),
		renderer_(renderer),
		audio_resources_(audio_resources),
		audio_device_(audio_device)
	{
		this->register_builtin_kinds();
	}

	void ResourceLoader::register_kind(const std::string& kind,
		AssetKind asset_kind)
	{
		if (!asset_kind.load)
		{
			throw std::invalid_argument("ResourceLoader::register_kind('" +
				kind + "') requires a non-empty load callback.");
		}
		this->kinds_[kind] = std::move(asset_kind);
	}

	// The kinds the engine can build without being told anything about the
	// game. Each is a pair: how to load it, and what a device restore does to it.
	void ResourceLoader::register_builtin_kinds()
	{
		const auto texture = [this](const std::string& directory,
			const std::string& name, bool /*optional*/)
			{ this->load_texture(directory, name); };

		const auto font = [this](const std::string& directory,
			const std::string& name, bool /*optional*/)
			{ this->load_sprite_font(directory, name); };

		const auto truetype_font = [this](const std::string& directory,
			const std::string& name, bool /*optional*/)
			{ this->load_truetype_font(directory, name); };

		// A texture and a font are remade outright, so the reload is the load.
		this->register_kind("texture", { texture, texture });
		this->register_kind("font", { font, font });
		this->register_kind("truetype_font", { truetype_font, truetype_font });

		// A sheet's reload is its texture's reload and nothing else. No third
		// function re-seating a new device resource into the existing SpriteSheet
		// by hand: the sheet holds a TextureHandle, the reload refills that
		// handle's slot, and the sheet is untouched.
		this->register_kind("sprite_sheet",
			{
				[this](const std::string& directory, const std::string& name,
					bool /*optional*/)
				{
					this->load_sprite_sheet(directory, name);
				},
				texture
			});

		// A sound bank is not a device resource, and every live object holds a
		// borrowed SoundBank*, so a device restore must leave it alone.
		this->register_kind("sound_bank",
			{
				[this](const std::string& directory, const std::string& name,
					bool optional)
				{
					this->load_sound_bank(optional, directory, name);
				},
				nullptr
			});
		this->register_kind("wave",
			{
				[this](const std::string& directory, const std::string& name,
					bool optional)
				{
					this->load_wave(optional, directory, name);
				},
				nullptr
			});
		this->register_kind("music",
			{
				[this](const std::string& directory, const std::string& name,
					bool optional)
				{
					this->load_music(optional, directory, name);
				},
				nullptr
			});
	}

	void ResourceLoader::load_manifest(AssetManifest manifest)
	{
		for (const AssetEntry& entry : manifest.entries)
		{
			const std::map<std::string, AssetKind>::const_iterator kind =
				this->kinds_.find(entry.kind);
			if (kind == this->kinds_.end())
			{
				throw std::out_of_range("Asset '" + entry.name + "' in '" +
					manifest.source_path + "' is of kind '" + entry.kind +
					"', which nothing registered.");
			}
			kind->second.load(entry.directory, entry.name, entry.optional);
		}

		// Kept only once the walk has finished, so the loader never holds a
		// manifest it did not load - a restore replaying a half-loaded one would
		// reload assets that were never there. Matching (kind, name) entries
		// replace their prior entry in place; new entries append in load order.
		for (AssetEntry& entry : manifest.entries)
		{
			bool replaced = false;
			for (AssetEntry& existing : this->manifest_.entries)
			{
				if (existing.kind == entry.kind && existing.name == entry.name)
				{
					existing = std::move(entry);
					replaced = true;
					break;
				}
			}
			if (!replaced)
			{
				this->manifest_.entries.push_back(std::move(entry));
			}
		}
	}

	void ResourceLoader::reload_device_resources()
	{
		// The manifest was walked once already, so every kind in it resolves -
		// load_manifest threw if one did not.
		for (const AssetEntry& entry : this->manifest_.entries)
		{
			const AssetKind& kind = this->kinds_.at(entry.kind);
			if (kind.reload_device)
			{
				kind.reload_device(entry.directory, entry.name, entry.optional);
			}
		}
	}

	// The three kinds that only exist on a device are built by the backend's
	// own factory (engine/render/resource_factory.h). What is left here is the
	// half that decides a manifest entry becomes one - which is this module's
	// job and names no graphics type.
	void ResourceLoader::load_texture(const std::string& directory,
		const std::string& name)
	{
		if (this->renderer_ == nullptr || this->render_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load texture '" +
				name + "' without a Renderer and RenderResources.");
		}
		load_texture_asset(*this->renderer_, *this->render_resources_,
			directory, name);
	}

	void ResourceLoader::load_sprite_font(const std::string& directory,
		const std::string& name)
	{
		if (this->renderer_ == nullptr || this->render_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load font '" +
				name + "' without a Renderer and RenderResources.");
		}
		load_font_asset(*this->renderer_, *this->render_resources_,
			directory, name);
	}

	void ResourceLoader::load_truetype_font(const std::string& directory,
		const std::string& name)
	{
		if (this->renderer_ == nullptr || this->render_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load truetype_font '" +
				name + "' without a Renderer and RenderResources.");
		}
		const TrueTypeFontDefinition definition =
			read_truetype_font_definition(directory, name);
		load_truetype_font_asset(*this->renderer_, *this->render_resources_,
			definition.font_path, name, definition.options);
	}

	void ResourceLoader::load_sprite_sheet(const std::string& directory,
		const std::string& name)
	{
		// The sheet's texture is loaded under the sheet's own name: they are one
		// asset with two files, and the manifest names it once.
		this->load_texture(directory, name);
		const TextureHandle texture = this->render_resources_->resolve_texture(name);

		this->render_resources_->add_sprite_sheet(name,
			read_sprite_sheet(join_asset_path(directory, name + ".json").c_str(),
				texture, this->render_resources_->texture_size(texture)));
	}

	void ResourceLoader::load_sound_bank(bool optional,
		const std::string& directory, const std::string& name)
	{
		if (this->audio_device_ == nullptr || this->audio_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load sound_bank '" +
				name + "' without an AudioDevice and AudioResources.");
		}
		// THE DEFINITION IS READ FIRST, AND THE ORDER IS LOAD-BEARING. A backend
		// with no container answers wave_index out of the wave list this parse
		// produces, so the list has to exist before open_wave_bank is called.
		// Malformed definitions fail before any bank-open attempt, including
		// for optional banks. Only open-time std::runtime_error can reach
		// the optional-bank substitution below (T6).
		reject_embedded_nul(directory, "directory");
		reject_embedded_nul(name, "sound bank name");
		const SoundBankDefinition definition =
			read_sound_bank_definition(
				join_asset_path(directory, name + ".json").c_str());

		AudioDevice::WaveBankHandle wave_bank;
		try
		{
			wave_bank = this->audio_device_->open_wave_bank(directory, name,
				definition.waves);
		}
		catch (const std::runtime_error& missing)
		{
			// Only std::runtime_error from open_wave_bank permits the optional
			// substitute: a missing, unreadable or unplayable container. A
			// declared wave missing from a container is std::out_of_range,
			// a logic_error, so that content error must propagate.
			if (!optional)
			{
				throw;
			}

			// SoundBank::silent substitutes for an unavailable optional bank.
			// It resolves every name; playback through those handles does nothing,
			// so the game can continue without content for that bank.
			//
			// It is reported rather than swallowed. T6's rule is that a broken
			// contract stops the game with the reason on screen and never
			// aborts silently; a stated-optional asset is not a broken
			// contract, but a person wondering where the sound went should be
			// able to find out without reading this file.
			report_diagnostic(std::string("no audio: ") + missing.what() +
				". The manifest marks this bank optional, so it plays nothing. "
				"See samples/audio/README.md.\n");

			this->audio_resources_->add_sound_bank(name, SoundBank::silent());
			return;
		}

		this->audio_resources_->add_sound_bank(name,
			build_sound_bank(this->audio_device_, wave_bank, definition));
	}

	void ResourceLoader::load_wave(bool optional,
		const std::string& directory, const std::string& name)
	{
		if (this->audio_device_ == nullptr || this->audio_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load wave '" +
				name + "' without an AudioDevice and AudioResources.");
		}
		const std::string path = join_asset_path(directory, name + ".wav");
		SoundBankDefinition definition;
		definition.source_path = path;
		definition.waves.push_back(name);
		definition.effects.push_back(SoundBankDefinition::Effect{ name, name });
		const auto unavailable = [this, optional, &name](const std::exception& error)
		{
			if (!optional) return false;
			report_diagnostic(std::string("no audio: ") + error.what() +
				". The manifest marks this wave optional, so it plays nothing. "
				"See samples/audio/README.md.\n");
			this->audio_resources_->add_sound_bank(name, SoundBank::silent());
			return true;
		};

		WaveData wave;
		try
		{
			wave = read_wav_file(path);
		}
		catch (const std::out_of_range& missing)
		{
			if (!unavailable(missing)) throw;
			return;
		}
		catch (const std::runtime_error& unread)
		{
			if (!unavailable(unread)) throw;
			return;
		}
		wave.name = name;
		WaveBankData data;
		data.name = name;
		data.waves.push_back(std::move(wave));
		AudioDevice::WaveBankHandle wave_bank;
		try
		{
			wave_bank = this->audio_device_->open_memory_bank(std::move(data));
		}
		catch (const std::runtime_error& unplayable)
		{
			if (!unavailable(unplayable)) throw;
			return;
		}

		this->audio_resources_->add_sound_bank(name,
			build_sound_bank(this->audio_device_, wave_bank, definition));
	}

	void ResourceLoader::load_music(bool optional,
		const std::string& directory, const std::string& name)
	{
		if (this->audio_device_ == nullptr || this->audio_resources_ == nullptr)
		{
			throw std::logic_error("ResourceLoader: cannot load music '" +
				name + "' without an AudioDevice and AudioResources.");
		}
		const std::string path = join_asset_path(directory, name + ".ogg");
		const auto unavailable = [this, optional, &name](const std::exception& error)
		{
			if (!optional)
			{
				return false;
			}
			report_diagnostic(std::string("no audio: ") + error.what() +
				". The manifest marks this music optional, so it plays "
				"nothing. See samples/audio/README.md.\n");
			this->audio_resources_->add_music(name, MusicStream::silent());
			return true;
		};

		AudioDevice::StreamHandle stream;
		try
		{
			stream = this->audio_device_->open_music_stream(path);
		}
		catch (const std::out_of_range& missing)
		{
			if (!unavailable(missing))
			{
				throw;
			}
			return;
		}
		catch (const std::runtime_error& unread)
		{
			if (!unavailable(unread))
			{
				throw;
			}
			return;
		}

		struct StreamGuard
		{
			AudioDevice* device = nullptr;
			AudioDevice::StreamHandle handle{};
			bool active = true;
			~StreamGuard()
			{
				if (this->active)
				{
					this->device->close_music_stream(this->handle);
				}
			}
		};
		StreamGuard guard{ this->audio_device_, stream, true };
		std::unique_ptr<MusicStream> music =
			std::make_unique<MusicStream>(this->audio_device_, stream);
		guard.active = false;
		this->audio_resources_->add_music(name, std::move(music));
	}
}
