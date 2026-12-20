#pragma once

#include "engine/audio/audio_device.h"
#include "engine/audio/sound_group.h"

#include <memory>
#include <vector>

namespace labrador
{
	class AudioResources;

	// A game-facing streamed Ogg Vorbis music track backed by AudioDevice.
	//
	// Unlike SoundBank (which holds short PCM waves decoded into RAM at load),
	// a MusicStream decodes incrementally as AudioDevice::update() runs each
	// frame. Levels are validated and clamped in [0, 1] (NaN throws
	// std::invalid_argument), and assigning a SoundGroupHandle multiplies the
	// stream's volume by that group's volume automatically.
	class MusicStream
	{
	public:
		// `device` is borrowed and must outlive this MusicStream (and any
		// AudioResources table holding it). Throws std::invalid_argument if
		// `device` is null and std::out_of_range if `stream` is invalid.
		MusicStream(const AudioDevice* device,
			AudioDevice::StreamHandle stream);
		~MusicStream() noexcept;

		MusicStream(const MusicStream&) = delete;
		MusicStream& operator=(const MusicStream&) = delete;
		MusicStream(MusicStream&&) = delete;
		MusicStream& operator=(MusicStream&&) = delete;

		// A no-op stream substituted for an optional manifest "music" entry
		// whose .ogg file was unavailable. Every call validates levels and
		// group handles, then plays nothing.
		static std::unique_ptr<MusicStream> silent();

		bool audible() const;

		void play(bool loop = true, float volume = 1.0f);
		void stop();
		void pause();
		void resume();
		void set_volume(float volume);

		SoundState state() const;
		bool is_looping() const;

		// Assigns this stream to a sound group owned by the AudioResources
		// table that owns this stream (or an unresolved handle to clear the
		// group). Immediately updates the live volume if playing or paused.
		void set_group(SoundGroupHandle group);

	private:
		friend class AudioResources;
		struct SilentTag {};
		explicit MusicStream(SilentTag) noexcept;

		float effective_volume() const;
		void check_group(SoundGroupHandle group) const;
		void apply_group_volume(SoundGroupHandle group);

		const AudioDevice* device_ = nullptr;
		AudioDevice::StreamHandle stream_;
		float volume_ = 1.0f;
		SoundGroupHandle group_;
		const std::vector<float>* group_volumes_ = nullptr;
	};
}
