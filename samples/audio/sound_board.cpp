#include "samples/audio/sound_board.h"

#include "engine/math/scalar.h"

#include <stdexcept>

namespace audio
{
	labrador::AssetManifest audio_entries(const labrador::AssetManifest& manifest)
	{
		labrador::AssetManifest audio_manifest;
		audio_manifest.source_path = manifest.source_path;
		for (const labrador::AssetEntry& entry : manifest.entries)
		{
			if (entry.kind == "sound_bank" || entry.kind == "wave" ||
				entry.kind == "music")
			{
				audio_manifest.entries.push_back(entry);
			}
		}
		return audio_manifest;
	}

	SoundBoard::SoundBoard(labrador::SoundBank* bank) : bank_(bank)
	{
		if (this->bank_ == nullptr || !this->bank_->audible())
		{
			throw std::runtime_error("The sample requires the tones wave bank");
		}
		this->ping_ = this->bank_->resolve_wave("ping");
		this->chime_ = this->bank_->resolve_wave("chime");
		this->drone_ = this->bank_->resolve_effect("drone_loop");
	}

	SoundBoard::~SoundBoard()
	{
		try
		{
			this->stop_loop();
		}
		catch (...)
		{
		}
	}

	void SoundBoard::play_ping()
	{
		this->bank_->play_wave(this->ping_, this->volume_, this->pitch_, this->pan_);
	}

	void SoundBoard::play_chime()
	{
		this->bank_->play_wave(this->chime_, this->volume_, this->pitch_, this->pan_);
	}

	void SoundBoard::start_loop()
	{
		this->bank_->play_effect(this->drone_, true,
			this->volume_, this->pitch_, this->pan_);
	}

	void SoundBoard::toggle_pause()
	{
		if (this->loop_state() == labrador::SoundState::playing)
		{
			this->bank_->pause_effect(this->drone_);
		}
		else if (this->loop_state() == labrador::SoundState::paused)
		{
			this->bank_->resume_effect(this->drone_);
		}
	}

	void SoundBoard::stop_loop()
	{
		this->bank_->stop_effect(this->drone_, true);
	}

	void SoundBoard::set_volume(float volume)
	{
		const float clamped = labrador::clamp(volume, 0.0f, 1.0f);
		this->bank_->set_effect_volume(this->drone_, clamped);
		this->volume_ = clamped;
	}

	void SoundBoard::set_pan(float pan)
	{
		const float clamped = labrador::clamp(pan, -1.0f, 1.0f);
		this->bank_->set_effect_pan(this->drone_, clamped);
		this->pan_ = clamped;
	}

	void SoundBoard::set_pitch(float pitch)
	{
		const float clamped = labrador::clamp(pitch, -1.0f, 1.0f);
		this->bank_->set_effect_pitch(this->drone_, clamped);
		this->pitch_ = clamped;
	}

	float SoundBoard::volume() const { return this->volume_; }
	float SoundBoard::pan() const { return this->pan_; }
	float SoundBoard::pitch() const { return this->pitch_; }

	labrador::SoundState SoundBoard::loop_state() const
	{
		return this->bank_->effect_state(this->drone_);
	}

	bool SoundBoard::is_looping() const
	{
		return this->bank_->is_effect_looping(this->drone_);
	}
}
