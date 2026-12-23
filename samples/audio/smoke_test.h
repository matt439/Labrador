#pragma once

namespace audio
{
	// Opens the packaged bank and WAV/owned PCM sources without a graphics
	// device, plays the bank one-shots, WAV ping, retained WAV effect, and
	// owned PCM loop region, and checks voice lifetimes. Throws on any failed
	// step.
	void smoke_test();
}
