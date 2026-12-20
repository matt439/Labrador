#pragma once

namespace labrador
{
	// Backend-private owner for the canvas fullscreen request, error listener
	// and refusal latch. Every bridge checks the owning Window::Impl pointer so
	// tearing down an unclosed older Window never detaches a newer one.
	class WebFullscreenController
	{
	public:
		void watch(void* owner) const;
		void unwatch(void* owner) const;
		bool request(void* owner) const;
		void exit(void* owner) const;
		bool take_refusal(void* owner) const;
	};
}
