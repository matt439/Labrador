#include "engine/app/web/fullscreen_controller.h"

#include <emscripten/emscripten.h>

EM_JS_DEPS(labrador_fullscreen_controller, "$JSEvents,$specialHTMLTargets");

// The native request's Promise belongs to this window. Its rejection and the
// document's fullscreenerror both leave a note for the frame, without handling
// any Promise a page made itself. Owner checks, callback identity and
// generation prevent a deferred request, late rejection or older window's
// teardown from affecting a newer window.
EM_JS(void, labrador_watch_fullscreen_errors, (void* owner, int on), {
	const previous = Module.labradorFullscreen;
	if (!on) {
		if (!previous || (owner && previous.owner !== owner)) {
			return;
		}
		previous.active = false;
		JSEvents.removeDeferredCalls?.(previous.request);
		document.removeEventListener("fullscreenerror", previous.error);
		document.removeEventListener("webkitfullscreenerror", previous.error);
		Module.labradorFullscreen = null;
		return;
	}
	if (previous) {
		previous.active = false;
		JSEvents.removeDeferredCalls?.(previous.request);
		document.removeEventListener("fullscreenerror", previous.error);
		document.removeEventListener("webkitfullscreenerror", previous.error);
		Module.labradorFullscreen = null;
	}
	const state = { owner, active: true, generation: 0, refused: false };
	const canvas = specialHTMLTargets["!canvas"];
	state.failed = (generation) => {
		if (state.active && state.generation === generation) {
			state.refused = true;
		}
	};
	state.invoke = (operation, generation) => {
		try {
			const result = operation();
			if (result && typeof result.then === "function") {
				result.then(undefined, () => state.failed(generation));
			}
		} catch (error) {
			state.failed(generation);
		}
	};
	state.request = (generation) => {
		if (!state.active || state.generation !== generation) {
			return;
		}
		state.invoke(() => canvas.requestFullscreen ?
			canvas.requestFullscreen() :
			canvas.webkitRequestFullscreen(Element.ALLOW_KEYBOARD_INPUT), generation);
	};
	state.error = () => {
		if (state.active) {
			state.refused = true;
		}
	};
	document.addEventListener("fullscreenerror", state.error);
	document.addEventListener("webkitfullscreenerror", state.error);
	Module.labradorFullscreen = state;
});

EM_JS(int, labrador_request_fullscreen, (void* owner), {
	const state = Module.labradorFullscreen;
	const canvas = specialHTMLTargets["!canvas"];
	if (!state || state.owner !== owner || !state.active ||
		!JSEvents.fullscreenEnabled() ||
		!canvas || (!canvas.requestFullscreen && !canvas.webkitRequestFullscreen)) {
		return 0;
	}
	JSEvents.removeDeferredCalls?.(state.request);
	const generation = ++state.generation;
	if (JSEvents.canPerformEventHandlerRequests &&
		!JSEvents.canPerformEventHandlerRequests()) {
		JSEvents.deferCall(state.request, 1, [generation]);
	} else {
		state.request(generation);
	}
	return 1;
});

EM_JS(void, labrador_exit_fullscreen, (void* owner), {
	const state = Module.labradorFullscreen;
	if (!state || state.owner !== owner || !state.active) {
		return;
	}
	const generation = ++state.generation;
	JSEvents.removeDeferredCalls?.(state.request);
	if (!JSEvents.fullscreenEnabled()) {
		return;
	}
	state.invoke(() => {
		if (document.exitFullscreen) {
			if (document.fullscreenElement) {
				return document.exitFullscreen();
			}
		} else if (document.webkitExitFullscreen && document.webkitFullscreenElement) {
			return document.webkitExitFullscreen();
		}
	}, generation);
});

EM_JS(int, labrador_take_fullscreen_refusal, (void* owner), {
	const state = Module.labradorFullscreen;
	if (!state || state.owner !== owner) {
		return 0;
	}
	const refused = state.refused ? 1 : 0;
	state.refused = false;
	return refused;
});

namespace labrador
{
	void WebFullscreenController::watch(void* owner) const
	{
		labrador_watch_fullscreen_errors(owner, 1);
	}

	void WebFullscreenController::unwatch(void* owner) const
	{
		labrador_watch_fullscreen_errors(owner, 0);
	}

	bool WebFullscreenController::request(void* owner) const
	{
		return labrador_request_fullscreen(owner) != 0;
	}

	void WebFullscreenController::exit(void* owner) const
	{
		labrador_exit_fullscreen(owner);
	}

	bool WebFullscreenController::take_refusal(void* owner) const
	{
		return labrador_take_fullscreen_refusal(owner) != 0;
	}
}
