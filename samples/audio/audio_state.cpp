#include "samples/audio/audio_state.h"

#include "engine/input/keyboard.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"

#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace labrador;

namespace audio
{
	AudioState::AudioState(Application* app) : app_(app) {}

	AudioState::~AudioState()
	{
		try
		{
			if (this->music_ != nullptr)
			{
				this->music_->stop();
			}
		}
		catch (...)
		{
		}
	}

	void AudioState::init()
	{
		SoundBank* bank = this->app_->audio_resources()->sound_bank("tones");
		this->board_ = std::make_unique<SoundBoard>(bank);
		this->wav_bank_ = this->app_->audio_resources()->sound_bank("ping_wav");
		if (!this->wav_bank_->audible())
		{
			throw std::runtime_error("The sample requires the ping_wav WAV asset");
		}
		this->wav_ping_ = this->wav_bank_->resolve_wave("ping_wav");
		this->music_ = this->app_->audio_resources()->music("loop");
		if (!this->music_->audible())
		{
			throw std::runtime_error("The sample requires the loop Ogg music asset");
		}
		this->music_group_ = this->app_->audio_resources()->add_sound_group("music");
		this->music_->set_group(this->music_group_);
		RenderResources* resources = this->app_->render_resources();
		const std::string font = "jetbrains_mono_bold_16";
		this->scene_.add(std::make_unique<Label>(L"AUDIO / XWB, WAV AND STREAMED OGG MUSIC",
			font, Vector2F(48.0f, 52.0f), resources, Colour::white, 1.8f));
		this->scene_.add(std::make_unique<Label>(
			L"1  Ping       2  Chime       3  Start drone loop\n\n"
			L"A  WAV ping (no bank authoring tool)\n\n"
			L"Space  Pause / resume drone  S  Stop drone\n\n"
			L"M  Start / stop Ogg music    P  Pause / resume music\n\n"
			L"G  Toggle music group mute\n\n"
			L"Up / Down  Volume          Left / Right  Stereo pan\n\n"
			L"Q / E  Pitch               Escape  Quit",
			font, Vector2F(48.0f, 128.0f), resources));
		this->status_ = this->scene_.add(std::make_unique<Label>(L"",
			font, Vector2F(48.0f, 456.0f), resources));
#if defined(LABRADOR_AUDIO_SAMPLE_NULL)
		const std::wstring backend =
			L"Null audio: calls are recorded. Use x64-debug to hear these tones.";
#elif defined(LABRADOR_AUDIO_SAMPLE_WEBAUDIO)
		const std::wstring backend =
			L"Web Audio: silent until the page's first key, click or touch.";
#else
		const std::wstring backend =
			L"SDL3 audio: original PCM tones and Ogg chord. Headphones reveal pan.";
#endif
		this->scene_.add(std::make_unique<Label>(backend,
			font, Vector2F(48.0f, 576.0f), resources));
		this->scene_.add(std::make_unique<Label>(
			L"One-shots overlap. The drone and Ogg music are persistent voices.\n"
			L"Adjustments change the drone, music volume and the next one-shot.",
			font, Vector2F(48.0f, 620.0f), resources));
		this->scene_.end_tick();
		this->refresh_view();
		this->refresh_status();
	}

	void AudioState::update(float dt)
	{
		const Keyboard& keyboard = *this->app_->keyboard();
		if (keyboard.pressed(Key::escape)) { this->app_->quit(); return; }
		if (keyboard.pressed(Key::digit_1)) { this->board_->play_ping(); }
		if (keyboard.pressed(Key::digit_2)) { this->board_->play_chime(); }
		if (keyboard.pressed(Key::digit_3)) { this->board_->start_loop(); }
		if (keyboard.pressed(Key::a))
		{
			this->wav_bank_->play_wave(this->wav_ping_, this->board_->volume(),
				this->board_->pitch(), this->board_->pan());
		}
		if (keyboard.pressed(Key::space)) { this->board_->toggle_pause(); }
		if (keyboard.pressed(Key::s)) { this->board_->stop_loop(); }
		if (keyboard.pressed(Key::m))
		{
			if (this->music_->state() == SoundState::stopped)
			{
				this->music_->play(true, this->board_->volume());
			}
			else
			{
				this->music_->stop();
			}
		}
		if (keyboard.pressed(Key::p))
		{
			if (this->music_->state() == SoundState::playing)
			{
				this->music_->pause();
			}
			else if (this->music_->state() == SoundState::paused)
			{
				this->music_->resume();
			}
		}
		if (keyboard.pressed(Key::g))
		{
			this->music_muted_ = !this->music_muted_;
			this->app_->audio_resources()->set_group_volume(
				this->music_group_, this->music_muted_ ? 0.0f : 1.0f);
		}

		const float volume_direction = static_cast<float>(keyboard.held(Key::up)) -
			static_cast<float>(keyboard.held(Key::down));
		const float pan_direction = static_cast<float>(keyboard.held(Key::right)) -
			static_cast<float>(keyboard.held(Key::left));
		const float pitch_direction = static_cast<float>(keyboard.held(Key::e)) -
			static_cast<float>(keyboard.held(Key::q));
		if (volume_direction != 0.0f)
		{
			this->board_->set_volume(this->board_->volume() + volume_direction * dt);
			this->music_->set_volume(this->board_->volume());
		}
		if (pan_direction != 0.0f)
		{
			this->board_->set_pan(this->board_->pan() + pan_direction * dt);
		}
		if (pitch_direction != 0.0f)
		{
			this->board_->set_pitch(this->board_->pitch() + pitch_direction * dt);
		}
		this->refresh_status();
		this->scene_.update(dt);
		this->scene_.end_tick();
		this->refresh_view();
	}

	void AudioState::refresh_view()
	{
		const Viewport viewport(RectangleF(Vector2F::zero,
			this->app_->resolution_manager()->resolution_vec()));
		this->scene_.clear_views();
		this->scene_.add_view(viewport,
			Camera::frame(RectangleF(0.0f, 0.0f, 1280.0f, 720.0f), viewport));
	}

	void AudioState::refresh_status()
	{
		const StatusValues now{ this->board_->loop_state(), this->music_->state(),
			this->music_muted_, this->board_->volume(), this->board_->pan(),
			this->board_->pitch() };
		if (this->status_shown_ && now.loop == this->shown_.loop &&
			now.music == this->shown_.music &&
			now.music_muted == this->shown_.music_muted &&
			now.volume == this->shown_.volume && now.pan == this->shown_.pan &&
			now.pitch == this->shown_.pitch)
		{
			return;
		}
		this->shown_ = now;
		this->status_shown_ = true;

		const auto state_name = [](SoundState state) -> const wchar_t*
		{
			return state == SoundState::playing ? L"playing" :
				state == SoundState::paused ? L"paused" : L"stopped";
		};
		std::wostringstream text;
		text << L"Drone: " << state_name(now.loop)
			<< L"    Music: " << state_name(now.music)
			<< L" (group: " << (now.music_muted ? L"muted" : L"on") << L")"
			<< std::fixed << std::setprecision(2)
			<< L"\n\nVolume: " << now.volume
			<< L"    Pan: " << now.pan
			<< L"    Pitch: " << now.pitch;
		this->status_->set_text(text.str());
	}

	void AudioState::draw(Renderer& renderer) const
	{
		this->scene_.draw(renderer);
	}

	void AudioState::on_deactivated()
	{
		this->resume_loop_ = this->board_->loop_state() == SoundState::playing;
		if (this->resume_loop_) { this->board_->toggle_pause(); }
		this->resume_music_ = this->music_->state() == SoundState::playing;
		if (this->resume_music_) { this->music_->pause(); }
	}

	void AudioState::on_activated()
	{
		if (this->resume_loop_) { this->board_->toggle_pause(); }
		this->resume_loop_ = false;
		if (this->resume_music_) { this->music_->resume(); }
		this->resume_music_ = false;
	}
}
