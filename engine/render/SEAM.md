# The renderer seam

Why [`renderer.h`](renderer.h) has the shape it does. That file states the
contract a **caller** is held to; this one states what a **backend** is, what it
may never decide, and what holds the four to one another.

It sits here rather than in `docs/design/` because those documents are written
in the present tense of the target and deliberately say nothing about the
current codebase, and all of this is about the current codebase. It is beside
the code for the same reason a backend's `backend.h` is: a reader in this folder
should trip over it.

**It changes by amendment in the same commit as the change that fights it.**
That is the rule `docs/design/` keeps, and prose one directory away from its
subject needs it more, not less — the twenty-eight claims in
`docs/review/backend-equivalence/DRIFT.md` *(archived at tag `archive/reviews-2026`)* were believed to be a live list for
nine months and were not.

---

## 1. What the seam is for

Two things, and only two: **headless tests**, and **an eventual second
platform**. Before this file, nine of the engine's translation units were
untestable on one include — `<SpriteBatch.h>` at the top of
`engine/core/game_object.h` — which is why `tests/` had an assets, a core, a
math, a collision and a ui folder and no render one.

Neither purpose needs two backends live in one process. That is the whole
justification for the next section.

**Both purposes are filled, and neither is a claim any more.** `gl/` is OpenGL
3.3 core on Windows and WebGL2 in a browser, and passes `RenderPixelTests`
against the same golden set on both - in a browser as a page in headless
Chrome; `null/` has no graphics API
at all and records what it was asked to draw, which is what lets a test assert
which sprites a frame submitted on a machine with no driver. Writing either
changed nothing above the seam.

**And a third nobody had written down**, which explicit-synchronisation APIs
(`vulkan/`, and historically the retired `d3d12/` backend) are the answer to.
Every earlier API behind this seam hid the CPU/GPU boundary: D3D11 renames a
mapped buffer for you and tracks what is still in flight, OpenGL's driver does
the same, and the null backend has no GPU to be out of step with. So nothing had
ever asked whether these methods still describe a frame when the *engine* owns
the fence — when a command buffer or allocator may not be reused until the GPU
says so, a vertex page written this frame is still being read next frame, and a
texture upload is a copy somebody has to wait for.

They do, and not one signature moved. What explicit synchronisation adds lives
inside the backend's `begin_frame`, waiting before anything resets a frame's
GPU memory, which no caller can see.

## 2. Concrete class, not an abstract base

`Renderer` is a class with one implementation chosen at build time, not an
interface with a vtable.

- **T8.** A customisation point that taxes the frame loop is a customisation
  point that goes. A virtual `draw_sprite` is that tax in the module that draws
  thousands of sprites per frame, and it is a *new* tax: the per-sprite cost is
  one out-of-line call that builds four vertices and appends them to a batch,
  and a direct call through this seam is the same shape. An indirect branch
  through a vtable, in that loop, is not.
- **T5.** A compile-time choice fails at link, not at run time. Asking for a
  backend that was not built is a missing symbol.
- If a real client ever needs runtime selection, promoting a concrete class to
  an interface is mechanical and no call site changes. That option is held, not
  spent — the same escalation ARCHITECTURE.md describes under *Modules*.

## 3. How one header serves four backends

`Renderer` holds a pimpl and `DrawList` holds a raw pointer to per-view state
the backend owns; each backend defines `Renderer::Impl` and `DrawList::View` in
its own translation unit under `engine/render/<backend>/`. `DrawList` stays
trivially copyable, so passing one costs nothing, and the per-draw cost is a
single out-of-line call.

**What is deliberately absent** from `renderer.h`: no `ID3D11*` type, no
`DirectX::` type, no batch object, no sampler-state pointer, no device accessor.
Creating a texture from a file is a resource factory's job, not a renderer's,
and `RenderResources` already speaks in handles — so only the handle's payload
type changes when the backend does.

`Renderer::device_info()` is a diagnostic description, not the missing device
accessor. It reports which implementation `create_device` actually selected in
backend-neutral strings, IDs and a hardware/software/null classification; it
hands out no graphics object and enables no capability branch. The distinction
is load-bearing for an absolute hardware measurement: enumerating the adapters a
machine owns does not establish which one rendered the measured frame, while a
pointer to that adapter would undo this section's boundary to answer the same
question.

`Renderer::texture_dimension_limit()` is the narrow capability query for
texture admission: the selected API device's maximum 2D width or height in
texels, unavailable before creation, during loss/restoration, and on null.
D3D11 derives it from the selected feature level, GL queries
`GL_MAX_TEXTURE_SIZE`, and Vulkan queries the selected physical device's
`maxImageDimension2D`. Each restored device refreshes
the value before notifying the shell. The query neither guarantees an allocation
nor replaces per-format checks or the readers' independent safety bounds.

`software` in that classification means the API, or the engine's list of known
CPU rasterisers, says the device is one; `hardware` means neither did, which is
not proof of a GPU. Direct3D 11 uses `dxgi_device_kind.h`, which takes plain
values so `RenderTests` runs it in every configuration: DXGI's software flag,
or the Basic Render Driver's vendor and device numbers or name, make `software`.
Normal Direct3D hardware selection
uses that same evidence, so ordinary Release refuses known software even
without the flag. Debug retains hardware-first selection and WARP fallback.
The explicit `LABRADOR_D3D_SOFTWARE_TEST` build option forces WARP for software
qualification; it does not change the reported kind or hardware floor.

The same record names the configured presentation mode. Direct3D 11 requests
sync interval one, Vulkan selects FIFO, and OpenGL on its WGL context
explicitly requests swap interval one through `WGL_EXT_swap_control`. That WGL
extension is required there: device creation throws if it is absent or the
setter fails, rather than inheriting an unreported driver default. OpenGL
records the setter's request and `wglGetSwapIntervalEXT`'s answer separately;
on its SDL3 desktop context it requests and queries swap interval through
`SDL_GL_SetSwapInterval` and `SDL_GL_GetSwapInterval`, reporting `std::nullopt`
for the interval if the query fails. Direct3D 11 has no corresponding query and
its reported interval is absent. The null backend reports `none`, with no
intervals. The same GL backend on its browser context reports
`browser_animation_frame`, with no intervals: WebGL offers no interval to
request or read back, and the browser presents at a rate it chooses. These are
API configuration records, not a claim that a compositor or virtual display
obeyed them, and no value measures scan-out.

DirectXTK is no longer used anywhere in the engine (`v0.5.0` replaced desktop
audio and gamepad reading with SDL3).

## 4. The shape of a backend

Three translation units every backend has — `renderer.cpp`,
`render_resources.cpp` and `texture_factory.cpp` — plus whatever it needs to
build its shader, plus the part of its API that is not about drawing. Only
`null/` stops at three. `d3d11/` and `vulkan/` each add
`device_resources.cpp`. `gl/` adds one context file per platform it reaches —
`wgl_context.cpp` on Windows (default), `sdl_context.cpp` under
`LABRADOR_WINDOW_BACKEND=sdl3` (default on Linux/macOS, opt-in on Windows),
and `web_context.cpp` in a browser — and a build compiles exactly one of them
(docs/port/web.md, D1). All of them are the same kind of file — the part of an
API that is not about drawing.

A backend may also split out private owners of API objects whose lifetime its
renderer still coordinates — such as `d3d11/sprite_pipeline.{h,cpp}`,
`d3d11/post_stage.{h,cpp}`, and `vulkan/pipelines.{h,cpp}`. Such an owner is a
file of the backend, behind the same include wall, and changes nothing at this
seam.

**The third file is where they diverge most**, and is the honest measure of what
a port owes for content. It turns already-decoded bytes into a texture, and how
much code that takes is **inversely proportional to how much the API will accept
unchanged**. Stated as an ordering and not as line counts, which nothing checks
and which read as authoritative long after they stop being true.

`null/` is shortest: it stores the bytes and stops. Then `d3d11/`, handed them
and copying them itself; then `gl/`; **`vulkan/` is the longest**: it takes the
engine's tightly packed bytes, and nothing in that API owns anything — an
allocation to bind to the image, a memory type chosen for it by hand, and a
handler putting all three back on every path that can throw, because there is no
`ComPtr`.

Path-building and file-reading are in `engine/render/resource_factory.cpp`,
written once for everybody. **So is decoding a block-compressed texture to
pixels**, in `engine/render/block_decode.cpp`, for a device that cannot sample
BC1-BC3: `gl/` calls it on a context without S3TC, which is most phones'
browsers, and uploads what it returns as it would an uncompressed file. What
that backend adds is the choice, made per context; how each interpolated texel
rounds is the engine's, so every device that falls back draws the same pixels.
The other backends take the blocks or refuse them by name.

Four smaller pieces with no API in them are shared the same way. The argument
checks `renderer.h` states for `create_device`, `device_info`,
`set_view_count` and `view` are in [`renderer_checks.h`](renderer_checks.h), so
a caller's mistake gets one exception and one message in every configuration.
The index list a backend's index buffer is built from is `quad_indices` in
[`sprite_geometry.h`](sprite_geometry.h), beside the corner order it encodes,
and the four numbers each backend's vertex shader multiplies by are
`pixels_to_clip` there too; what a backend owns is where it puts them.
A format's name in a refusal is `format_name` in
[`texture_format.h`](texture_format.h). Each is a plain function a backend
calls, not a base class it overrides.

Startup absence is a semantic decision at a backend's explicit requirement
refusal, represented by `RenderDeviceUnavailable` in
[`device_unavailable.h`](device_unavailable.h). It remains a
`std::runtime_error` and retains the native reason. A blanket catch around
device construction would also absorb authored shaders and unrelated API
failures, so each qualifying branch assigns the category. Shared Direct3D
and Vulkan recreation paths distinguish the initial call from automatic
device-loss recovery; that recovery keeps its own failure contract.
Browser context refusal can be ambiguous with caller-owned canvas state;
only a missing WebGL2 API is a proven capability absence. An otherwise
unclassified null context preserves its browser diagnostic as an ordinary
runtime error. The category is not an exhaustive browser-availability test.

**The second file is where they diverge least.** `render_resources.cpp` is a
constructor, a destructor, two moves, `resolve_texture`, `release_texture`,
`texture_size`, `is_render_target` and `release_device_resources`. The rest is
`engine/render/render_resources.cpp` — a shared file with a backend sibling's
name and no backend in it — because two of the three resource tables hold engine
data and only the third was ever hiding anything.

**The shader is not a backend's at all.** `engine/render/sprite.hlsl` is one
file compiled twice (for D3D11 and Vulkan), at a profile each backend picks and
into a byte array each keeps to itself, because the source is character for
character the same and a second copy of it could silently disagree with the
first. What a backend owns is the profile and how it binds `b0` — a constant
buffer on D3D11, a uniform buffer at a shifted descriptor binding on Vulkan.
**One difference reaches the shader**: the declaration order of `VertexIn`'s
three members is an ABI term on the Vulkan backend, because `dxc` assigns SPIR-V
locations in declaration order and a Vulkan pipeline binds attributes by number
rather than by semantic. D3D11 goes through `fxc` into DXBC and Vulkan goes
through the Vulkan SDK's `dxc` into SPIR-V — a second compiler for one unchanged
source, not a second source.

**The post stage's frame is the second shared source, by the same rule.**
`engine/render/post_frame.hlsli` declares every register a material may use,
the full-screen triangle and both entry points; a material in
`engine/render/materials/` is one function in it. The same two backends
compile it — at `4_0` on D3D11, whose sprite profile has no `SV_VertexID`, and
`6_0` on Vulkan, where its own descriptor shifts put `b0`, `t0`, `s0` and `s1`
at bindings 0, 1, 5 and 6 — and GL carries a hand transliteration in
`gl/post_shader.h` under the same by-eye rule as the sprite pair.
[docs/effects.md](../../docs/effects.md) is the design.

Game-authored materials use that same frame and the backend's existing
full-screen vertex shader. `labrador_add_material` compiles one HLSL pixel
function, translating its SPIR-V through spirv-cross for GL and WebGL2,
and embeds the result in a `MaterialSource`. There is no runtime HLSL compiler.
`Renderer::add_material` copies the bytes outside a frame after device
creation, builds the backend pipeline, and returns a renderer-owned
`MaterialHandle`. Sources survive a device or context loss so the backend can
rebuild those pipelines; callers keep their handles and values. A source's
kind must match the configured backend, and empty GPU bytes or an invalid handle
is refused rather than silently drawing identity. Null keeps the same source,
handle and parameter contract while recording the selected material.

## 5. What is on which side of the line

**Nothing a backend does decides where a pixel goes.** Every decision that shows
on screen is the engine's: which glyph goes where ([`font.h`](font.h)), what a
`.dds` and a `.spritefont` say ([`dds_file.h`](dds_file.h),
[`sprite_font_file.h`](sprite_font_file.h)), and where a sprite's four corners
land and what they sample ([`sprite_geometry.h`](sprite_geometry.h)).

What a backend supplies is a device, a texture from bytes, a vertex buffer, a
shader that multiplies each vertex by one constant, and the states that make the
blend premultiplied. **The premultiplied blend governs draw lists; a post pass
replaces.** With a chain set, a backend also supplies a scene target the size
and format of the back buffer and one full-screen pass with blending off — and
where that pass samples is still the engine's: a material reads only through the
frame's helpers, and the one backend term that reaches them, GL storing its
scene bottom row first, arrives as a sign in `frame_terms`. That is what lets the three backends with a rasteriser pass
the same assertions — and what makes the file asserting them say "the renderer",
never "this renderer".

The one term a backend still decides is **where a pane sits in the buffer**, and
the three answers are the map of the folder: Direct3D measures down from the
top, GL up from the bottom, and Vulkan hands the rasteriser a negative viewport
height so that one shader serves all three.

## 6. Terms `renderer.h` defers here

### Why the camera is on the `DrawList`

Every drawable used to take one and do the conversion itself, and the whole of
that conversion was nine lines across three files — every other `draw()` in the
engine carried a `Camera` parameter only to hand it down. Twenty override sites
lost a parameter.

The list's camera and viewport are readable as well as settable —
`DrawList::camera()` and `DrawList::viewport()` — because a drawable whose
output depends on the view, such as a minimum stroke or detail chosen by zoom,
needs at draw time the number the scene's cull already gets, and without a
reader it can only get it by copying the per-view walk `Scene` says must not be
copied. A reader rather than a parameter to `draw()`: a parameter would break
every override and pass a context per object per draw, which T8 refuses, while
a reader costs one out-of-line call, paid only by a drawable that asks. It is
sound under the view fan-out because one worker owns a list's view, so a
`const` read of it from inside `draw()` shares nothing.

### Why level zero and never between levels

A mip level is chosen per pixel from screen-space derivatives, and both APIs let
an implementation approximate that computation. A chain would therefore put
"which texel" in the same class as the things §5 says a backend never decides.
Chains are read and uploaded; nothing samples from them.

### What each backend resets in `begin_frame`

The four have three different things to reset, which is why "a frame begun and
never submitted contributes nothing to the next one" is worth stating:

- **`gl/`, `null/`, `vulkan/`** hold a frame in vectors — dropping it is
  clearing the vector.
- **`d3d11/`** holds it in a deferred context, which keeps what was recorded
  until something takes the command list away, so it has to drain as well as
  forget.
- **`vulkan/`** is the third kind: clearing its vectors is not the whole of it
  — the command pool and the descriptor pools are reset too, and the tracked
  image layout goes back to what the last submit left, since the barriers that
  moved it were in what was thrown away.

What a caller can observe of that reset is the same on all four. After
`begin_frame`, and after a resize that restarts the frame mid-way, a list's
`camera()` is `Camera::default_camera` and its `viewport()` is the whole back
buffer, `Viewport(0, 0, width, height)`. `gl/`, `null/` and `vulkan/` reset the
stored `Viewport` beside the camera; `d3d11/` writes it when a view is bound,
from the screen viewport it binds it with, which has the same extent and depth
range.

### What a post chain adds to a frame

With a chain set, `begin_frame` and a resize that restarts a frame clear the
scene target as well as the back buffer to `Renderer::clear_colour()` (opaque
black by default), so a frame begun and never submitted still contributes
nothing to the next. Game-owned offscreen targets always clear to transparent
black. The views declared before
`begin_overlay` draw into the scene; `submit` executes them, draws the pass into
the back buffer — even with no views — and then executes the overlay views, so
`read_back_buffer` reads the chain's output. Each backend keeps that order in
its own terms: D3D11 between command-list executions on the immediate context,
Vulkan in a render pass on the output image that present copies, GL between
the scene's framebuffer and framebuffer 0. With no chain, none of it exists
and every view draws into the back buffer as before.

### Observability: frame stats and debug markers

`Renderer::frame_stats()` returns a read-only `RenderFrameStats` snapshot reset
at `begin_frame()` and populated by `submit()` with draw calls, sprite quads,
primitive triangles, target switches, clip changes, filter changes, and views
submitted. It tracks counters at flush/replay boundaries without adding a
per-sprite virtual call or GPU query stall (T8).

The advisory marker calls (`begin_marker`, `end_marker`, `set_marker`) forward
to `ID3DUserDefinedAnnotation` on Direct3D 11, to `GL_KHR_debug` on desktop GL
when advertised (with unbalanced pops guarded), and to `VK_EXT_debug_utils` on
Vulkan when loaded and a frame command buffer is recording (with unclosed labels
popped automatically before `vkEndCommandBuffer`). WebGL2 and null discard them.

`set_post_material` selects one game material instead of the built-in chain;
`set_post_effects` switches back to built-ins. Both change selection outside
a frame. `set_post_values(MaterialHandle, PostValues)` fills the selected material's eight
`float4` values as a built-in effect, without changing the selection. A custom
material processes the scene once and leaves overlay views flat. Separately,
`v0.5.0` shipped game-owned offscreen render targets
(`add_render_target`, `restore_render_targets` in `resource_factory.h`,
`Renderer::set_view_target`, `Renderer::view_target`), scissor clip rectangles
(`DrawList::set_clip_rect`), and untextured filled primitives
(`DrawList::draw_triangles` / `DrawList::draw_polygon`). Multi-pass post chains
remain separate work in [the effects plan](../../docs/effects.md#13-milestones-and-what-to-spike-first).

### What `submit` costs

Three of the four replay a vector. **`d3d11/`** runs a protocol — record,
`FinishCommandList`, `ExecuteCommandList`, `Release` — that was hand-written in
four places, each of which had to pre-size a vector, pre-fill it with null and
`Release` every non-null entry: three caller obligations stated nowhere, and two
of the four call sites already disagreed about `RestoreContextState`. There is
one copy now and it is not the caller's. `vulkan/` replays vectors like `gl/`,
because a `VkCommandPool` may not be used from two threads at once and a view's
vertices are already built on the CPU before any backend sees them.

A second `submit` in one frame adds nothing. That is one flag per backend, set
by `submit` and cleared by `begin_frame`, off the per-sprite path (T8).

### Why `read_back_buffer` exists

It is what makes the first purpose in §1 real. Until it, there was no way for a
test to observe a single thing the renderer had drawn — so every term of the
pixel contract (what the blend equation is, which way y runs, what `origin` is
measured in, what happens to a fractional destination) was decided by whichever
library the backend happened to call and written down nowhere. A seam whose
output nothing can read cannot be held to a contract, however many backends fill
it.

It answers RGBA regardless of what the backend stores, so that the assertions
another backend has to pass are the same bytes and not the same bytes after a
per-backend swizzle. Two of the three
rasterisers' buffers are BGRA and both swap on the way out — Direct3D 11 and
Vulkan, whose colour target is `B8G8R8A8_UNORM` for exactly that reason. The GL
one is asked for as RGBA and only flipped, because GL reads from the bottom.
One swap and no flip on two, one flip and no swap on the third.

The null backend refuses, because it records draws and never rasterises them,
and that refusal is why `RenderPixelTests` is not built in the null
configuration at all rather than built and skipped.

### Why `layer_depth` is still a parameter

No backend reads it, but the seam is what a client writes against, and a
backend that sorts would need it per draw rather than per object, for the
reason the tint and the flip are per draw: the same sprite drawn into two views
at two depths must be expressible, and under the view fan-out a depth read off
the shared object is inexpressible rather than merely racy.

### Why the text entry point is wide

A glyph table is keyed by `char32_t` code point. Both `std::wstring` and
zero-allocation UTF-8 `std::string_view` overloads are supported on `Font`,
`RenderResources`, and `DrawList::draw_text`: the UTF-8 overload decodes each
sequence directly to `char32_t` via `next_utf8_code_point()` during the glyph
walk without widening or allocating on the draw path, while the wide overload
remains available for callers that already hold `std::wstring`.

### Why `create_device` takes `void*`

`renderer.h` is the file every backend implements, and a window handle is not a
graphics type: it is the platform's window. So the shell passes it as `void*`
and the backend casts it back. The null backend ignores it, which is what lets
a client run on a machine with no display.

### Why a resize restarts a frame rather than refusing it

"Do not call `window_size_changed` between `begin_frame` and `submit`" is not a
rule a caller could keep. A resize reaches the shell as a window message, and a
window message can be *sent* - straight to the window procedure, on the calling
thread, with no queue and no pump in between. `engine/app/win32/window.cpp`'s
`resize_client` is a `SetWindowPos`, which does exactly that, and
`Application::render` runs the state's whole draw walk between `begin_frame`
and `submit`. So a client that changes resolution from inside its own drawing
arrives with a frame open, in one call stack, and no care at the call site would
have told it so. A prohibition on something the caller does not control is the
kind of rule T6 says to make impossible rather than to document.

### Why the resource table is set separately

`draw_sprite` takes a `TextureHandle`, and the only thing that can turn one back
into whatever a backend calls a texture is the table that issued it. The
alternative is for the caller to resolve first and hand the resolved resource
in, which puts the backend's own type in a game file's hands and undoes the seam
on the first call. The table is set after `create_device` because the resource
factory needs a device before it can load anything into one.

### What `back_buffer_size` answers on each backend

During a drag-resize the shell discards every `WM_SIZE` and still asks for
frames, so the buffer and the last size anyone gave can differ. Each backend
answers what it is really drawing into. A swap chain does not follow its window,
so Direct3D 11 answers the size it was told and lets `Present`
stretch. A GL context's default framebuffer is the window's client area, or in a
browser the canvas's drawing buffer, so `gl/` answers that. `vulkan/` draws into
an engine-owned colour target and reports its extent; presentation scales it
when the swapchain size differs.

### What `set_vsync` configures on each backend

Vsync is a request about presentation, and each API states it differently.
With vsync on, Direct3D 11 presents with a sync interval of 1,
`gl/` on Windows (WGL) sets `WGL_EXT_swap_control`'s interval to 1 (and SDL3
requests swap interval 1 via `SDL_GL_SetSwapInterval`), and `vulkan/`
uses FIFO. With it off, Direct3D 11 presents with an interval of 0 and
no tearing flag, so a flip-model swap chain in a window is still composed and
does not tear. `gl/` sets an interval of 0 and reports what the driver then says.
`vulkan/` remakes its swapchain at the next present, preferring MAILBOX, then
IMMEDIATE, then FIFO when the surface offers neither. `device_info()` names the
mode it chose. A browser presents on its own animation frame, and the null
backend presents nothing, so both record the request and change nothing.
`RenderDeviceInfo` reports the configured policy, not measured scan-out.

Off does not decouple a client's simulation from the display: `Application`
runs fixed steps at `target_fps` whatever the present does, and a client that
wants motion between steps reads `Application::step_position()`.

## 7. What holds the four to one another

**Three rasterisers and one set of images.** An assertion holds *one* backend to a
relationship, and hand-copied implementations can get the same relationship
wrong in the same direction without any run noticing. So every frame a case
reads back is also compared byte for byte against a PNG of it in
[`tests/render/golden/`](../../tests/render/golden/), and those images are what
hold the backends to each other rather than each to a sentence. Several of
those frames fill more than one view — the machinery the backends share least.
The set is made on one machine's GPU, and `d3d11`, `gl` and `vulkan`
are each held to every image in it.

**The running of it is still separate processes.** `LABRADOR_RENDER_BACKEND`
picks a backend at configure time (T5), so the checked-in set is what passes
between them. All three run on the build machine as well, though only Direct3D 11
gets a device there unaided (via WARP): a runner has no GPU, OpenGL falls back
to GDI 1.1 and Vulkan has no in-box fallback at all. CI supplies a software
rasteriser for each of the other two — Mesa's llvmpipe for `gl`, Chrome's
SwiftShader for `vulkan` — and fails the job if the pixel tests drew on anything
else. Neither is a driver, so a real one still runs both before a release (`tools/ci/ci_gap_report.py`).

Two terms sit outside the images, both stated where they are decided:
`Harness::end_not_comparable` holds the frames with no image — three resize
cases whose size is backend-dependent or deliberately not 64x64, and the
analytic composition and viewport cases, which assert every pixel against known
colours instead — and `allowed_channel_drift` in `golden_image.cpp` is the
per-channel allowance that lets one set serve more than one adapter.

[`tests/render/renderer_seam_tests.cpp`](../../tests/render/renderer_seam_tests.cpp)
is the part that runs in all four configurations, being everything the seam
answers without a device.

## 8. Settled: `AssetKind::reload_device` stays on the loader

It was the one open question at the foot of `renderer.h`. What was open: a
public `std::function` on the asset loader that exists only because a device can
be lost, which two configurations never call — the null backend has nothing to
lose, and gl's WGL context is not lost — so a caller writes a rebuild path for a
hazard its configuration may not have.

**Not on `DeviceNotify`, which already carries the half it can carry.** That
interface is the *event*; the shell hears it and calls the loader. What it
cannot carry is *what to rebuild*. A rebuild has to refill the slots the old
resources sat in rather than make new ones, because a drawable holds a handle, a
handle names a slot and a slot belongs to a name — and the only thing that knows
the names is the manifest, which is what the loader keeps. Move the rebuild to
`DeviceNotify` and a game keeps a second list beside the manifest.

**Not nowhere.** A device can be lost on three of the four, and all three report
it — gl only in a browser, where a WebGL2 context can be taken away and is
reported once it is handed back (`gl/backend.h` says why both calls wait for
that) — so the hazard is most of this seam's configurations and not a
Direct3D 11 peculiarity.

**And the premise that made it look misplaced is the part that was wrong.** "A
hazard its configuration may not have" is a statement about a build, not about a
caller. `LABRADOR_RENDER_BACKEND` picks a backend at configure time over one
game source, so the same `register_kind` call compiles into a D3D11 build and
into a GL one; what varies is which build ever *runs* the path, never which
source has to write it. A seam whose caller contract changed per backend is the
thing this seam exists to prevent — and `gl/renderer.cpp` and `null/renderer.cpp`
both drop a frame on a resize that destroys nothing of theirs, for exactly that
reason.

The criterion a caller applies is written on `AssetKind` itself — *does the GPU
hold this asset*, never *can this backend lose a device*. What a restore does is
pinned by `tests/assets/resource_loader_tests.cpp`, which needs no device and so
runs in all four configurations.
