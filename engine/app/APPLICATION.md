# The application shell

Why [`application.h`](application.h) has the shape it does. That file states
what a game can rely on; this one holds the reasons that outgrew a declaration,
cited from it by section number.

It sits beside the code for the reason [`SEAM.md`](../render/SEAM.md) does: a
reader in this folder should trip over it. **It changes by amendment in the same
commit as the change that fights it.**

---

## 1. Threads come from the machine, views from the layout

`default_thread_count` answers how many logical processors the machine reports,
and it sizes the thread pool and nothing else. Other platform queries have
independent purposes: the executable's location (`content_root.h`) and the
animation preference (`motion_preference.h`). One constant answering for the
pool, the renderer's view
capacity and the partition count would conflate three different things.

**The pool's ceiling is a property of the machine**, so `max_threads` defaults
to what the machine reports rather than to a number written in the header. A
fan-out wider than the box has hardware for is slower than not fanning out at
all, and the box least able to absorb that mistake is the one this engine most
wants to run on: a fixed sixteen would make four tasks plus a blocked submitter
out of a four-view frame on a two-core part.

**`view_capacity` is a property of the layout.** Taking it from a thread count
is not merely untidy: every view costs the backend's per-view recording state
(`engine/render/SEAM.md`), built eagerly at `create_device` and rebuilt after
every device restore, whether or not a frame ever uses it. A sixteen-thread
default would build sixteen of them to draw one pane, out of the same memory
the game runs in.

`ApplicationOptions::validate` refuses a zero in either count, and in
`target_fps`, before a window opens. `max_threads` reaches `Partitioner` as a
divisor on every frame of every view and `target_fps` reaches `StepTimer` as
one, so a zero would be a hang or a crash on the first frame. `view_capacity`
is the same shape: `create_device` throws below one, and throwing in `validate`
instead names the field rather than the parameter.

## 2. The layout size follows the window

`on_window_size_changed` re-points `ResolutionManager` at the new client size
before the renderer resizes its back buffer, whichever way the size changed:
`set_resolution`, `set_fullscreen`, or a user dragging an edge.

Without that, neither holds. On Win32, a `set_fullscreen` that restyles to
`WS_POPUP` and shows maximised while the resolution manager still reports the
last requested preset has `ViewportManager` lay out every viewport and divider
for 1280x720 inside a 1440p back buffer, and the game renders into the top-left
corner of its own window with the rest cleared black. A dragged window edge is
the same door.

Application creates a native window without showing it. A requested full-screen
window is sized to its monitor while hidden, and the actual client size reaches
the layout before device creation. A launcher-requested maximized window is
also sized while hidden, retaining its ordinary restore placement. Its captured
startup command is applied explicitly at reveal, because preparing placement
can consume the platform's initial show handling. Pending maximized geometry
is checked again before the first draw, after any initial-state full-screen or
resolution changes. After the first successful `end_frame`, the
window performs its initial show (with the normal STARTUPINFO contract on Win32). An
explicitly hidden window never makes that call, even if the launcher requested
a visible window. The class has no background brush to erase rendered content
during reveal or subsequent sizing. Direct owners of `Window` retain its public
constructor's immediate-show contract; deferred reveal is private to the shell.

## 3. Why the state stack is drained first

The services are borrowed by the states, and `application.h` says the
Application outlives the states it runs. That is true because `~Application`
calls `StateContext::clear()` as its first statement. The states live in the
`StateContext` base and every service is a member, so member destruction would
otherwise run first and each service would be gone by the time the states
holding it were destroyed. That first statement is the whole of what makes a
state safe to release a service in its destructor.

The tidier arrangement is for `StateContext` to be a member declared last rather
than a base, so that the ordering needs no first statement. It is not taken
because it removes `push`, `pop`, `transition_to` and `depth` from every
`Application*`, and PHILOSOPHY batches source breaks. `~StateContext` is virtual
only because it is inherited from.

## 4. Why the members are declared in the order they are

**The COM apartment before everything.** On Windows `initialize()` opens a
COM apartment on its thread when none is already active (tolerating
`RPC_E_CHANGED_MODE` if the thread already joined an apartment, without calling
`CoUninitialize` in that case). Closing it with `CoUninitialize` in the
destructor's body would close it before any member had been destroyed, with
other Windows services still alive. It is a member declared first instead, so its
destructor runs after every other member's.

**The audio device first among the services.** What order the audio objects die in is not the
shell's business, which is what the audio seam bought. Each backend keeps its
own lifetime rule inside its own folder (`engine/audio/sdl3/`,
`engine/audio/webaudio/` or `engine/audio/null/`), where another backend can have
a different one without the shell learning it. All the shell has to know is that
the device owns what was opened against it, so it dies last.

**The texture table before the renderer.** The table holds whatever a backend
calls a texture, and on a backend that owns its own synchronisation that is a
resource the GPU may still be reading — such as a `VkImage` on Vulkan — whose
only wait is in `~Renderer::Impl`. Declared the other way round, which is the
order they are created in, every texture would be released ahead of that wait on
every normal exit, and only those backends would show it. `render_resources.h`
states it as a term of the render seam.

## 5. Why the window callbacks stay on Application

They stay on `Application` rather than moving into `Window` with the rest of
the platform window code, and that is a choice about layering rather than a
constraint: nothing below the seam needs telling. Publishing a `Renderer::display_changed()`
would free them, at the price of a permanent seam method serving a call that
changes nothing.

`set_input_focus` tells the keyboard and the mouse together, because every
reason to tell one is a reason to tell the other. `settle_presence`, the two
keyboard handlers and `initialize` call it, and the alternative is the same pair
of lines written four times.

## 6. Presence as three facts

The platforms do not agree on which of foreground, shown and has-keyboard
arrive together, so the shell keeps them as three facts and the services follow
from them rather than from whichever message came last. The player is here when
the window is in the foreground and shown: the pads are read and the stack is
told it is active. The keyboard and the mouse need that and the keyboard as
well. So a tab shown again while the canvas does not have the keyboard gives
the pads back and not the keys, and a click beside a canvas takes the keys and
not the pads.

The reader normally uses the configured platform backend. An explicit
`ApplicationOptions::scripted_gamepad_source` lets a fixture run the same
`Gamepads` and shell presence path with copied snapshots and recorded output,
without constructing or calling that backend. The shell owns its reader and
`Gamepads`, but borrows the source: the source outlives the Application,
including cleanup after browser closure and destruction. Presence suspends
and resumes either source through the same reader methods. The source owns
its clock and bounded records, so a fixture controls expiry and inspects
teardown after the Application is gone.

## 7. A browser quit releases what the destructor would

On native platforms, `run()` returns, `main` returns and `~Application` releases the
states and every service. In a browser `run()` never returns and the
Application is a static, so nothing runs its destructor. Stopping the loop is
not enough. The Web Audio device's capture-phase gesture listeners on the
page's `window` keep the whole module reachable, and with it the device's
`AudioContext`, the WebGL context and the module's heap. A page that offers
another game would hold one of each per finished game. Measured on
LineSweeper's packaged page, that is 17 MB and one context per game, and Chrome
starts losing the oldest context at the seventeenth.

So the web window calls `WindowNotify::on_closed` on a task after it closes,
once the update or handler that closed it has unwound, and `Application` does
the destructor's work there: `clear()` first (§3), then the services in reverse
declaration order (§4). The page is told first, synchronously, so its callbacks
keep their timing. The window itself is kept. It made the call, it is closed
and it listens to nothing.

A native window never calls the hook, because its owner is destroyed on the
normal path. An exception the window catches from a frame or a handler
releases the same way, as one leaving `main` does on native platforms. A startup
exception that the entry point catches itself and reports through
`Module.onError` is not released. The window never closed, so the instance
keeps what `initialize()` built until the page drops it, and a page offering
another try loses that canvas's context itself.

## 8. A minimised window is stepped, not drawn

The native loop ticks whenever its queue is empty and waits for nothing: the
present is what paces it. A minimised window has no present to wait on, so
left to itself the same loop runs thousands of frames a second into no area,
each one asking a backend what presenting into nothing means. Measured once,
on Vulkan, that is 8,429 frames in about 3.3 seconds
([the Vulkan entry in the review index](../../docs/review/INDEX.md)).

While the window is minimised the loop calls `WindowNotify::tick_minimized` in
place of `tick`, and then sleeps until a message arrives or the time that call
answered has passed. `Application` answers it by running the fixed steps the
clock owes, drawing nothing, and returning the time until the next step is
due.

**The steps go on, at their rate.** `engine/core/state.h` publishes that a
state not told of the background keeps being updated, and
`engine/audio/audio_device.h` that a game's updates go on while it is
minimised, so stopping them would be a different contract and the owner's
decision. A sleep ends when the system's timer says, which can be late by a
step or more; the clock then owes those steps and the next tick runs them
together.
The count is kept and the instants are not. `minimized_wait` in
`frame_timer.h` never answers more than 50 ms, because `StepTimer` forgives at
most a tenth of a second between two ticks and drops the rest: a longer sleep
would cost a slow step its time.

**The gate is the window's minimised state, not whether it is shown.** A window
created hidden (`ApplicationOptions::visible`) is what a smoke test and a
capture tool run under, and both draw. The native window reads the state it
tracks (from `WM_SIZE` on Win32, or SDL window events under SDL3), so a test
minimises a hidden window with that event alone. `shown_` (§6) is not the gate either: it is also false through a power
suspend, and in a browser it follows the page, where the frame loop is the
browser's and already stops for a hidden tab.

**Why the window asks and the owner answers.** The loop is the window's and
the clock is the owner's. A wait in `Application` would need a platform wait call above
the seam; a step length in `Window` would give it a clock. One call that
returns a duration keeps each where it was. An owner that does not override it
gets `tick` and no wait.

**Coming back.** The restore arrives as `on_resuming`, which already resets the
clock, so what was held toward the next step is dropped and no catch-up runs.
No frame is published while minimised, so `frame_timings` stands still and the
first frame back has no interval.

## 9. A close request is distinct from final shutdown

The native window receives the player's X, Alt+F4 and system-menu Close (e.g.,
`WM_CLOSE` on Win32 or `SDL_EVENT_WINDOW_CLOSE_REQUESTED` under SDL3). It asks
`WindowNotify::on_close_requested`; `Application` asks its
top state through `StateContext::notify_close_requested`. True closes the
window immediately and false leaves it running. Defaults at both seams allow
closure, including an application with no states. The state owns any question
or saving policy; the minimal template pushes its existing confirmation and
keeps it open across repeated close requests.

The state context defers pushes, pops and transitions until the handler
returns, preserving its state and captured data through the call. Requests
afterward ask the new top. Recursive requests during a handler or the
context's operation drain are ignored, so pumping messages inside a callback
cannot ask that callback again. A handler that throws follows the native
window's ordinary stored-exception route. Owners outlive their callbacks;
tearing down an Application from inside one is outside that lifetime contract.

`Application::quit`, `Window::close` and destruction are final paths and do
not ask. A handler may use final quit itself; the window checks that its
handle still exists before applying an allowed request. State destruction
retains its existing top-down order and delivers no result callbacks.

This contract covers native close requests. Browser tab closure and
navigation, session shutdown and forced process termination cannot be vetoed
through it. The browser's in-game quit and deferred release of states and
services remain section 7's path, with no unload handler added.
