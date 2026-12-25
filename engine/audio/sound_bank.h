#pragma once

#include "engine/audio/audio_device.h"
#include "engine/audio/sound_group.h"
#include "engine/core/registry.h"

#include <memory>
#include <string>
#include <vector>

namespace labrador
{
	// A wave bank and the effect instances built over it, both reached by
	// handle.
	//
	// Names resolve once and are never seen again (PHILOSOPHY T7, T8).
	// Looking up names on every play would search a bank's name table on the
	// hot path and risk silent misses; resolving up front ensures a typo
	// throws at load, naming the wave (T6).
	//
	// WHAT IS ON THIS SIDE OF THE SEAM. Everything in this class is engine
	// arithmetic and engine policy: which name means which wave, which handles
	// are valid, and the clamp that folds a volume into [0,1] and a pitch and a
	// pan into [-1,1] and refuses a NaN, which has no place in either range. It
	// calls audio_device.h for what an audio API actually does.
	//
	// Nothing here may name an audio backend type. Exposing a backend library's
	// bank, voice handle or state type above this seam would couple game code
	// to that backend's API.
	//
	// AND THE ORDER INSIDE EACH METHOD IS THE OTHER HALF OF IT. The clamp and
	// the unresolved-handle check happen ABOVE the test for whether this bank
	// has anything behind it, not below. The arithmetic is this module's, so
	// it belongs on this module's side of the wall, and it runs whether or not
	// there is a sound at the end of it - so a silent bank exercises it as
	// fully as an audible one, and a build that cannot open a wave bank can
	// still test it.
	//
	// AUDIO CALLS ARE update()-SIDE. Playback and control verbs mutate the
	// bank and audio device, and draw() is entered concurrently on the same
	// object under the view fan-out - so nothing here is called from a draw().
	class SoundBank
	{
	public:
		// A wave in the bank. There is no type for one - a wave is an index
		// into whatever container the backend opened - so this tag exists only
		// to give the handle something to be about, and is deliberately never
		// defined.
		struct Wave;
		using WaveHandle = Handle<Wave>;

		// The engine's record of one named effect instance: which voice the
		// device built for it, which sound group it is in, and the last level
		// a caller asked for, after clamping and before the group's volume is
		// multiplied in - kept so a group volume change can push the product.
		//
		// It is a struct rather than the voice handle on its own so that the
		// effect table can be a Registry like every other table in this engine
		// - one lookup contract, one throw naming what was missing, and the
		// same bargain audio_resources.h claims for banks (core/registry.h).
		struct SoundEffect
		{
			AudioDevice::VoiceHandle voice;
			SoundGroupHandle group{};
			float volume = 1.0f;
		};
		using EffectHandle = Registry<SoundEffect>::handle;

		// Built by build_sound_bank (engine/assets/) from an already-parsed
		// definition and an already-opened bank: this class plays what it was
		// handed, it does not read files.
		//
		// `device` is borrowed and must outlive the bank. It is the same
		// bargain RenderResources makes with the renderer, and the shell
		// declares them in the order that keeps it (application.h).
		// Throws std::invalid_argument if `device` is null and
		// std::out_of_range if `wave_bank` is invalid.
		SoundBank(const AudioDevice* device,
			AudioDevice::WaveBankHandle wave_bank,
			Registry<SoundEffect> effects);
		~SoundBank() noexcept;

		SoundBank(const SoundBank&) = delete;
		SoundBank& operator=(const SoundBank&) = delete;
		SoundBank(SoundBank&&) = delete;
		SoundBank& operator=(SoundBank&&) = delete;

		// A bank with nothing in it, for content that is not there.
		//
		// IT IS NOT THE HEADLESS IMPLEMENTATION OF THE SEAM. That is
		// engine/audio/null/, chosen at build time, and it records what it was
		// asked to play. This is the answer to a different question - a wave
		// bank that is not on disk at run time. A bank built from source audio
		// that cannot be distributed is not in a fresh clone, so the manifest
		// marks it optional, and this is what the loader puts in its place:
		// every resolve succeeds, every play does nothing, and a game that is
		// otherwise correct runs in silence rather than throwing at startup on
		// a file it was never going to have.
		//
		// WHAT IT COSTS, SAID OUT LOUD. Resolving is this class's whole T6
		// guarantee - a misspelt wave name throws at load rather than going
		// quiet at the moment it should have been heard. A bank with no content
		// cannot keep that promise, because it has no name table to check
		// against. So the trade is: with the bank present, a typo is a startup
		// failure; with it absent, it is nothing, because everything is. That
		// is why this is a named constructor a loader has to ask for and not a
		// state the class can fall into.
		//
		// AND IT STILL REFUSES A BAD HANDLE. The check for the handle sits above
		// the check for content, not below it: a name always resolves, and a
		// handle that was never resolved is refused by every bank. The other
		// order makes the one mistake this class exists to catch loudly depend on
		// whether the build has audio in it.
		static std::unique_ptr<SoundBank> silent();

		// Whether this bank has content behind it. False only for silent().
		//
		// IT IS NOT A QUESTION ABOUT THE BUILD, and the two are easily confused.
		// Under the null audio backend every bank here is audible and none of
		// them makes a noise: whether a device puts a wave through a speaker is
		// chosen in CMake and is not a property of a bank.
		// What this answers is narrower and is the only thing a caller can
		// usefully do with it - was there a wave bank to open, or is this the
		// substitute a missing one produced.
		bool audible() const;

		// Load-time. Each throws std::out_of_range naming what was asked for if
		// this bank does not have it, so a bad name fails where it is written
		// rather than going quiet at the moment it should have been heard.
		//
		// The two are different types on purpose. A wave index and an effect
		// index are both an int and index different tables, and playing wave 3
		// when effect 3 was meant is the kind of mistake that sounds almost
		// right.
		WaveHandle resolve_wave(const std::string& wave_name) const;
		EffectHandle resolve_effect(const std::string& effect_name) const;

		// Load-time. Puts a wave or an effect in a sound group of the
		// AudioResources this bank was added to, and from then on every level
		// sent to the device for it is multiplied by that group's volume
		// (audio_resources.h). Assigning again moves it; clear_wave_group() /
		// clear_effect_group() remove it. Setting or clearing an effect's
		// group immediately pushes the updated volume if playing or paused
		// (matching MusicStream::set_group).
		// If storing an effect's first group assignment throws, its previous
		// group is unchanged and the call can be retried.
		//
		// Each throws std::out_of_range through an unresolved wave, effect or
		// group handle, std::logic_error if this bank was never added to an
		// AudioResources - it has no groups to put anything in - and checks
		// all of that above the check for content. A bank with no content
		// validates and discards: it has no record to keep an assignment on.
		void set_wave_group(WaveHandle wave, SoundGroupHandle group);
		void set_effect_group(EffectHandle effect, SoundGroupHandle group);
		void clear_wave_group(WaveHandle wave);
		void clear_effect_group(EffectHandle effect);

		// Fire-and-forget: a new voice each time, with no handle on it
		// afterwards. This is the one for a jump, a hit, a menu click. It
		// launches at `volume` times its group's volume, and keeps that level
		// while it plays: a group volume change reaches the next one.
		// In a browser, a call before the page's first activating key press,
		// click or touch is dropped and never replayed. Escape alone does not
		// count as that gesture. On every platform, a call while the game is
		// suspended (minimised) is dropped the same way.
		//
		// Every level this class takes, here and on the effect verbs below,
		// is folded into its range, an infinity included, and a NaN throws
		// std::invalid_argument naming the call and the level. Both happen
		// above every other check, in every bank.
		void play_wave(WaveHandle wave, float volume = 1.0f,
			float pitch = 0.0f, float pan = 0.0f);

		// An effect instance is a voice that persists, so it can be looped,
		// stopped, and adjusted while it plays - music, a weapon's firing loop.
		// Each throws std::out_of_range through an unresolved handle.
		// In a browser, an instance started with play_effect before audio is
		// unlocked reports playing through effect_state but waits to start,
		// including when loop is true. Pausing it or calling
		// stop_effect(effect, true) cancels that pending start.
		//
		// play_effect and set_effect_volume send `volume` times the effect's
		// group volume, and keep `volume` in the effect's record so later
		// group-volume changes push the updated product.
		void play_effect(EffectHandle effect, bool loop = false,
			float volume = 1.0f, float pitch = 0.0f, float pan = 0.0f);
		void stop_effect(EffectHandle effect, bool immediate = false);
		void pause_effect(EffectHandle effect);
		void resume_effect(EffectHandle effect);
		void set_effect_volume(EffectHandle effect, float volume);
		void set_effect_pitch(EffectHandle effect, float pitch);
		void set_effect_pan(EffectHandle effect, float pan);
		SoundState effect_state(EffectHandle effect) const;
		bool is_effect_looping(EffectHandle effect) const;

	private:
		friend class AudioResources;
		struct SilentTag {};
		explicit SoundBank(SilentTag) noexcept;

		// Borrowed, and null for a silent bank - which is what audible() reads.
		const AudioDevice* device_ = nullptr;

		AudioDevice::WaveBankHandle wave_bank_;
		Registry<SoundEffect> effects_{ "SoundEffect" };

		// Each group's volume by handle index, lent by the AudioResources this
		// bank was added to, which owns both and destroys its banks before
		// the volumes. Null for a bank no AudioResources holds.
		const std::vector<float>* group_volumes_ = nullptr;

		// A wave's group by wave index, grown by set_wave_group as far as the
		// highest wave assigned. A wave past its end is in no group.
		std::vector<SoundGroupHandle> wave_groups_;

		// The effects given a group, in handle order: what a group volume
		// change walks, because the effect registry cannot be iterated.
		std::vector<EffectHandle> grouped_effects_;

		// Throws std::logic_error with no group table, std::out_of_range for
		// a handle it has no entry for.
		void check_group(SoundGroupHandle group) const;

		// The volume of a group an assignment stored, and 1 for no group.
		float group_volume(SoundGroupHandle group) const;

		// AudioResources' half of set_group_volume: pushes the new product to
		// every playing or paused effect in `group`.
		void apply_group_volume(SoundGroupHandle group) const;

		// The voice behind a named effect, and the engine half of every call
		// that takes one.
		//
		// It refuses an unresolved handle before it asks whether there is
		// anything to play, so that refusal is the same in every build; and it
		// answers with an unresolved voice for a silent bank, because a bank
		// that resolved every name must not then reject the handle it issued.
		AudioDevice::VoiceHandle voice(EffectHandle effect) const;

		// Folds `value` into [minimum, maximum], and throws
		// std::invalid_argument naming `call` and `level` for a NaN, which
		// clamp() would return unchanged. AudioResources' group volume goes
		// through it too.
		static float clamp_level(float value, float minimum, float maximum,
			const char* call, const char* level);
		static void clamp_levels(const char* call, float& volume, float& pitch,
			float& pan);
	};
}
