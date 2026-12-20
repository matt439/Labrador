#include "engine/audio/music_stream.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace labrador
{
	namespace
	{
		float clamp_volume(float volume, const char* caller)
		{
			if (std::isnan(volume))
			{
				throw std::invalid_argument(
					std::string(caller) + ": volume must not be NaN.");
			}
			return std::clamp(volume, 0.0f, 1.0f);
		}
	}
	MusicStream::MusicStream(const AudioDevice* device,
		AudioDevice::StreamHandle stream) :
		device_(device),
		stream_(stream)
	{
		if (device == nullptr)
		{
			throw std::invalid_argument(
				"MusicStream requires a non-null AudioDevice.");
		}
		if (!stream.valid())
		{
			throw std::out_of_range(
				"MusicStream requires a valid StreamHandle.");
		}
	}

	MusicStream::MusicStream(SilentTag) noexcept
	{
	}

	MusicStream::~MusicStream() noexcept
	{
		if (this->audible())
		{
			try
			{
				this->device_->close_music_stream(this->stream_);
			}
			catch (...)
			{
			}
		}
	}

	std::unique_ptr<MusicStream> MusicStream::silent()
	{
		return std::unique_ptr<MusicStream>(new MusicStream(SilentTag{}));
	}

	bool MusicStream::audible() const
	{
		return this->device_ != nullptr && this->stream_.valid();
	}

	float MusicStream::effective_volume() const
	{
		if (!this->group_.valid() || this->group_volumes_ == nullptr)
		{
			return this->volume_;
		}
		return this->volume_ *
			(*this->group_volumes_)[static_cast<size_t>(this->group_.index())];
	}

	void MusicStream::check_group(SoundGroupHandle group) const
	{
		if (!group.valid())
		{
			return;
		}
		if (this->group_volumes_ == nullptr)
		{
			throw std::logic_error(
				"MusicStream::set_group requires the stream to be owned by "
				"AudioResources.");
		}
		const size_t index = static_cast<size_t>(group.index());
		if (index >= this->group_volumes_->size())
		{
			throw std::out_of_range(
				"MusicStream::set_group received an unknown sound group.");
		}
	}

	void MusicStream::apply_group_volume(SoundGroupHandle group)
	{
		if (!this->audible() || this->group_ != group)
		{
			return;
		}
		const SoundState current = this->device_->stream_state(this->stream_);
		if (current == SoundState::playing || current == SoundState::paused)
		{
			this->device_->set_stream_volume(this->stream_,
				this->effective_volume());
		}
	}

	void MusicStream::play(bool loop, float volume)
	{
		volume = clamp_volume(volume, "MusicStream::play");
		this->volume_ = volume;
		if (!this->audible())
		{
			return;
		}
		this->device_->play_stream(this->stream_, loop,
			this->effective_volume());
	}

	void MusicStream::stop()
	{
		if (!this->audible())
		{
			return;
		}
		this->device_->stop_stream(this->stream_);
	}

	void MusicStream::pause()
	{
		if (!this->audible())
		{
			return;
		}
		this->device_->pause_stream(this->stream_);
	}

	void MusicStream::resume()
	{
		if (!this->audible())
		{
			return;
		}
		this->device_->resume_stream(this->stream_);
	}

	void MusicStream::set_volume(float volume)
	{
		volume = clamp_volume(volume, "MusicStream::set_volume");
		this->volume_ = volume;
		if (!this->audible())
		{
			return;
		}
		this->device_->set_stream_volume(this->stream_,
			this->effective_volume());
	}

	SoundState MusicStream::state() const
	{
		if (!this->audible())
		{
			return SoundState::stopped;
		}
		return this->device_->stream_state(this->stream_);
	}

	bool MusicStream::is_looping() const
	{
		if (!this->audible())
		{
			return false;
		}
		return this->device_->is_stream_looping(this->stream_);
	}

	void MusicStream::set_group(SoundGroupHandle group)
	{
		this->check_group(group);
		this->group_ = group;
		if (!this->audible())
		{
			return;
		}
		const SoundState current = this->device_->stream_state(this->stream_);
		if (current == SoundState::playing || current == SoundState::paused)
		{
			this->device_->set_stream_volume(this->stream_,
				this->effective_volume());
		}
	}
}
