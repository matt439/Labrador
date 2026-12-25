#pragma once

#include "engine/assets/asset_manifest.h"

#include <functional>
#include <map>
#include <string>

namespace labrador
{
	class AudioDevice;
	class AudioResources;
	class RenderResources;
	class Renderer;

	// Turns a manifest into loaded resources, and does it again when the GPU
	// throws the first set away.
	//
	// Its built-in kinds load textures, fonts, TrueType fonts, sprite sheets,
	// XWB sound banks, single-WAV banks and Ogg Vorbis music streams. The
	// manifest chooses which ones a game has (T7).
	// A game registers another kind rather than teaching the engine that
	// game's vocabulary (T1).
	class ResourceLoader
	{
	public:
		// Builds one asset from a manifest entry. A kind owns its own file naming,
		// extension included, which is why this is handed the directory and the
		// name rather than a finished path.
		// `optional` is the manifest's own word for "the game still runs
		// without this" (asset_manifest.h). A kind that has no substitute to
		// offer ignores it and throws; the audio kinds offer a silent bank.
		using LoadAsset = std::function<void(const std::string& directory,
			const std::string& name, bool optional)>;

		// A kind of asset, and what a device loss does to it. `reload_device` runs
		// in place of `load` on a device restore; leave it empty for a kind the GPU
		// does not hold - a sound bank, a level definition - and the restore skips
		// it, which is what keeps borrowed pointers into those alive.
		//
		// It is a second function rather than a flag because rebuilding is not
		// always re-loading: a sprite sheet's device half is its texture, and
		// the frame and strip tables that every handle indexes into are not
		// rebuilt at all.
		//
		// THE CRITERION IS WHAT THE GPU HOLDS, NEVER WHETHER THIS BUILD'S
		// BACKEND CAN LOSE A DEVICE. Two configurations never call
		// reload_device at all - the null backend has nothing to lose, and
		// desktop gl (WGL on Windows via wgl_context.cpp, or SDL3 GL via
		// sdl_context.cpp) does not lose its context - so a game written and
		// run against either can leave every one of these empty and watch
		// nothing go wrong. The same gl/ in a browser does call it, once the
		// browser hands back a WebGL2 context it took away. It is the same
		// source that Direct3D 11 and Vulkan builds compile:
		// LABRADOR_RENDER_BACKEND picks the backend at configure time (T5), so
		// what varies is which build ever runs this function, not which source
		// has to write it. engine/render/SEAM.md#8 carries the argument, and
		// tests/assets/resource_loader_tests.cpp pins what a restore does with
		// what is written here.
		struct AssetKind
		{
			LoadAsset load;
			LoadAsset reload_device;
		};

		// The stores to fill are handed in - the loader fills stores, it does not
		// own them.
		//
		// The renderer rather than a device, and this file names no graphics type
		// as a result: the GPU-backed kinds go through
		// engine/render/resource_factory.h, which reads the device off the
		// renderer at the moment it builds. A device restore hands back a
		// different device, and a loader that held one would have to be
		// re-seated from on_device_restored; read at build time, there is
		// nothing for a caller to re-seat.
		// The audio device rather than a library's engine object, and for the
		// same reason: this file names no audio API, so a client that loads an
		// asset does not compile one. Which audio API is behind
		// engine/audio/audio_device.h is chosen in CMake and named nowhere
		// above it.
		ResourceLoader(RenderResources* render_resources,
			const Renderer* renderer, AudioResources* audio_resources,
			AudioDevice* audio_device);

		// The built-in kinds hold `this`, so a copy would quietly load into the
		// original's stores.
		ResourceLoader(const ResourceLoader&) = delete;
		ResourceLoader& operator=(const ResourceLoader&) = delete;

		// Teaches the loader a kind of asset a manifest may name. The engine
		// registers "texture", "font", "truetype_font", "sprite_sheet",
		// "sound_bank", "wave" and "music" at construction; anything else is
		// the game's to register, before it loads a manifest that names one.
		// Registering a kind twice replaces it.
		void register_kind(const std::string& kind, AssetKind asset_kind);

		// Loads every asset the manifest names, in the order it names them, and
		// accumulates the entries so that a device restore replays every
		// successfully loaded manifest. An entry whose (kind, name) matches an
		// earlier entry replaces that entry in place; new entries append in load
		// order. Failed manifests are not recorded.
		//
		// Throws std::out_of_range naming the kind, the asset and the manifest file
		// if an entry names a kind nobody registered - which is a content bug, and
		// this is the line that should report it (T6). Whatever loaded before the
		// bad entry stays loaded; the manifest is not kept.
		// An unavailable optional sound bank, WAV or music stream reports
		// through diagnostic.h and substitutes SoundBank::silent() (or
		// MusicStream::silent() for music); required audio errors still throw.
		// A "wave" asset reads directory/name.wav into a one-wave bank; the
		// bank, wave and persistent effect all use the manifest's name. A
		// "music" asset opens directory/name.ogg as a streamed music track.
		// Their missing, malformed, unsupported or unplayable optional
		// containers may use the silent substitute; allocation failures and
		// logic errors propagate.
		void load_manifest(AssetManifest manifest);

		// Rebuilds what lives on the GPU after a device loss, by walking the same
		// manifest again. Replaying the same names is the load-bearing part:
		// drawables hold handles to registry slots and a slot belongs to a name, so
		// a rebuild producing the same *count* under different names would leave
		// every handle reading the wrong resource. Walking the manifest makes that
		// true by construction, where a second list kept in step by hand only makes
		// it true today.
		//
		// Kinds with no `reload_device` are skipped: they are not device resources,
		// and callers hold borrowed SoundBank* and level-definition pointers into
		// them that a reload would invalidate.
		// Sprite-sheet definitions are retained, not reparsed or revalidated.
		// A replacement atlas must still contain every retained frame and strip.
		void reload_device_resources();

	private:
		RenderResources* render_resources_ = nullptr;
		const Renderer* renderer_ = nullptr;
		AudioResources* audio_resources_ = nullptr;
		AudioDevice* audio_device_ = nullptr;

		std::map<std::string, AssetKind> kinds_;

		// What was loaded, kept for the replay above. Empty until load_manifest,
		// so a device restore before the first load rebuilds nothing.
		AssetManifest manifest_;

		void register_builtin_kinds();

		void load_texture(const std::string& directory,
			const std::string& name);
		void load_sprite_font(const std::string& directory,
			const std::string& name);
		void load_truetype_font(const std::string& directory,
			const std::string& name);
		void load_sprite_sheet(const std::string& directory,
			const std::string& name);
		void load_sound_bank(bool optional, const std::string& directory,
			const std::string& name);
		void load_wave(bool optional, const std::string& directory,
			const std::string& name);
		void load_music(bool optional, const std::string& directory,
			const std::string& name);
	};
}
