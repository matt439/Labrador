#pragma once

#include "engine/app/window_display_info.h"
#include "engine/input/keyboard.h"
#include "engine/input/mouse.h"
#include "engine/math/vector2i.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace labrador
{
	// What a window has to tell whoever owns it. Modelled on DeviceNotify
	// (engine/render/renderer.h) and const-qualified the same way: a handler
	// that only reads the world is const, and one that changes it is not.
	//
	// THE ACTIVATION FOUR ARE ON THE CHANGING SIDE, because they carry the
	// news into the state stack, where a game's own code runs and may push,
	// pop or transition. Fanning that out from a const handler would compile
	// - the states hang off unique_ptrs, whose constness is one level deep -
	// which is the reason the signature says so rather than leaning on it.
	class WindowNotify
	{
	public:
		// The frame. It is not a window event - it is what the loop does
		// when there is nothing else to do. On desktop (win32 or sdl3) that is
		// an empty queue; on Win32, WM_PAINT needs it too because while the
		// user drags an edge Windows owns the loop and painting is the only way
		// back in. In a browser it is the animation-frame callback, which is
		// the only loop there is.
		virtual void tick() = 0;

		// THE FRAME WHILE THE WINDOW IS MINIMISED, which a desktop window
		// (win32 or sdl3) calls in place of tick(). Nothing drawn could be
		// seen, so the owner advances what tick() advances and draws nothing,
		// and answers how long it has nothing to do: the loop may wait that
		// long before it calls again (Window::pump_until_quit). Zero is no
		// wait.
		//
		// An owner that does not override it gets tick() and no wait. A
		// canvas is never minimised, and a hidden page gets no frames at
		// all, so a browser window never calls this.
		virtual std::chrono::nanoseconds tick_minimized()
		{
			this->tick();
			return std::chrono::nanoseconds::zero();
		}

		virtual void on_activated() = 0;
		virtual void on_deactivated() = 0;
		virtual void on_suspending() = 0;
		virtual void on_resuming() = 0;

		// THE KEYBOARD, WHERE IT IS NOT THE FOREGROUND. A desktop window
		// (win32 or sdl3) has the keyboard exactly while it is active, so it
		// never calls these. A canvas is one element of a page, and a click
		// beside it takes the
		// keyboard while the player is still looking at the game, perhaps
		// with a pad in their hands: the keys held are released, as a lost
		// foreground releases them, and nothing else is meant - the pads stay
		// live and no state is told.
		virtual void on_keyboard_gained() {}
		virtual void on_keyboard_lost() {}

		// Whether the window is full screen now, said when the platform
		// decided it rather than the caller: a player leaving with Escape, or a
		// request refused. Both a browser and an SDL3 desktop window
		// (engine/app/sdl3/) emit this on platform-driven changes; a Win32
		// window changes fullscreen only when asked and never calls this.
		virtual void on_fullscreen_changed([[maybe_unused]] bool fullscreen) {}

		// AFTER A BROWSER WINDOW HAS CLOSED, by a quit or an exception it caught,
		// on a later task of the page's, once the update or handler that closed
		// it has unwound. An
		// owner in a browser outlives main and nothing destroys it, so this is
		// where it lets go of what its destructor would: until it does, every
		// listener and context it holds keeps the whole module alive. The page
		// has already been told. A desktop window's owner is destroyed after
		// its pump returns, and desktop windows never call this.
		// An exception leaving this final callback is reported through
		// diagnostic.h; the page's close/error notification has already run.
		virtual void on_closed() {}

		// A native X, Alt+F4 or equivalent request. True allows immediate
		// close; false leaves the window running. Repeated requests are asked
		// again, except recursive requests during this callback are ignored.
		// close() and destruction bypass this callback. The Window and notify
		// owner must outlive it; exceptions follow the ordinary handler failure
		// route. The callback runs synchronously on the native window's thread.
		// Browser tab closure/navigation and forced process/session termination
		// provide no veto through this hook.
		virtual bool on_close_requested() { return true; }

		virtual void on_window_moved() const = 0;
		virtual void on_window_size_changed(int width, int height) = 0;

		// THE KEYBOARD, THE MOUSE AND TOUCH, and they are here rather than
		// behind a reader in engine/input/ because there is nowhere else they
		// could be. A pad is polled: the configured reader backend asks the
		// platform API (SDL3 on desktop, Gamepad API in a browser) for a snapshot
		// and owes this file nothing. These three arrive as messages in this
		// window's queue, or as events on its canvas, so the only way into the
		// input module is out through here - which is the whole reason `input`
		// is fed rather than read, and the reason nothing in it names a window.
		//
		// const, like on_window_moved and for the same reason: they change
		// nothing about the window, and everything they do reach is borrowed and
		// fed rather than asked anything.
		//
		// Already translated, both directions. `Key` and `MouseButton` are the
		// engine's own names, decided by the window's implementation from the
		// platform's codes, and `codepoint` is UTF-32 with any surrogate pair
		// already assembled. Nothing above this line meets a VK_ constant, a
		// KeyboardEvent.code string or a UTF-16 unit - message translation
		// lives in the window, and that is the whole of the job this class
		// exists to hand over.
		//
		// On Windows, F10 and Alt pressed alone are keys and nothing else;
		// Alt+F4 and Alt+Space reach the game and request closure and open its
		// system menu respectively. In a browser the function keys and the Alt
		// chords reach the game and keep their browser defaults.
		virtual void on_key_down(Key key) const = 0;
		virtual void on_key_up(Key key) const = 0;
		virtual void on_text(char32_t codepoint) const = 0;

		// Optional display facts, separate from key identity and typed text.
		// Text is UTF-8, borrowed only for the callback; an empty value means
		// unavailable. Invalidation discards all preceding label facts.
		virtual void on_key_label([[maybe_unused]] Key key,
			[[maybe_unused]] std::string_view label) const {}
		virtual void on_key_labels_invalidated() const {}

		virtual void on_mouse_move(int x, int y) const = 0;
		virtual void on_mouse_button_down(MouseButton button) const = 0;
		virtual void on_mouse_button_up(MouseButton button) const = 0;
		// Cancel any held gesture without treating capture transfer as release.
		virtual void on_mouse_capture_lost() const {}

		// Notches, signed, fractional on a high-resolution wheel. Two
		// functions rather than one with an axis flag, because a caller
		// reading `on_mouse_wheel(delta, true)` cannot tell which way `true`
		// points without looking it up (T4).
		virtual void on_mouse_wheel(float notches) const = 0;
		virtual void on_mouse_wheel_horizontal(float notches) const = 0;

		// A FINGER ON THE GLASS, one call per thing it did. `point` is the
		// platform's id for the contact - a Win32 pointer id, an SDL3 finger
		// id, or a DOM pointerId - and is stable from down to up or cancel, and
		// engine/input/touch.h maps it onto ids of the engine's own. The
		// position is client pixels, as on_mouse_move's is.
		//
		// A pen and a mouse are not touch and do not arrive here: both stay
		// the mouse. And a touch does not arrive at the mouse as well, which
		// both platforms would otherwise arrange by synthesising mouse input
		// from it - the window drops that, so one tap is one input.
		//
		// Cancel is a point the platform took away rather than one the player
		// lifted: a gesture the system claimed, or a capture lost. It carries
		// no position because nothing about where it ended means anything.
		virtual void on_touch_down(uint32_t point, int x, int y) const = 0;
		virtual void on_touch_move(uint32_t point, int x, int y) const = 0;
		virtual void on_touch_up(uint32_t point, int x, int y) const = 0;
		virtual void on_touch_cancel(uint32_t point) const = 0;

	protected:
		~WindowNotify() = default;
	};

	// System/CSS choices for the client area. Appearance follows the platform's
	// cursor theme; these are choices, not custom images or glyph labels.
	enum class CursorShape
	{
		arrow,
		hand,
		text,
		crosshair,
		move,
		not_allowed,
	};

	// What the window needs to exist. The names are ApplicationOptions' names
	// on purpose: this is the subset of them a window can act on, and nothing
	// about their meaning changes on the way across.
	struct WindowOptions
	{
		// Unique per process, so a game that ever opens two windows needs two.
		// A browser has neither a window class nor a title of the game's - the
		// page owns both - so neither is read there.
		std::wstring window_class_name = L"LabradorWindowClass";
		// Native construction refuses embedded NUL rather than truncating text.
		std::wstring window_title = L"Labrador";

		// CLIENT pixels - the area the game draws into, not the outer rect.
		// Turning one into the other is this class's job and nobody else's,
		// at the DPI its frame is drawn at, which under per-monitor awareness
		// v2 is the window's own, and a DPI change keeps it.
		Vector2I client_size;

		bool fullscreen = false;

		// Whether the window is shown at all. A hidden window still has a
		// client area, a device still draws into it and its messages still
		// arrive, which is what a smoke test or a capture tool wants: a whole
		// shell that puts nothing on screen and takes no focus. The engine
		// never shows a window created hidden; a window shown by other means is
		// outside this contract. A browser shows whatever the page shows, so it
		// is not read there.
		bool visible = true;

		// The pointer over the client area: whether it is drawn, and whether
		// it is kept inside (Window::set_cursor_visible, set_cursor_confined).
		bool cursor_visible = true;
		bool cursor_confined = false;

		int min_window_width = 320;
		int min_window_height = 200;

		// Optional named icon resource in the process executable, not a file
		// path or a resource in the engine's module. On Windows (both Win32
		// and SDL3 window backends) a requested name must be nonempty, contain
		// no NUL and load successfully, or construction throws
		// std::invalid_argument for an empty/NUL name or std::runtime_error
		// naming a failed lookup. Unset looks for IDI_ICON and permits its
		// absence. Handles are shared from LoadIconW for the process lifetime;
		// the Window does not destroy them. On Linux, macOS (SDL3), and
		// browser builds the name is validated (on SDL3) and otherwise ignored.
		std::optional<std::wstring> window_icon_resource = std::nullopt;

		// No explicit choice keeps the native arrow or the page's existing
		// canvas cursor. Visibility and confinement are independent of shape.
		std::optional<CursorShape> cursor_shape = std::nullopt;
	};

	// The platform's window: a Win32 window on Windows (engine/app/win32/), an
	// SDL3 window on Linux/macOS and opt-in Windows (engine/app/sdl3/), or the
	// page's canvas in a browser (engine/app/web/). Exactly one is compiled,
	// selected by LABRADOR_WINDOW_BACKEND.
	//
	// THIS HEADER IS NEUTRAL AND THE PLATFORM IS BEHIND Impl, which is the
	// shape GamepadReader and ThreadPool have and for a reason that is not
	// taste: application.h includes this file, and check_engine_includes.cmake
	// fails the build for any file outside a platform folder that includes a
	// header inside one. A window.h in app/win32/ would make application.h a
	// platform header. What the pointer costs is one hop on a path that runs
	// once per message.
	//
	// WHAT IS DELIBERATELY NOT HERE: the handlers themselves. They stay on
	// Application and arrive through WindowNotify, because message translation
	// lives here and what a message means does not.
	//
	// Nothing forces it. No handler here ends below the seam, so a Window
	// taking these messages would not have to include a backend - which makes
	// this a judgement about layering and nothing else: the better reason to
	// keep them where they are, and a worse one to move them.
	class Window
	{
	public:
		// Creates the window, or takes the page's canvas, and shows it.
		// Throws std::runtime_error naming the step that failed (T6).
		//
		// `notify` is taken here rather than set afterwards, and that is a
		// contract rather than a preference: the first size report arrives
		// before this constructor returns, and it is load-bearing - it is what
		// corrects the caller to the client size the window really got. On
		// Windows that is the WM_SIZE ShowWindow fires, and it matters most
		// going full screen at launch, where the monitor decides the size and
		// nothing here knows it. In a browser it is the canvas, measured here,
		// because the page laid it out and nothing here chose its size. A
		// notify set after construction would miss it, and the owner would
		// never learn the size it got. A canvas that does not have the
		// keyboard when it is taken says so here too, with on_keyboard_lost,
		// and a full-screen request refused on the spot with
		// on_fullscreen_changed.
		//
		// A WINDOW CREATED HIDDEN IS THE EXCEPTION ON WINDOWS, because it is
		// never shown. A full-screen one reports the size it asked for, not
		// the monitor's, and a windowed one makes no report at all. Either has
		// the client size it asked for, unless that is below the smallest
		// window the system allows.
		//
		// A handler that throws during construction ends it: what was made
		// is taken down and the handler's exception comes out of this call.
		Window(const WindowOptions& options, WindowNotify* notify);

		// Takes down what the constructor made, on every path out - not only
		// the one where the loop ended.
		//
		// THE LOOP IS NOT THE ONLY WAY OUT of the scope that owns a Window.
		// create_device throwing, a manifest that does not open, a state's
		// update() throwing out of tick(): each unwinds the owner while the
		// window still exists, and a window left behind would go on calling
		// into an object that is gone.
		//
		// `notify` is never called from in here. Whatever the platform says
		// while the window is taken down arrives after the owner has started
		// destroying itself - in Application's case with the renderer and the
		// input devices already gone - so none of it is forwarded, and nothing
		// is left queued that would end a message loop run afterwards.
		~Window();

		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;

		// The native window, as Renderer::create_device takes it: an HWND on
		// Windows with the default win32 window backend, an SDL_Window* when
		// built with LABRADOR_WINDOW_BACKEND=sdl3 (default on Linux/macOS and
		// opt-in on Windows), and in a browser the canvas's event target as
		// Emscripten's html5 functions name it, which is a C string.
		//
		// Null once the window is gone, whether close() took it or the user
		// did. Nothing that reaches a stale handle is a valid call, and a
		// caller holding one after run() has returned would be making one.
		void* handle() const;

		// Call on the window's owning thread. Queries its current monitor and
		// mode on each call, so moves and mode-only changes leave no cached rate.
		// Desktop backends (win32 and sdl3) select the largest monitor
		// intersection, or the nearest monitor when outside all displays.
		// Closed/windowless queries return unknown; browser builds populate
		// content_scale from devicePixelRatio while leaving monitor_id and
		// nominal_refresh_hz unknown. A mode lookup
		// failure can retain the logical monitor id while leaving its nominal
		// refresh unknown. A native null renderer still has its real desktop
		// window's metadata.
		// This is nominal configuration, never measured pacing or scan-out.
		WindowDisplayInfo display_info() const;

		// The process exit code, valid once pump_until_quit has returned.
		int exit_code() const;

		// Runs the frame loop until the window closes, calling notify->tick()
		// once per frame.
		//
		// Browser hosts supply Module.canvas before starting the game and
		// keep it attached until the game quits. Removing it does not stop
		// frames, release the WebGL2 context or unregister window listeners.
		// Optional page callbacks are Module.onQuit(), Module.onError(message),
		// Module.onContextLost() and Module.onContextRestored(). See the
		// browser guide's page contract section (docs/guides/browser/)
		// for their arguments, timing and the canvas's lifetime.
		//
		// On desktop: one message/event if one is waiting, and otherwise
		// tick(). Ticking only on an empty queue is the loop, not an
		// implementation detail of it - draining the queue first is a
		// defensible design and a different one, and it changes frame pacing.
		// An exception out of tick() or out of a handler comes out of this
		// call. A handler's is caught where its message arrived, however it
		// arrived - from this loop, sent by a call below such as resize_client,
		// or dispatched by the system's own loop while the player drags the
		// window - and the
		// window is closed there, with no further tick and no notify call
		// after it. The loop then ends and that exception is rethrown here,
		// even if the tick it interrupted throws again on the way out.
		//
		// WHILE THE WINDOW IS MINIMISED THE LOOP WAITS, where otherwise it
		// never does. On an empty queue it calls tick_minimized() in place
		// of tick(), then sleeps until a message arrives or the time that
		// call answered has passed, whichever is first, and never longer
		// than a second. A message therefore still wakes it at once, and an
		// owner that answers the time to its next fixed step keeps its
		// steps at their rate. Minimised is the window's state, not
		// WindowOptions::visible: a window created hidden is not minimised,
		// and its loop runs as a shown one's does.
		//
		// IN A BROWSER THIS CALL DOES NOT RETURN, and the stack below it does
		// not survive it. The loop is the browser's: tick() runs once per
		// animation frame, after control has gone back to the page, and
		// Emscripten gets there by throwing through every frame between here
		// and main - which runs their destructors before the first tick. So
		// nothing tick() reaches may live on that stack; Application::run says
		// what that means for a game. And with no caller left to throw to, an
		// exception out of tick() or out of a handler ends the loop the way
		// close() does and is reported instead: to stderr, and to the page's
		// Module.onError if it supplied one.
		void pump_until_quit();

		// Ends the loop without asking on_close_requested(). A game asking to
		// exit does not need to know which platform it is on.
		//
		// On desktop it hides the window, releases capture/confinement/text
		// input, stops delivering events, returns nullptr from handle(), and
		// ends the pump; the native OS handle stays alive until ~Window() so
		// Application tears down StateContext and Renderer before the native
		// window handle is destroyed. In a browser it cancels the frame loop,
		// stops listening to the canvas and calls the page's Module.onQuit if
		// it supplied one, because the page is what decides what a finished
		// game looks like. A second call, or a call after the window has
		// already closed, does nothing.
		//
		// The same holds for every call below: once the window has closed -
		// by close(), by the player, or by an exception it caught - each of
		// them does nothing and reports nothing to notify.
		void close();

		// Changes the native caption without showing, activating or resizing the
		// window. Call on its creating thread. Empty text clears the caption;
		// embedded NUL throws std::invalid_argument instead of truncating it.
		// A failed native call throws std::runtime_error. A caught window-handler
		// exception is rethrown after the native call unwinds. After close this
		// is a no-op.
		// In a browser this does nothing: the host owns document.title.
		void set_title(const std::wstring& title);

		// Resizes so `client_size` pixels are left to draw into, under
		// whatever frame the window is currently wearing, and reports what it
		// actually got - a size past the monitor's comes back clamped.
		// On desktop this does not show or activate the window.
		//
		// In a browser the page lays the canvas out and the drawing buffer
		// follows that box, so there is nothing to ask for. The report is
		// still made, of the size the canvas already has, because it is the
		// report that corrects the caller (Application::set_resolution).
		void resize_client(const Vector2I& client_size);

		// Borderless and monitor-sized, and back again at `client_size`.
		//
		// On desktop a hidden window stays hidden and inactive through both,
		// and is given the size a shown one would be, or std::runtime_error is
		// thrown if the size of its monitor cannot be read.
		//
		// In a browser, the Fullscreen API on the canvas. A request without
		// transient user activation waits for the next eligible input event.
		// The browser has the last word - it may refuse, and the player may leave
		// with Escape - and on_fullscreen_changed reports what it decided.
		// An asynchronous refusal is reported from a later frame and leaves
		// the game running. Leaving or closing cancels this window's deferred
		// entry request. Owned Promise settlement cannot notify its owner after
		// closure. The current window still observes platform fullscreen events,
		// which carry no request identity.
		// A page owns rejection handling for requests it makes itself.
		void enter_fullscreen();
		void leave_fullscreen(const Vector2I& client_size);

		// Whether the pointer is drawn while it is over the client area. A
		// game played with a pad hides it. The mouse is read either way: a
		// hidden pointer still moves, clicks and reports where it is.
		//
		// Over anything else - the frame, the caption, the rest of a page -
		// the pointer is the platform's. On desktop a change shows at once if
		// the pointer is over the client area; in a browser it is the
		// canvas's CSS cursor.
		void set_cursor_visible(bool visible);

		// Selects a system cursor over the native client area or a temporary
		// canvas-only CSS cursor. std::nullopt restores the native arrow or the page's
		// prior inline cursor value and priority. It never changes visibility,
		// confinement, focus, the window frame or other page elements.
		//
		// The answer is the last accepted choice, initially the option above,
		// not a query of the physical pointer or the computed page style. Hide
		// and show retain it. A closed window ignores setters, retaining its
		// last choice. Invalid enumerators throw std::invalid_argument before
		// changing a live window. Call on the window's owning thread.
		void set_cursor_shape(std::optional<CursorShape> shape);
		std::optional<CursorShape> cursor_shape() const;

		// Whether the pointer is kept inside the client area.
		//
		// On desktop the pointer is clipped to the client area while the
		// window is active, shown and not minimised, and released while it is
		// not and while the player moves or sizes it, so the frame and
		// Alt+Tab are never trapped. The clip follows the client area through
		// a move, a resize and full screen.
		//
		// A BROWSER CANNOT CONFINE A POINTER, only lock it, which hides it and
		// reports motion rather than a position. That is another mode with
		// another contract, so this does nothing there.
		void set_cursor_confined(bool confined);

		// Application calls this before polling input. Direct Window owners
		// do the same before their own poll. Native labels refresh at first
		// use, layout change and activation; unchanged layouts are cached.
		// Browser labels arrive only from observed unmodified canvas events,
		// so this does nothing there. No layout or permission is changed.
		void refresh_key_labels();

	private:
		friend class Application;
		friend struct ApplicationOptions;

		static void validate_cursor_shape(std::optional<CursorShape> shape);

		// Application keeps a native window hidden until end_frame succeeds.
		// Direct Window owners retain the constructor's immediate-show contract;
		// browser visibility belongs to the page in either case.
		Window(const WindowOptions& options, WindowNotify* notify, bool defer_show);
		void prepare_frame();
		void frame_completed();

		// Declared here and defined once per platform, so the platform's
		// types stay in the translation unit that calls them. The platform
		// holds Impl's address for the window's whole life - as the window's
		// user data on Windows, as every html5 callback's in a browser - which
		// is why a Window is neither copied nor moved.
		struct Impl;
		std::unique_ptr<Impl> impl_;
	};
}
