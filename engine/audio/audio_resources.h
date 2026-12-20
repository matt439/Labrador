#pragma once

#include "engine/audio/music_stream.h"
#include "engine/audio/sound_bank.h"
#include "engine/audio/sound_group.h"
#include "engine/core/registry.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace labrador
{
	// The sound banks and music streams, cached by name, and the sound groups
	// whose volumes they mix in. The audio counterpart to RenderResources, and
	// separate from
	// it because the module table (ARCHITECTURE.md) has render and audio
	// depending on core and math alone - neither knows the other exists, so
	// nothing that only draws has to compile the audio stack to do it.
	class AudioResources
	{
	public:
		using SoundBankHandle = Handle<SoundBank>;
		using MusicHandle = Handle<MusicStream>;
		using SoundGroupHandle = labrador::SoundGroupHandle;

		// A single-wave asset resolved to its bank pointer and wave handle.
		// Returned by resolve_wave() for manifest "wave" entries where the
		// bank and its sole wave share the asset name.
		struct ResolvedWave
		{
			SoundBank* bank = nullptr;
			SoundBank::WaveHandle wave;
		};

		AudioResources() = default;

		// Load-time. Throws std::out_of_range naming the bank if nothing loaded
		// it. Same bargain as RenderResources: resolve a name once, keep the
		// handle, and never search by name again.
		SoundBankHandle resolve_sound_bank(const std::string& sound_bank_name) const;

		// Load-time helper for manifest "wave" assets (where bank name and wave
		// name are both `wave_name`). Throws std::out_of_range if either the
		// bank or the wave is missing.
		ResolvedWave resolve_wave(const std::string& wave_name) const;

		// Const and non-mutating, like every other registry getter: throws
		// std::out_of_range naming the bank if it is absent or released.
		// The returned pointer is borrowed until this table is destroyed or
		// add_sound_bank replaces or empties that name's slot. Keep a handle,
		// not this pointer, across such a change and read the slot again.
		SoundBank* sound_bank(SoundBankHandle sound_bank) const;
		SoundBank* sound_bank(const std::string& sound_bank_name) const;

		// Takes ownership. Re-adding a name destroys its previous bank and
		// refills the same slot; a null bank empties it. Existing handles keep
		// naming that slot, and sound_bank throws while it is empty. Pointers
		// returned before replacement or emptying must no longer be used.
		// If adding a new name throws, it remains absent and can be retried;
		// previously registered banks and their pointers/handles are unchanged.
		//
		// Also lends the bank this object's group volumes, which is what lets
		// its set_wave_group and set_effect_group accept a group. The bank and
		// the volumes are both owned here, and the banks are destroyed first,
		// so no bank outlives the volumes it was lent.
		//
		// Banks are not device resources, so a device loss leaves them alone.
		// A bank holds only handles: the voices and the wave bank behind them
		// belong to the AudioDevice, which frees them when it is destroyed.
		// Replacing or emptying a name therefore neither stops nor frees the
		// previous bank's voices, and a looping effect it was playing keeps
		// sounding with no handle left to stop it until the device is
		// destroyed or, on SDL3, reset after output recovery. Stop a bank's
		// effects before replacing it.
		void add_sound_bank(const std::string& sound_bank_name,
			std::unique_ptr<SoundBank> sound_bank);

		// Releases a single sound bank slot while keeping its name mapping.
		// Throws std::out_of_range for an unresolved handle. Stop any active
		// effects on the bank before releasing it.
		void release_sound_bank(SoundBankHandle sound_bank);

		// Streamed Ogg Vorbis music tracks, managed by name like sound banks.
		//
		// resolve_music throws std::out_of_range naming the track if absent.
		// music() is const and non-mutating: it throws std::out_of_range if
		// absent or released, and the returned pointer is borrowed until this
		// table is destroyed or add_music replaces/empties that name's slot.
		// Keep a handle rather than a raw pointer across replacement/release.
		//
		// add_music takes ownership (a null pointer empties the slot).
		// Replacing or releasing a track destroys its previous MusicStream,
		// whose destructor stops playback and closes the underlying
		// AudioDevice stream handle and decoder file. If adding a new name
		// throws, that name remains absent and previously registered tracks
		// and handles are unchanged. release_music throws std::out_of_range
		// for an unresolved handle.
		MusicHandle resolve_music(const std::string& music_name) const;
		MusicStream* music(MusicHandle music) const;
		MusicStream* music(const std::string& music_name) const;
		void add_music(const std::string& music_name,
			std::unique_ptr<MusicStream> music);
		void release_music(MusicHandle music);

		// SOUND GROUPS. A group is a volume a game sets once for many sounds -
		// the music slider and the effects slider of a settings screen. A bank
		// is told at load which of its waves and effects belong to which group
		// (SoundBank::set_wave_group, set_effect_group), and from then on every
		// level it sends to the device is the level the caller asked for times
		// its group's volume. A sound in no group is at full group volume, so a
		// game that never adds a group hears exactly what it asked for.
		//
		// What a group is for, which sounds are in it and what its volume is
		// are the game's; so are fades, ducking and authored levels, which a
		// game builds from these calls and set_effect_volume (T1). A group
		// spans banks, which is why it lives here rather than in one of them.

		// Load-time. Starts at volume 1. Throws std::invalid_argument naming the
		// group if one of that name was already added. If storing a new group
		// throws, its name remains absent and can be retried; existing groups
		// and their volumes are unchanged.
		SoundGroupHandle add_sound_group(const std::string& group_name);

		// Load-time. Throws std::out_of_range naming the group if none of that
		// name was added.
		SoundGroupHandle resolve_sound_group(const std::string& group_name) const;

		// Clamped to [0,1]. Throws std::invalid_argument for a NaN volume,
		// before the handle is checked, and std::out_of_range through an
		// unresolved handle.
		//
		// A one-shot already playing keeps the level it was launched with, and
		// one launched after this call takes the new level. Retained effects
		// and music streams in the group, across every bank and track this
		// holds, take it now if playing or paused - a paused one plays at it
		// when resumed - and a stopped one takes it at its next play call.
		// Each of those pushes is one call to the device, made here and never
		// per frame.
		void set_group_volume(SoundGroupHandle group, float volume);

		// Throws std::out_of_range through an unresolved handle.
		float group_volume(SoundGroupHandle group) const;

	private:
		// One volume per group, by handle index. Lent to every bank and music
		// stream added here (they read it, never write it), and on the heap
		// so that the address they hold does not move when this object does.
		// Declared before sound_banks_ and music_streams_, and the order is
		// load-bearing: members are destroyed in reverse, so every bank and
		// music stream is destroyed before the volumes it was lent.
		std::unique_ptr<std::vector<float>> group_volumes_ =
			std::make_unique<std::vector<float>>();

		Registry<SoundBank> sound_banks_{ "SoundBank" };
		Registry<MusicStream> music_streams_{ "MusicStream" };

		// Every bank's name, in the order it was first added, so a group's
		// volume can reach every bank: Registry has no iteration. A name rather
		// than a pointer, because re-adding a name replaces the bank behind it.
		std::vector<std::string> bank_order_;
		std::vector<std::string> music_order_;

		std::map<std::string, int> group_indices_;
	};
}
