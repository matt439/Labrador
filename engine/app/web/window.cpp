#include "engine/app/window.h"
#include "engine/app/web/dom_events.h"
#include "engine/core/diagnostic.h"

#include <emscripten/emscripten.h>
#include <emscripten/eventloop.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>

// THE PAGE'S HALF, which is the only JavaScript in the shell (the renderer's
// context and the audio backend have their own). Each function
// is one question about the canvas or one call to the page, and everything
// else goes through Emscripten's html5 API, except the owned full-screen
// Promises scheduled through its gesture queue. The API names an element by
// a string. "!canvas" is that string for the canvas the page handed over as
// Module.canvas: the page decides which canvas, and no selector is compiled
// in.
//
// Global rather than in labrador::, because EM_JS declares a C function, and
// prefixed for the same reason.
EM_JS_DEPS(labrador_window, "$JSEvents,$specialHTMLTargets,$UTF8ToString,"
	"$getWasmTableEntry,$stringToUTF8OnStack,$stackSave,$stackRestore");

EM_JS(int, labrador_adopt_canvas, (), {
	if (!Module.canvas) {
		return 0;
	}
	specialHTMLTargets["!canvas"] = Module.canvas;
	return 1;
});

EM_JS(int, labrador_canvas_has_focus, (), {
	return document.activeElement === specialHTMLTargets["!canvas"] ? 1 : 0;
});

// A temporary lease of only the canvas's cursor property. Unselected visible
// windows leave page CSS alone; teardown restores only a still-owned value.
EM_JS(void, labrador_release_canvas_cursor, (void* owner), {
	const state = Module.labradorWindowCursor;
	if (!state || (owner && state.owner !== owner)) return;
	const style = state.canvas.style;
	if (state.applied && style.getPropertyValue('cursor') === state.applied.value &&
		style.getPropertyPriority('cursor') === state.applied.priority) {
		if (state.previous) style.setProperty('cursor', state.previous, state.priority);
		else style.removeProperty('cursor');
	}
	Module.labradorWindowCursor = null;
});

EM_JS(void, labrador_track_canvas_cursor, (void* owner), {
	const canvas = specialHTMLTargets["!canvas"];
	Module.labradorWindowCursor = { owner, canvas,
		previous: canvas.style.getPropertyValue('cursor'),
		priority: canvas.style.getPropertyPriority('cursor'), applied: null };
});

EM_JS(void, labrador_apply_canvas_cursor, (void* owner, const char* shape, int visible), {
	const state = Module.labradorWindowCursor;
	if (!state || state.owner !== owner) return;
	const style = state.canvas.style;
	const changed = state.applied && (style.getPropertyValue('cursor') !== state.applied.value ||
		style.getPropertyPriority('cursor') !== state.applied.priority);
	if (!state.applied || changed) {
		state.previous = style.getPropertyValue('cursor');
		state.priority = style.getPropertyPriority('cursor');
	}
	if (visible && !shape) {
		if (state.applied && !changed) {
			if (state.previous) style.setProperty('cursor', state.previous, state.priority);
			else style.removeProperty('cursor');
		}
		state.applied = null;
		return;
	}
	style.setProperty('cursor', visible ? UTF8ToString(shape) : 'none', 'important');
	state.applied = { value: style.getPropertyValue('cursor'),
		priority: style.getPropertyPriority('cursor') };
});

// The canvas's corner in the page's CSS pixels, from one
// getBoundingClientRect: it builds a DOMRect and may force a layout, and it
// runs for every mouse and touch event, mousemove on the whole page among
// them. The first call measures and answers the left edge; the second
// answers the top edge that measurement kept.
EM_JS(double, labrador_measure_canvas_left, (), {
	const rect = specialHTMLTargets["!canvas"].getBoundingClientRect();
	Module.labradorCanvasTop = rect.top;
	return rect.left;
});

EM_JS(double, labrador_measured_canvas_top, (), {
	return Module.labradorCanvasTop;
});

// The canvas's box in whole device pixels, as the browser snaps it to the
// screen: a ResizeObserver's device-pixel-content-box. That box can be one
// pixel wider or taller than the CSS size times devicePixelRatio, rounded,
// when the canvas sits at a fractional device-pixel position, and a buffer of
// the rounded size is then resampled to the box and blurs. A browser that
// does not report the box - the option is refused, or the entry has no such
// size - leaves no answer, and an answer of zero means none. The observer
// reports after layout, so an answer can be a frame older than the CSS size
// the frame measures; measure() decides whether it still belongs to it.
EM_JS(void, labrador_observe_device_box, (int on), {
	if (Module.labradorDeviceBoxObserver) {
		Module.labradorDeviceBoxObserver.disconnect();
		Module.labradorDeviceBoxObserver = null;
	}
	Module.labradorDeviceBox = null;
	if (!on || typeof ResizeObserver === "undefined") {
		return;
	}
	const observer = new ResizeObserver((entries) => {
		const sizes = entries[entries.length - 1].devicePixelContentBoxSize;
		Module.labradorDeviceBox = sizes && sizes[0] ?
			{ width: sizes[0].inlineSize, height: sizes[0].blockSize } : null;
	});
	try {
		observer.observe(specialHTMLTargets["!canvas"],
			{ box: "device-pixel-content-box" });
	} catch (error) {
		return;
	}
	Module.labradorDeviceBoxObserver = observer;
});

EM_JS(int, labrador_device_box_width, (), {
	return Module.labradorDeviceBox ? Module.labradorDeviceBox.width : 0;
});

EM_JS(int, labrador_device_box_height, (), {
	return Module.labradorDeviceBox ? Module.labradorDeviceBox.height : 0;
});

// The native request's Promise belongs to this window. Its rejection and the
// document's fullscreenerror both leave a note for the frame, without handling
// any Promise a page made itself. The callback identity and generation also
// prevent a deferred request or late rejection from surviving its owner.
EM_JS(void, labrador_watch_fullscreen_errors, (int on), {
	const previous = Module.labradorFullscreen;
	if (previous) {
		previous.active = false;
		JSEvents.removeDeferredCalls?.(previous.request);
		document.removeEventListener("fullscreenerror", previous.error);
		document.removeEventListener("webkitfullscreenerror", previous.error);
		Module.labradorFullscreen = null;
	}
	if (!on) {
		return;
	}
	const state = { active: true, generation: 0, refused: false };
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
	state.error = () => { state.refused = true; };
	document.addEventListener("fullscreenerror", state.error);
	document.addEventListener("webkitfullscreenerror", state.error);
	Module.labradorFullscreen = state;
});

EM_JS(int, labrador_request_fullscreen, (), {
	const state = Module.labradorFullscreen;
	const canvas = specialHTMLTargets["!canvas"];
	if (!state || !state.active || !JSEvents.fullscreenEnabled() ||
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

EM_JS(void, labrador_exit_fullscreen, (), {
	const state = Module.labradorFullscreen;
	if (!state || !state.active) {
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

EM_JS(int, labrador_take_fullscreen_refusal, (), {
	const state = Module.labradorFullscreen;
	const refused = state?.refused ? 1 : 0;
	if (state) {
		state.refused = false;
	}
	return refused;
});

// Observation needs the DOM's composition/CapsLock facts, which the html5
// keyboard struct does not carry. This listener asks for no layout-map or
// keyboard-lock permission and changes neither event defaults nor key state.
using KeyLabelCallback = void (*)(void* user_data, const char* code,
	const char* label, int modified, int composing);
using LabelInvalidatedCallback = void (*)(void* user_data);

EM_JS(void, labrador_listen_key_labels, (void* user_data,
	KeyLabelCallback deliver, LabelInvalidatedCallback invalidate), {
	const previous = Module.labradorKeyLabels;
	if (previous) {
		previous.canvas.removeEventListener("keydown", previous.key);
		if (previous.keyboard) {
			previous.keyboard.removeEventListener("layoutchange", previous.layout);
		}
		Module.labradorKeyLabels = null;
	}
	if (!deliver) {
		return;
	}
	const canvas = specialHTMLTargets["!canvas"];
	const call = getWasmTableEntry(deliver);
	const key = (event) => {
		if (document.activeElement !== canvas || document.hidden || event.repeat) {
			return;
		}
		const value = event.key || "";
		const point = value.codePointAt(0);
		if (!point || (point >= 0xd800 && point <= 0xdfff) ||
			value.length !== (point > 0xffff ? 2 : 1) ||
			(event.code || "").includes(String.fromCharCode(0))) {
			return;
		}
		const modified = event.shiftKey || event.ctrlKey || event.altKey || event.metaKey ||
			typeof event.getModifierState !== "function" || event.getModifierState("CapsLock");
		const stack = stackSave();
		try {
			call(user_data, stringToUTF8OnStack(event.code || ""),
				stringToUTF8OnStack(value), modified ? 1 : 0,
				event.isComposing ? 1 : 0);
		} finally {
			stackRestore(stack);
		}
	};
	const layout = () => getWasmTableEntry(invalidate)(user_data);
	const listening = { canvas, key, layout, keyboard: null };
	canvas.addEventListener("keydown", key);
	// Current Chromium exposes no layoutchange EventTarget. A browser that
	// supplies it can invalidate these partial facts without a map request.
	const keyboard = typeof navigator !== "undefined" ? navigator.keyboard : null;
	if (keyboard && typeof keyboard.addEventListener === "function" &&
		typeof keyboard.removeEventListener === "function") {
		try {
			keyboard.addEventListener("layoutchange", layout);
			listening.keyboard = keyboard;
		} catch (error) {
			// Optional notification; focus and changed observations still expire labels.
		}
	}
	Module.labradorKeyLabels = listening;
});

// POINTER EVENTS, which are the one family the html5 API has no callback for.
// They are used rather than its touch callbacks because a pointer event is one
// contact with one id - the shape WM_POINTER and WindowNotify already have -
// where a touch event carries every finger on the glass each time with the
// changed ones flagged, and because a pointer event says which kind of
// pointer it is, so the decision about a pen is made in one place rather than
// by which family happened to be listened to. Each one goes to `deliver` with
// its type and pointerType as they are, and what they mean is decided there,
// by dom_events.h, which AppTests can reach.
//
// A non-zero answer is a touch the canvas took. Its default is prevented,
// which is what stops the browser making mouse events of it, and a touch going
// down focuses the canvas, as a click does.
//
// On the canvas, not the page: a touch is captured to the element it starts
// on, so its moves and its up are delivered here wherever the finger goes.
using TouchCallback = int (*)(void* user_data, const char* type,
	const char* pointer_type, uint32_t point, double client_x,
	double client_y);

EM_JS(void, labrador_listen_pointers, (void* user_data, TouchCallback deliver), {
	const types = ["pointerdown", "pointermove", "pointerup", "pointercancel",
		"lostpointercapture"];
	const listening = Module.labradorPointers;
	if (listening) {
		for (const type of types) {
			listening.canvas.removeEventListener(type, listening.listener);
		}
		Module.labradorPointers = null;
	}
	if (!deliver) {
		return;
	}
	const canvas = specialHTMLTargets["!canvas"];
	const call = getWasmTableEntry(deliver);
	const listener = (event) => {
		const stack = stackSave();
		let taken = 0;
		try {
			taken = call(user_data, stringToUTF8OnStack(event.type),
				stringToUTF8OnStack(event.pointerType || ""), event.pointerId >>> 0,
				event.clientX, event.clientY);
		} finally {
			stackRestore(stack);
		}
		if (!taken) {
			return;
		}
		event.preventDefault();
		if (event.type === "pointerdown" && document.activeElement !== canvas) {
			canvas.focus({ preventScroll: true });
		}
	};
	for (const type of types) {
		canvas.addEventListener(type, listener);
	}
	Module.labradorPointers = { canvas, listener };
});

EM_JS(void, labrador_tell_page_quit, (), {
	if (typeof Module.onQuit === "function") {
		Module.onQuit();
	}
});

EM_JS(void, labrador_tell_page_error, (const char* message), {
	if (typeof Module.onError === "function") {
		Module.onError(UTF8ToString(message));
	}
});

namespace labrador
{
	namespace
	{
		constexpr char canvas_target[] = "!canvas";

		const char* canvas_cursor(std::optional<CursorShape> shape)
		{
			if (!shape.has_value()) { return nullptr; }
			switch (*shape)
			{
			case CursorShape::arrow: return "default";
			case CursorShape::hand: return "pointer";
			case CursorShape::text: return "text";
			case CursorShape::crosshair: return "crosshair";
			case CursorShape::move: return "move";
			case CursorShape::not_allowed: return "not-allowed";
			}
			throw std::invalid_argument("Window cursor shape is invalid.");
		}

		// One side of the drawing buffer: the observed device-pixel box's
		// side while it is within a pixel of the exact product, which is as
		// far as snapping moves it, and the product rounded otherwise. A side
		// further away is the box before a change the observer has not
		// reported yet, which the next frame has, or a box at another scale
		// than devicePixelRatio, which an emulated ratio gives.
		int device_extent(double exact, int observed)
		{
			if (observed > 0 && std::fabs(observed - exact) < 1.0)
			{
				return observed;
			}
			return static_cast<int>(std::lround(exact));
		}
	}

	// The page's canvas. Every html5 callback carries this object as its
	// user data, from listen(true) until stop() takes them all away.
	struct Window::Impl
	{
		Impl(const WindowOptions& options, WindowNotify* window_notify);
		~Impl();

		Impl(const Impl&) = delete;
		Impl& operator=(const Impl&) = delete;

		// Registers every callback, or with `on` false removes them all.
		void listen(bool on);

		// THE DRAWING BUFFER FOLLOWS THE CANVAS'S BOX, in device pixels: its
		// CSS size times devicePixelRatio, and never below the minimum the
		// options name. Where the browser reports the box it snaps the canvas
		// to (labrador_observe_device_box), that box's size is used, so the
		// buffer maps one to one onto the screen's pixels; elsewhere the
		// product is rounded. The page lays the canvas out, so the size is
		// measured rather than chosen, once a frame before the tick - which also
		// catches the two changes no layout event announces, a zoom and a
		// move to a display of another density. A canvas with no box yet,
		// which is what display:none gives, keeps the size it has.
		//
		// The page must size the canvas with CSS. One left to its default
		// layout is as big as its drawing buffer, so a buffer that follows
		// it at any ratio but one grows without end.
		//
		// Returns whether the size changed, and tells nobody: the caller
		// reports it. The frame reports a change before the tick, so the
		// layout and the renderer hear of a new buffer before anything is
		// drawn into it; report_size() reports whether or not it changed.
		bool measure();

		// Measures, and reports whatever size the canvas has now.
		void report_size();

		// A position in the page's CSS pixels, as client pixels of the
		// drawing buffer.
		Vector2I client_position(double client_x,
			double client_y) const;
		bool inside(const Vector2I& position) const;

		// Asks for full screen and reports immediate unavailability. A deferred
		// request runs with the next eligible activation; browser events and
		// rejected owned Promises are reported through the frame.
		void request_fullscreen();

		// Tells the owner whether the browser has an element full screen now.
		void report_fullscreen();
		void invalidate_key_labels();

		// Cancels the loop and stops listening. Idempotent.
		void stop();

		// Calls the owner's on_closed on a later task, after whatever closed
		// the window - a state's update, a handler's exception - has unwound.
		void schedule_closed();
		static void closed_later(void* user_data);

		// What an exception that reached the edge of the engine's code
		// becomes. On Windows it would come out of pump_until_quit and
		// main's catch would show it; here there is no caller left on the
		// stack to throw to, so it stops everything and goes to the page.
		void fail(const char* message);

		// Runs `handler` unless the window has stopped, and turns anything it
		// throws into fail(). Returns whether it ran to the end.
		template <typename Handler>
		bool guarded(Handler&& handler)
		{
			if (this->closed)
			{
				return false;
			}
			try
			{
				handler();
				return !this->closed;
			}
			catch (const std::exception& error)
			{
				this->fail(error.what());
			}
			catch (...)
			{
				this->fail("An exception that is not a std::exception "
					"reached the window.");
			}
			return false;
		}

		// The frame, and the html5 callbacks, each handed this object as its
		// user data. Members so that they can name it; nothing reaches them
		// but the pointers pump_until_quit and listen() hand over.
		static void frame(void* user_data);
		static bool on_key(int event_type,
			const EmscriptenKeyboardEvent* event, void* user_data);
		static void on_key_label(void* user_data, const char* code,
			const char* label, int modified, int composing);
		static void on_labels_invalidated(void* user_data);
		static bool on_mouse_down(int event_type,
			const EmscriptenMouseEvent* event, void* user_data);
		static bool on_mouse_move(int event_type,
			const EmscriptenMouseEvent* event, void* user_data);
		static bool on_mouse_up(int event_type,
			const EmscriptenMouseEvent* event, void* user_data);
		static bool on_wheel(int event_type,
			const EmscriptenWheelEvent* event, void* user_data);
		static bool on_focus(int event_type,
			const EmscriptenFocusEvent* event, void* user_data);
		static bool on_visibility(int event_type,
			const EmscriptenVisibilityChangeEvent* event, void* user_data);
		static bool on_fullscreen_change(int event_type,
			const EmscriptenFullscreenChangeEvent* event, void* user_data);
		static int on_pointer(void* user_data, const char* type,
			const char* pointer_type, uint32_t point, double client_x,
			double client_y);

		WindowNotify* notify = nullptr;
		int min_width = 0;
		int min_height = 0;

		// The drawing buffer and the box it fills, kept so that a mouse
		// position in CSS pixels can be scaled into the buffer's.
		int buffer_width = 0;
		int buffer_height = 0;
		double css_width = 0.0;
		double css_height = 0.0;

		// What the last focus and visibility events said, so a repeat says
		// nothing.
		bool focused = false;
		bool hidden = false;
		bool cursor_visible = true;
		std::optional<CursorShape> cursor_shape;
		DomModifiers modifiers;
		std::array<std::string, static_cast<size_t>(Key::count)> observed_labels;

		// The analogue of the Win32 window's capture count. A press that
		// starts on the canvas is followed off it, and its release is heard
		// wherever it happens, because the move and release listeners are on
		// the page's window rather than the canvas. Without that, a button let
		// go off the canvas would stay held in the game until it was pressed
		// and released again.
		int held_buttons = 0;

		// Set by pump_until_quit, cleared by stop().
		bool looping = false;

		// Set by stop(), and never cleared: a closed window does not reopen.
		bool closed = false;

		// The pending on_closed call, cleared by the destructor if it is still
		// pending: an owner destroyed first must not be called.
		long closed_timeout = 0;
	};

	Window::Impl::Impl(const WindowOptions& options,
		WindowNotify* window_notify) :
		notify(window_notify),
		min_width(options.min_window_width),
		min_height(options.min_window_height),
		cursor_visible(options.cursor_visible),
		cursor_shape(options.cursor_shape)
	{
		Window::validate_cursor_shape(options.cursor_shape);
		if (labrador_adopt_canvas() == 0)
		{
			throw std::runtime_error("There is no canvas to draw on: the page "
				"has to hand one to the module as Module.canvas.");
		}

		// The size asked for, until the page's layout says otherwise. It
		// stands only while the canvas has no box of its own.
		this->buffer_width = std::max(options.client_size.x, this->min_width);
		this->buffer_height = std::max(options.client_size.y, this->min_height);
		emscripten_set_canvas_element_size(canvas_target, this->buffer_width,
			this->buffer_height);

		EmscriptenVisibilityChangeEvent visibility;
		if (emscripten_get_visibility_status(&visibility) ==
			EMSCRIPTEN_RESULT_SUCCESS)
		{
			this->hidden = visibility.hidden;
		}

		// The reports window.h says the caller depends on, made before any
		// callback is registered: if the owner throws from one, there is
		// nothing for a destructor that will not run to take away. A canvas
		// is not given the keyboard by being handed over - the page has to
		// focus it, or the player click it - so an owner that starts out
		// assuming the keyboard, as a Win32 window has it, is told.
		this->report_size();
		if (this->hidden)
		{
			this->notify->on_suspending();
		}
		this->focused = labrador_canvas_has_focus() != 0;
		if (!this->focused)
		{
			this->notify->on_keyboard_lost();
		}

		this->listen(true);

		// A request without activation waits for the next eligible input event.
		// A page that may not go full screen at all - an
		// iframe without permission - refuses, the owner is told, and the
		// game plays in the page.
		try
		{
			if (options.fullscreen)
			{
				this->request_fullscreen();
			}
			labrador_release_canvas_cursor(nullptr);
			labrador_track_canvas_cursor(this);
			labrador_apply_canvas_cursor(this, canvas_cursor(this->cursor_shape),
				this->cursor_visible ? 1 : 0);
		}
		catch (...)
		{
			labrador_release_canvas_cursor(this);
			this->listen(false);
			throw;
		}
	}

	Window::Impl::~Impl()
	{
		if (this->closed_timeout != 0)
		{
			emscripten_clear_timeout(this->closed_timeout);
			this->closed_timeout = 0;
		}

		// A loop still running here means the owner is being destroyed while
		// the browser goes on calling it, and the one way that happens is an
		// owner that lived on the stack pump_until_quit unwound. That is a
		// broken contract rather than an exit, so it is said, and the loop is
		// stopped before it calls into what is left.
		if (this->looping && !this->closed)
		{
			static constexpr char message[] =
				"The window was destroyed while the browser was still running "
				"its frame loop. In a browser the Application must outlive "
				"main: see Application::run.";
			std::fprintf(stderr, "%s\n", message);
			this->stop();
			labrador_tell_page_error(message);
			return;
		}
		this->stop();
	}

	void Window::Impl::listen(bool on)
	{
		// Removing is registering a null callback, which is how the html5 API
		// spells it.
		void* const user_data = on ? this : nullptr;

		const EMSCRIPTEN_RESULT results[] = {
			emscripten_set_keydown_callback(canvas_target, user_data, false,
				on ? on_key : nullptr),
			emscripten_set_keyup_callback(canvas_target, user_data, false,
				on ? on_key : nullptr),
			emscripten_set_mousedown_callback(canvas_target, user_data, false,
				on ? on_mouse_down : nullptr),
			emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW,
				user_data, false, on ? on_mouse_move : nullptr),
			emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW,
				user_data, false, on ? on_mouse_up : nullptr),
			emscripten_set_wheel_callback(canvas_target, user_data, false,
				on ? on_wheel : nullptr),
			emscripten_set_focus_callback(canvas_target, user_data, false,
				on ? on_focus : nullptr),
			emscripten_set_blur_callback(canvas_target, user_data, false,
				on ? on_focus : nullptr),
			emscripten_set_visibilitychange_callback(user_data, false,
				on ? on_visibility : nullptr),
		};

		// Not one of the results above, because a page that may not go full
		// screen - a frame without the permission - answers NOT_SUPPORTED,
		// and a game plays there anyway: nothing will change for it to hear.
		std::ignore = emscripten_set_fullscreenchange_callback(
			EMSCRIPTEN_EVENT_TARGET_DOCUMENT, user_data, false,
			on ? on_fullscreen_change : nullptr);
		labrador_watch_fullscreen_errors(on ? 1 : 0);
		labrador_listen_pointers(user_data, on ? on_pointer : nullptr);
		labrador_listen_key_labels(user_data, on ? on_key_label : nullptr,
			on ? on_labels_invalidated : nullptr);
		labrador_observe_device_box(on ? 1 : 0);

		if (!on)
		{
			return;
		}
		for (const EMSCRIPTEN_RESULT result : results)
		{
			if (result != EMSCRIPTEN_RESULT_SUCCESS)
			{
				this->listen(false);
				throw std::runtime_error(
					"Could not listen for input on the canvas.");
			}
		}
	}

	bool Window::Impl::measure()
	{
		double width = 0.0;
		double height = 0.0;
		if (emscripten_get_element_css_size(canvas_target, &width, &height) !=
			EMSCRIPTEN_RESULT_SUCCESS || width <= 0.0 || height <= 0.0)
		{
			return false;
		}
		this->css_width = width;
		this->css_height = height;

		const double ratio = emscripten_get_device_pixel_ratio();
		const int device_width = std::max(this->min_width,
			device_extent(width * ratio, labrador_device_box_width()));
		const int device_height = std::max(this->min_height,
			device_extent(height * ratio, labrador_device_box_height()));

		if (device_width == this->buffer_width &&
			device_height == this->buffer_height)
		{
			return false;
		}

		this->buffer_width = device_width;
		this->buffer_height = device_height;
		emscripten_set_canvas_element_size(canvas_target, device_width,
			device_height);
		return true;
	}

	void Window::Impl::report_size()
	{
		this->measure();
		this->notify->on_window_size_changed(this->buffer_width,
			this->buffer_height);
	}

	Vector2I Window::Impl::client_position(double client_x,
		double client_y) const
	{
		// Measured from the canvas's corner whichever element the listener
		// is on - two of them are on the page's window, which reports from
		// the page's corner - and scaled from CSS pixels into the buffer's.
		const double scale_x = this->css_width > 0.0 ?
			this->buffer_width / this->css_width : 1.0;
		const double scale_y = this->css_height > 0.0 ?
			this->buffer_height / this->css_height : 1.0;
		const double left = labrador_measure_canvas_left();
		const double top = labrador_measured_canvas_top();
		return client_pixels(client_x - left, client_y - top,
			scale_x, scale_y);
	}

	bool Window::Impl::inside(const Vector2I& position) const
	{
		return position.x >= 0 && position.y >= 0 &&
			position.x < this->buffer_width && position.y < this->buffer_height;
	}

	void Window::Impl::request_fullscreen()
	{
		if (labrador_request_fullscreen() == 0)
		{
			this->report_fullscreen();
		}
	}

	void Window::Impl::report_fullscreen()
	{
		EmscriptenFullscreenChangeEvent status;
		const bool fullscreen =
			emscripten_get_fullscreen_status(&status) ==
			EMSCRIPTEN_RESULT_SUCCESS && status.isFullscreen;
		this->notify->on_fullscreen_changed(fullscreen);
	}

	void Window::Impl::stop()
	{
		if (this->closed)
		{
			return;
		}
		this->closed = true;
		if (this->looping)
		{
			emscripten_cancel_main_loop();
			this->looping = false;
		}
		this->listen(false);
		labrador_release_canvas_cursor(this);
	}

	void Window::Impl::schedule_closed()
	{
		if (this->closed_timeout == 0)
		{
			this->closed_timeout = emscripten_set_timeout(closed_later, 0.0, this);
		}
	}

	void Window::Impl::closed_later(void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		self->closed_timeout = 0;
		// The owner may destroy this window in the call, so nothing after it
		// touches self. An exception has no page left to go to: the page was
		// told when the window closed.
		try
		{
			self->notify->on_closed();
		}
		catch (const std::exception& error)
		{
			report_diagnostic(error.what());
		}
		catch (...)
		{
			report_diagnostic("An exception that is not a std::exception "
				"left the owner's on_closed.\n");
		}
	}

	void Window::Impl::fail(const char* message)
	{
		std::fprintf(stderr, "%s\n", message);
		this->stop();
		this->schedule_closed();
		labrador_tell_page_error(message);
	}

	void Window::Impl::frame(void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		self->guarded([self]()
			{
				if (labrador_take_fullscreen_refusal() != 0)
				{
					self->report_fullscreen();
					if (self->closed)
					{
						return;
					}
				}
				if (self->measure())
				{
					self->notify->on_window_size_changed(self->buffer_width,
						self->buffer_height);
					if (self->closed)
					{
						return;
					}
				}
				self->notify->tick();
			});
	}

	bool Window::Impl::on_key(int event_type,
		const EmscriptenKeyboardEvent* event, void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const Key key = key_from_code(event->code);

		// Key repeat needs no filtering, for the reason the Win32 window
		// gives: a repeat sets a bit that is already set, and the edges come
		// from polled frames. Its text is still text, as WM_CHAR's is.
		const bool handled = self->guarded([&]()
			{
				if (event_type == EMSCRIPTEN_EVENT_KEYDOWN)
				{
					if (self->modifiers.update(event->code, true))
					{
						self->notify->on_key_down(key);
						if (self->closed)
						{
							return;
						}
					}
					const char32_t text = text_from_key(event->key,
						event->ctrlKey, event->altKey, event->metaKey);
					if (text != 0)
					{
						self->notify->on_text(text);
					}
				}
				else if (self->modifiers.update(event->code, false))
				{
					self->notify->on_key_up(key);
				}
			});

		// True asks Emscripten to call preventDefault.
		return handled && !browser_keeps_key(key, event->ctrlKey,
			event->altKey, event->metaKey);
	}

	void Window::Impl::invalidate_key_labels()
	{
		for (std::string& label : this->observed_labels)
		{
			label.clear();
		}
		this->notify->on_key_labels_invalidated();
	}

	void Window::Impl::on_labels_invalidated(void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		self->guarded([&]() { self->invalidate_key_labels(); });
	}

	void Window::Impl::on_key_label(void* user_data, const char* code,
		const char* value, int modified, int composing)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const Key key = key_from_code(code);
		const std::string_view label = label_from_key(value, modified != 0,
			composing != 0);
		if (key == Key::none || label.empty())
		{
			return;
		}
		self->guarded([&]()
			{
				std::string& previous = self->observed_labels[static_cast<size_t>(key)];
				if (previous == label)
				{
					return;
				}
				if (!previous.empty())
				{
					// A differing fact makes every older observation suspect. Keep
					// only this new one; no layout family or remap is inferred.
					self->invalidate_key_labels();
					if (self->closed)
					{
						return;
					}
				}
				previous = label;
				self->notify->on_key_label(key, previous);
			});
	}

	bool Window::Impl::on_mouse_down(int, const EmscriptenMouseEvent* event,
		void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const MouseButton button = mouse_button_from_dom(event->button);
		if (button == MouseButton::none)
		{
			return false;
		}

		self->guarded([&]()
			{
				const Vector2I position =
					self->client_position(event->clientX, event->clientY);
				self->notify->on_mouse_move(position.x, position.y);
				if (self->closed)
				{
					return;
				}
				++self->held_buttons;
				self->notify->on_mouse_button_down(button);
			});

		// The default is left alone: a press on a focusable canvas is what
		// gives it the keyboard.
		return false;
	}

	bool Window::Impl::on_mouse_move(int, const EmscriptenMouseEvent* event,
		void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		self->guarded([&]()
			{
				const Vector2I position =
					self->client_position(event->clientX, event->clientY);
				if (self->held_buttons > 0 || self->inside(position))
				{
					self->notify->on_mouse_move(position.x, position.y);
				}
			});
		return false;
	}

	bool Window::Impl::on_mouse_up(int, const EmscriptenMouseEvent* event,
		void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const MouseButton button = mouse_button_from_dom(event->button);
		if (button == MouseButton::none)
		{
			return false;
		}

		self->guarded([&]()
			{
				if (self->held_buttons > 0)
				{
					--self->held_buttons;
				}
				else if (!self->inside(self->client_position(event->clientX,
					event->clientY)))
				{
					// A release over some other part of the page, of a press
					// that never reached the canvas.
					return;
				}
				self->notify->on_mouse_button_up(button);
			});
		return false;
	}

	// ONLY WHILE THE CANVAS HAS THE KEYBOARD. A visitor scrolling down the
	// page past the game has not asked to play it, and taking the wheel from
	// them would trap the page under the cursor. Once they have clicked in,
	// the wheel is the game's, and the page does not scroll under it.
	bool Window::Impl::on_wheel(int, const EmscriptenWheelEvent* event,
		void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		if (!self->focused)
		{
			return false;
		}

		// The vertical wheel negated, because the DOM signs it as the page
		// scrolling and WM_MOUSEWHEEL as the wheel turning (dom_events.h).
		return self->guarded([&]()
			{
				if (event->deltaY != 0.0)
				{
					self->notify->on_mouse_wheel(
						-wheel_notches(event->deltaY, event->deltaMode));
					if (self->closed)
					{
						return;
					}
				}
				if (event->deltaX != 0.0)
				{
					self->notify->on_mouse_wheel_horizontal(
						wheel_notches(event->deltaX, event->deltaMode));
				}
			});
	}

	// The canvas gaining and losing the keyboard, and only that. A click
	// beside the canvas releases every held key, as alt-tab does on Windows,
	// but the player has not left: they may be on a pad, which has no reason
	// to stop, so this is not the foreground. The foreground of a page is
	// whether it is shown, which on_visibility below says.
	bool Window::Impl::on_focus(int event_type, const EmscriptenFocusEvent*,
		void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const bool focused = event_type == EMSCRIPTEN_EVENT_FOCUS;
		if (focused == self->focused)
		{
			return false;
		}
		self->focused = focused;

		self->guarded([&]()
			{
				if (focused)
				{
					self->notify->on_keyboard_gained();
					return;
				}

				self->modifiers.clear();
				self->invalidate_key_labels();
				if (self->closed)
				{
					return;
				}
				// Losing the keyboard mid-drag is a lost capture, as
				// WM_CAPTURECHANGED is on Windows: the release will be
				// delivered, if at all, to whatever has the page now.
				if (self->held_buttons > 0)
				{
					self->held_buttons = 0;
					self->notify->on_mouse_capture_lost();
					if (self->closed)
					{
						return;
					}
				}
				self->notify->on_keyboard_lost();
			});
		return false;
	}

	// A tab in the background gets no animation frames, so it is suspended in
	// the sense the Win32 window's minimise is: the clock is reset on the way
	// back rather than paying off the time away. It is also the whole of what
	// a page has for a foreground, so the pads and the states follow it, and
	// the keys follow it and the canvas's focus together.
	bool Window::Impl::on_visibility(int,
		const EmscriptenVisibilityChangeEvent* event, void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const bool hidden = event->hidden;
		if (hidden == self->hidden)
		{
			return false;
		}
		self->hidden = hidden;

		self->guarded([&]()
			{
				if (hidden)
				{
					self->modifiers.clear();
					self->invalidate_key_labels();
					if (self->closed)
					{
						return;
					}
					if (self->held_buttons > 0)
					{
						self->held_buttons = 0;
						self->notify->on_mouse_capture_lost();
						if (self->closed)
						{
							return;
						}
					}
					self->notify->on_suspending();
				}
				else
				{
					self->notify->on_resuming();
				}
			});
		return false;
	}

	// Whatever changed it: the request this window made, Escape, the page's
	// own exitFullscreen, or another element taking the screen.
	bool Window::Impl::on_fullscreen_change(int,
		const EmscriptenFullscreenChangeEvent* event, void* user_data)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		self->guarded([&]()
			{
				self->notify->on_fullscreen_changed(event->isFullscreen);
			});
		return false;
	}

	int Window::Impl::on_pointer(void* user_data, const char* type,
		const char* pointer_type, uint32_t point, double client_x,
		double client_y)
	{
		Impl* const self = static_cast<Impl*>(user_data);
		const DomTouch touch = touch_from_pointer_event(type, pointer_type);
		if (touch == DomTouch::none)
		{
			return 0;
		}

		const bool taken = self->guarded([&]()
			{
				switch (touch)
				{
				case DomTouch::down:
				{
					const Vector2I position =
						self->client_position(client_x, client_y);
					self->notify->on_touch_down(point, position.x, position.y);
					break;
				}
				case DomTouch::move:
				{
					const Vector2I position =
						self->client_position(client_x, client_y);
					self->notify->on_touch_move(point, position.x, position.y);
					break;
				}
				case DomTouch::up:
				{
					const Vector2I position =
						self->client_position(client_x, client_y);
					self->notify->on_touch_up(point, position.x, position.y);
					break;
				}
				case DomTouch::cancel:
					self->notify->on_touch_cancel(point);
					break;
				case DomTouch::none:
					break;
				}
			});

		return taken ? 1 : 0;
	}

	Window::Window(const WindowOptions& options, WindowNotify* notify) :
		impl_(std::make_unique<Impl>(options, notify))
	{
	}

	Window::Window(const WindowOptions& options, WindowNotify* notify,
		[[maybe_unused]] bool defer_show) : Window(options, notify)
	{
	}

	void Window::prepare_frame()
	{
	}

	void Window::frame_completed()
	{
	}

	Window::~Window() = default;

	void* Window::handle() const
	{
		return this->impl_->closed ? nullptr :
			const_cast<char*>(canvas_target);
	}

	int Window::exit_code() const
	{
		return 0;
	}

	WindowDisplayInfo Window::display_info() const
	{
		// The page supplies no supported monitor-mode fact. Animation-frame
		// intervals describe callback delivery, not configured refresh.
		return {};
	}

	void Window::pump_until_quit()
	{
		// Closed before the loop began - a first state that quit from its
		// init(), say - is a loop with nothing to run, which is what the
		// Win32 pump does with the WM_QUIT already waiting for it.
		if (this->impl_->closed)
		{
			return;
		}

		// Zero frames a second is requestAnimationFrame, so the browser paces
		// the loop at the display's rate. True is "simulate an infinite loop":
		// this call throws to the page instead of returning, which is the
		// unwinding window.h warns about.
		this->impl_->looping = true;
		emscripten_set_main_loop_arg(Impl::frame, this->impl_.get(), 0, true);
	}

	void Window::close() const
	{
		if (this->impl_->closed)
		{
			return;
		}
		this->impl_->stop();
		this->impl_->schedule_closed();
		labrador_tell_page_quit();
	}

	// Every call from here down does nothing once the window has closed
	// (window.h), as close() does: a closed window listens to nothing and
	// reports nothing.
	void Window::set_title(const std::wstring&) const
	{
	}

	void Window::resize_client(const Vector2I&) const
	{
		if (this->impl_->closed)
		{
			return;
		}
		this->impl_->report_size();
	}

	void Window::enter_fullscreen() const
	{
		if (this->impl_->closed)
		{
			return;
		}
		this->impl_->request_fullscreen();
	}

	void Window::set_cursor_visible(bool visible) const
	{
		if (this->impl_->closed)
		{
			return;
		}
		this->impl_->cursor_visible = visible;
		labrador_apply_canvas_cursor(this->impl_.get(),
			canvas_cursor(this->impl_->cursor_shape), visible ? 1 : 0);
	}

	void Window::set_cursor_shape(std::optional<CursorShape> shape) const
	{
		if (this->impl_->closed)
		{
			return;
		}
		Window::validate_cursor_shape(shape);
		this->impl_->cursor_shape = shape;
		labrador_apply_canvas_cursor(this->impl_.get(), canvas_cursor(shape),
			this->impl_->cursor_visible ? 1 : 0);
	}

	std::optional<CursorShape> Window::cursor_shape() const
	{
		return this->impl_->cursor_shape;
	}

	// window.h: a page can lock the pointer but not confine it.
	void Window::set_cursor_confined(bool) const
	{
	}

	void Window::refresh_key_labels() const
	{
		// Browser label facts are delivered synchronously by the canvas's
		// unmodified key events; no permission or complete layout map is asked.
	}

	void Window::leave_fullscreen(const Vector2I&) const
	{
		if (this->impl_->closed)
		{
			return;
		}

		// The box changes when the browser has finished leaving, which is
		// after this returns, and the next frame's measure() reports it then.
		// The report here is of the size the canvas has now, which keeps the
		// caller from holding the size it asked for in the meantime.
		labrador_exit_fullscreen();
		if (this->impl_->closed)
		{
			return;
		}
		this->impl_->report_size();
	}
}
