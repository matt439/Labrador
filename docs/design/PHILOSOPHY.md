# Labrador — Engine Design Philosophies

Labrador is a 2D game engine for developers other than its author, and each
release carries a starter project and its own documentation. The paint-shooter
built on it is its first client and its proof; a documented API, a sample
game, teaching materials, and speed are what make it worth picking up. Its
style is the sharpest break from the major engines: value-first, stack-first
C++ with no garbage collection (T11). When engine and game pull in different
directions, the engine wins: the game is a client, not the owner.

This document describes the destination. It deliberately says nothing about
the current codebase — no findings, no history; [docs/review/](../review/)
holds all of that. Everything here is written in the present tense of the
target: when code moves, it moves toward this.

Two kinds of content:

- **The trade-offs (T1–T12)** — pairs of things we want that conflict, each
  with a chosen side. The right-hand side is always genuinely valuable, so
  each entry also names the price we accept and the point past which leaning
  further becomes malpractice.
- **The target** — what each part of the engine looks like when it arrives,
  so that any piece of code being moved has a known shape to move into.

**How to use it:** it is the tie-breaker when two designs both work, and it
is review vocabulary — "T3: take the simpler model" is a complete comment.
It changes by amendment, not erosion: a change that fights a philosophy means
either the change is wrong or the philosophy is, and if the philosophy is,
this file is edited in the same PR with the reason.

---

## The trade-offs

### T1. Mechanism over policy

The engine supplies *how*; the game decides *what*. When a feature can ship
in an hour by putting the game's rule inside engine code, or in a day by
adding a general mechanism plus a game-side rule, take the day. Other
people's games will never be expressible in this game's vocabulary.

**The price:** features cost more up front, and engine APIs will feel
over-general for a game that needs exactly one behaviour.

**Not a licence for:** speculative frameworks. Mechanisms are extracted from
a real client game in hand, and generalise only as far as real clients
demand — **amended 2026-12-13 (decision C2):** table-stakes 2D mechanisms
that a game cannot build cleanly above the engine seam (non-Xbox gamepads,
game-owned offscreen render targets, scissor/clip rectangles, streamed
compressed music, filled non-quad primitives, load-time TrueType atlas baking,
and checked JSON writing with save-directory helpers) are accepted as engine
baseline rather than waiting for a second client. Permanent non-goals (online
play, 3D, an editor, scripting, reflection/hot reload, ECS and rigid-body
physics) stay out of scope.

### T2. Correctness over speed

A sound design beats a fast one, every time they truly conflict. A slow
frame is a bug you can profile; corrupted memory is unfalsifiable. Speed is
this engine's headline (T8) — which is exactly why it must never be bought
with undefined behaviour: a fast engine nobody can trust is worthless.

**The price:** checked access where an invariant can't be proven at the
boundary, copies where sharing would race, and no optimisation that costs a
lifetime or aliasing guarantee.

**Not a licence for:** ignoring shape. The structures that make code fast —
handles, allocation-free loops, a broad phase — are designed in from the
start; correctness and speed are only rarely in genuine conflict.

### T3. Simplicity over accuracy

The simulation is believable, not physical. Models are chosen because their
behaviour can be predicted, debugged and explained, not because they mirror
reality. If the player can't feel the difference, the simpler model is the
correct one — and it is usually the faster one too.

**The price:** real ceilings, accepted. Projectile speeds and permitted
trajectories are constrained for the collision geometry instead of building
continuous collision detection. A speed cap based on projected extents alone
does not prevent diagonal corner crossings; the game must validate its motion
and content together. Paint
area is quantised to tiles. There is no stacking physics and no rotational
dynamics.

**Not a licence for:** vagueness. A simple model still has exact,
documented, tested semantics. When code starts simulating to answer a
question, step back and find the closed form.

### T4. Clarity over cleverness

Written for the next reader — who, once the engine has users, is a stranger
seeing the API cold. Boring constructs, explicit control flow, names that
say what they hold. A clever line is a tax levied on every future visit.

**The price:** more lines, and passing up genuinely elegant tricks.

**Not a licence for:** copy-paste in the name of readability — duplication
is the opposite of clarity at scale — nor for refusing an abstraction that
makes structure explicit.

### T5. Compile-time over run-time

Push every error to the earliest stage that can catch it: the type system,
then a link error, then a load-time throw, then checked access — and never
silence. The build is the cheapest reviewer and the only tireless one.

**The price:** more targets, more types, more ceremony — and the wall
sometimes says no when a hack would have worked today.

**Not a licence for:** enforcement cleverness. The walls are boring: static
libraries, `const`, real types instead of tag enums, warnings-as-errors.
Template metaprogramming that proves things costs more clarity (T4) than it
buys safety.

### T6. Loud failure over graceful degradation

When the engine can't do what was asked, it says so immediately, with names
and paths — it does not limp. A missing texture is a launch-time error
naming the file, not an invisible sprite. Quiet failure is the most
expensive kind, and doubly so for a user who didn't write the engine.

**The price:** development builds stop dead where a shipped commercial
engine would soldier on.

**Not a licence for:** throwing on the way out — teardown stays silent —
nor for treating expected absence as failure. A disconnected controller is a
state (neutral input), not an error. Loud is for broken contracts, not for
the world being the world.

### T7. Data over code

Content is data files; code is machinery. Adding a weapon or a level-object
type edits JSON and a registration line, and rebuilds nothing.

**The price:** schema and validation work, and two places to look when
authoring content.

**Not a licence for:** logic smuggled into data — data says *which* and
*how much*; code says *how* — nor for data lookups at frame time. Data is
read, validated and resolved to handles at load; the frame loop never sees
it (T8).

### T8. Performance over customisability

The direct path is the default; indirection must pay for itself. Being fast
— high frame rates, large object counts — is part of this engine's identity
and a reason someone would choose it over a bigger engine. A customisation
point that taxes the frame loop is a customisation point that goes.

**The price:** less pluggability. Adding variety sometimes means writing
code where a registry would have let data do it, and some fast paths stay
hardcoded.

**Not a licence for:** welding game policy into engine code — the boundary
(T1) is compile-time structure and costs zero frames, so speed never
justifies breaching it — nor for buying throughput with unsoundness (T2).
Flexibility that survives lives at load and wiring time, never in the loop.

### T9. Built over bought

The math, collision, threading and state machinery are hand-rolled on
purpose: an engine offered to others must be one its author understands
completely and can defend line by line. Third-party code is reserved for the
platform and format edges — graphics API, input, audio backend, JSON parsing
— where reimplementation teaches nothing.

**The price:** bugs a library solved years ago, and a standing obligation
that built code meet library standard — contracts, tests, documentation —
or it was not worth building.

**Not a licence for:** rebuilding the platform edge. Build the mixer, buy
the audio backend — and read that line carefully where drawing is concerned:
the graphics API is bought, but the sprite batcher and the glyph atlas
standing on it are the mixer, and a helper library that hands those over is
supplying engine rather than platform.

**Amended 2026-12-13 (decision C3):** SDL3 is selected as the bought
platform-edge library behind `Window`, `GamepadReader` and `AudioDevice` to
unlock native Windows, Linux and macOS desktop builds, non-Xbox controllers
and zero-DLL audio (retiring `DirectXTK` and `xaudio2redist`). `render/d3d12` has been removed so the active render backend roster is four
(Direct3D 11, OpenGL 3.3 / WebGL2, Vulkan, Null). Phase 3 landed in `v0.5.0`
with `linux-debug-null`, `linux-debug-gl`, and `macos-debug-null` verified in
`.github/workflows/desktop-portable.yml`.

### T10. One language over a scripting layer

Everyone who writes behaviour for a Labrador game writes C++. There is no
Blueprint, no Verse, no Lua — no second language dividing the people who
build a game into programmers and designers. The premise behind those
layers — that C++ is too hard for designers — is rejected here: C++ is as
hard as its API makes it, and simple things written against a well-shaped
API are no harder than in any scripting language. That claim is a burden
the engine accepts: the game-facing API must live in the simple subset of
the language and stay teachable to a beginner.

**The price:** no visual scripting, and contributors who don't know C++
must learn it — so the engine ships the on-ramp (see The public face).
Behaviour changes cost a compile, which makes build times an engine
responsibility and pushes all tuning through data (T7), where a change
costs a restart, not a rebuild.

**Not a licence for:** an expert-only API. If writing game code demands
template metaprogramming, allocator knowledge or lifetime puzzles, T10 has
failed on its own terms — the fix is simplifying the API, never adding a
scripting language on top. Nor for logic smuggled into JSON (T7): a
homemade DSL in data files is a second language through the back door.

A post-processing material is pixel presentation rather than game behaviour.
A game may write its pixel function in HLSL, built ahead of time through the
engine's fixed material frame. Input, state changes and the choice of when to
apply it stay in C++. Learning HLSL is an optional rendering topic, with its
own guide; it is outside the introductory C++ series.

### T11. The stack over the heap

Objects are values. They live on the stack or inline in the containers that
own them, are copied and moved explicitly, and die deterministically when
their owner does. There is no garbage collector, and there never will be.
Inheritance and virtual dispatch are tools of last resort, not the default
modelling grammar — the web of heap-allocated, pointer-linked, GC-managed
objects at the centre of the major engines is the single loudest thing this
engine is *not*. Value-first C++ is simpler to teach (T10), deterministic
to destroy (lifetimes are lexical, not collected), and fast by construction
(T8: contiguous, cache-friendly, allocation-free).

**The price:** designs that lean on shared object webs — observers,
self-reference, polymorphic bags — must be rethought as indices, variants
or per-type storage, and sometimes that rethink is real work. Occasionally
you copy where a pointer would have felt free.

**Not a licence for:** banning the heap. Containers own heap memory and
that is fine — the rule is that every allocation has one owner whose
lifetime is lexical, not that allocation is sin. Nor for imposing this
style on the engine's users: T11 governs the engine's own code and
everything it ships, while game code meets the engine at small interfaces
and chooses its own grammar behind them — full OOP or full performance
(see The object model).

**Bounded exception:** a `Button` action may share ownership with its active
invocations, so a callback can remove its button or rebuild the menu without
destroying its own callable. Each invocation releases that ownership on return
or exception; if the button has gone, the last invocation destroys the callable.
Copying a button copies the callable using its normal value semantics, while
invoking it preserves its mutable state. This permits temporary callable
retention across a known call boundary, not shared object webs.

**What "everything it ships" means, exactly:** the engine and `samples/`.
That is now the literal contents of this repository rather than a promise
about it — the paint-shooter left for its own, and consumes this one as a
submodule (ARCHITECTURE.md, The targets). It was always the first client
and its whole job was to be one; the split just stopped the arrangement
from needing a paragraph to explain it.

The rule that outlived the move: a review finding that holds *client*
code to T11 is filed against a client, and the honest answer to it is
either "the engine's API made that awkward, fix the API" or nothing at
all. The early review rounds written when the paint-shooter was in this tree
are archived at tag `archive/reviews-2026` — read them with that in mind.
The distinction was never academic: a client is where the engine gets to
be *used* rather than exemplified, and one that had to obey the engine's
internal style would be proving nothing about the boundary.

### T12. The language over a dialect

The engine is written in the C++ a C++ programmer already knows. No macro
that reads like a keyword, no code generator standing between the source and
the compiler, no parallel vocabulary shadowing the language's own. A stranger
reading an engine header meets classes, templates and the standard library,
and nothing they must learn *this engine* to parse — which matters most
precisely because there is no scripting layer to hide behind (T10): if the
only language is C++, it had better be C++.

This rule concerns the C++ a reader writes and reads. Compiling a shader and
embedding its bytes in a generated header is a build step at a file-format
boundary, as it is for the engine's shaders. It generates data, never game
classes, members or behaviour, and adds no annotations to the game's C++.

Unreal is the anti-example, and a fair one. `UCLASS()`, `UPROPERTY()` and
`GENERATED_BODY()` are not C++ but annotations for a separate tool that emits
the real code; `TArray`, `TMap` and `FString` are a second standard library
sitting beside the first; and the prefix on every type name (CONVENTIONS,
Never) exists to tell you which dialect you are currently in. That machinery
buys an enormous amount. It also means reading the source is not sufficient to
know what the source does.

**The price:** everything reflection would have handed over free is either
written by hand or absent — automatic serialisation, property editors,
network replication, hot reload. The engine already declines all four (The
object model; Tests and toolchain; Non-goals), so T12 is less a new bill than
the name of one already paid. Real ergonomics go with them: an assertion macro
can carry a file and a line, but nothing can carry a field's name.

**Not a licence for:** banning the preprocessor. `#pragma once`, platform
`#if`s and an assertion macro are the language's own tools used as intended;
the line is that a macro may not invent syntax, hide control flow, or change
the meaning of a name that already had one. Nor for refusing to build types —
`Handle`, `Registry` and `NameTable` are ordinary C++ a reader can follow to
their definitions. Adding vocabulary is what the language is for. Replacing
its own is what this rules out.

---

Performance is a headline value, not a constraint: the engine does not stop
at "fast enough for the paint-shooter", because its ambition is to be worth
choosing for games that don't exist yet. Correctness (T2) is the only thing
that outranks it.

---

## The target

### Targets and layout

The product libraries, the sample applications, two benchmark executables and
the tests share one dependency direction and one compiler-settings target
(CMake — see ARCHITECTURE.md, The build):

| Target | Type | Directory | Depends on |
|---|---|---|---|
| `LabradorMath` | static library | `engine/math/` | nothing |
| `LabradorStb` | static library | `engine/` (wraps vcpkg `stb`) | nothing |
| `LabradorEngine` | static library | `engine/` | LabradorMath, LabradorStb, platform SDKs |
| `MinimalRules` | static library | `samples/minimal/rules/` | LabradorMath |
| `MinimalSample` | application | `samples/minimal/` | MinimalRules, LabradorEngine |
| `LineSweeperRules` | static library | `samples/linesweeper/rules/` | nothing — the settings target carries no libraries |
| `LineSweeperSample` | application | `samples/linesweeper/` | LineSweeperRules, LabradorEngine |
| `LineSweeperModule` | ES module for another site to host; browser builds only | `samples/linesweeper/` | LineSweeperRules, LabradorEngine |
| `CollisionExample` | static library | `samples/collision/` | LabradorEngine |
| `CollisionSample` | application | `samples/collision/` | CollisionExample |
| `AudioSample` | application | `samples/audio/` | LabradorEngine |
| `LocalMultiplayerExample` | static library, so the sample and its tests compile its sources once | `samples/local_multiplayer/` | LabradorEngine |
| `LocalMultiplayerSample` | application | `samples/local_multiplayer/` | LocalMultiplayerExample |
| `ComponentsExample` | static library, so the gallery and the tests compile the components once; games copy the sources instead | `samples/components/` | LabradorEngine |
| `ComponentsGallery` | application | `samples/components/` | ComponentsExample |
| `LabradorBench` | benchmark application | `bench/` | LabradorEngine |
| `LineSweeperFrameBench` | hardware-measurement application | `bench/` | LineSweeperRules, LabradorEngine |
| `LineSweeperCapture` | exact-image capture tool | `tools/linesweeper_capture/` | LineSweeperRules, LabradorEngine |
| tests | applications | `tests/` | the libraries they test |

A client's own application target lives in the client's repository, linking
`LabradorEngine` and `labrador_settings` across the submodule boundary, and a
library of its rules that its tests run without the engine links `LabradorMath`
alone, as `MinimalRules` does.

The disk layout mirrors the targets — `engine/math/`, `engine/core/`,
`engine/render/`, `engine/collision/`, `engine/input/`, `engine/audio/`,
`engine/scene/`, `engine/ui/`, `engine/assets/`, `engine/app/` —
and every file picks its home the day it is created. An engine file
including a client's header fails to compile, because no client's tree is
a sibling of `engine/` any more; standalone top-level builds and CI's `lint`
job also run `cmake/check_engine_includes.cmake` (T5), which is skipped for
external subdirectory consumers (`if(PROJECT_IS_TOP_LEVEL)` in the root
`CMakeLists.txt`).
Tests link libraries, never `#include` implementation files.

Platform-specific code — rendering backend, input devices, audio backend,
windowing — lives at the edge behind engine-owned interfaces, so that a
second platform is an addition, not a rewrite.

**That was true of three of those four and not of audio, and the amendment
belongs here rather than in a footnote.** `engine/audio/` had the sentence
without the structure: DirectXTK's `<Audio.h>` sat in four public engine
headers, a sound bank was constructed from a `DirectX::WaveBank`, and asking
what a piece of music was doing meant naming XAudio2 to ask — so a second
platform was a rewrite of the module and not an addition beside it. It is
`engine/audio/audio_device.h` now, with `audio/sdl3/`, the browser's
`audio/webaudio/` and `audio/null/` behind it, and the check that fails the build for a file reaching into a
backend folder covers all four modules with backend/platform subfolders (`render/`, `audio/`, `input/`, and `app/`).

This paragraph used to end "today there is one backend (D3D11, XInput), kept
behind seams that don't presume it is the only one", and the amendment is
worth stating rather than hiding. **There are four render backends now**:
Direct3D 11, OpenGL 3.3 core, Vulkan, and a null one that records what it was
asked to draw and never draws it, selected by `LABRADOR_RENDER_BACKEND` at
configure time. The first three pass the same `RenderPixelTests` and, since
that stopped being enough on its own, draw the same pixels: every frame those
cases read back is compared against a checked-in image of it, so they are held
to each other and not only to the same sentences. A backend is chosen at build
time, so this is three rasterising runs — the images are what pass between them.

That is not cross-platform arriving early, and it is not the speculative
framework T1 rules out. The second backend was written for a reason a single
one cannot supply: **a seam with one implementation behind it is a shape that
has been cut, not a claim that has been tested.** Every argument this document
makes about the edge — that a platform is an addition, that a concrete class
costs nothing an interface would save, that the parallelism axis is views —
was an assertion until something else stood behind the seam. Two of them were
wrong in detail and the port is what found it: OpenGL has no deferred
contexts, so a view records into memory rather than into a driver, and the
seam turned out to admit that without changing a line above it.

It also cost far less than it would have, because the four commits before it
moved everything decision-bearing out of the backend first — the glyph walk,
both file readers, the quad arithmetic. A backend is now a device, a texture
from bytes, a buffer, a shader — and, with a post chain set, a scene target
and one full-screen pass — and however few state objects its API spells the
blend, the rasteriser and the two filters as — five on D3D11, two samplers and
some `glEnable` on GL, one pipeline and two samplers on Vulkan, none at all on
the null one — and **nothing a backend does decides where a
pixel goes.** That is the property worth having, and it
is only demonstrable with two.

**Explicit synchronisation is tested by `render/vulkan/`** (the retired
`render/d3d12/` previously validated that claim too before removal in
`v0.5.0`). D3D11 and OpenGL both hide the CPU/GPU boundary behind a driver;
the null backend has no GPU to be out of step with. So "the seam is what a
platform is added at" had to meet an API where the engine, not the driver, owns
synchronisation — frames in flight, command buffers that cannot be reused until
a fence or semaphore says so, a vertex page still being read next frame, an
upload that has to be waited for — and `render/renderer.h` did not change.

**Vulkan also tests who is entitled to say the window changed.** The other
backends learn it from the window, and `Renderer::window_size_changed` is
written entirely in terms of a caller that already knows the new size. Vulkan's
presentation engine says it instead — `VK_ERROR_OUT_OF_DATE_KHR`, out of an
acquire or a present, on a frame no window message touched. The contract holds
because `render/vulkan/` draws the frame into an image the engine owns
and blits it into a swapchain image at present, so what the presentation engine
declares stale is not what the seam calls the back buffer. Whether the list of
untested claims is empty now is not a thing this document should assert twice.

**And Vulkan is the first backend that is about a platform.** Historically,
when it landed as a fifth backend alongside the retired Direct3D 12 backend,
the others all ran on Windows through the same Win32 window, and the paragraph
here used to close by saying so and calling cross-platform an eventual goal
rather than a current work item. Vulkan runs on Windows too (and on Linux via
SDL3), and it is the single API
meant to carry the engine to Android, Linux and — through MoltenVK — the Apple
platforms, so what it changes is the *cost* of the goal rather than its status:
`docs/port/android.md` costs the rest of such a port, and the renderer is not
the expensive part of it. Audio, input and the shell are, and that document
names which.

**One of those three has since been paid, and it was the one that document
called the port's only provably false claim.** Audio was expensive because the
engine-side type had to stop being DirectXTK's before an Android backend had
anything to implement — a rewrite rather than a port. That rewrite has
happened, on its own account and for a reason that was not the port's: a seam
with only the platform's own implementation behind it cannot be constructed
without the platform, so eight of `SoundBank`'s thirteen methods had no
observable behaviour in this repository at all. What remains of that item is
one backend against an existing seam, which is the shape the other two still
have and audio did not. The container question that came with it is answered
the way textures answered it: the engine reads the format itself.

**The second platform is the browser**, through Emscripten and WebGL2
(`docs/port/web.md`), and it is the first test of "an addition, not a
rewrite" made by building one rather than by costing one. **It held where the
seams were**: WebGL2 is the GL backend's own dialect with its own context
translation unit (`web_context.cpp`, beside `wgl_context.cpp` and now
`sdl_context.cpp`) rather than a separate backend; the gamepad seam's
pull shape is the browser's; the window became one neutral header over a
`win32/` and a `web/` folder, though not by the move ARCHITECTURE had
described, which the include check rejected; and LineSweeper's rules, asserted rather than
played, came out the same game. **It did not hold in three places, and none
of them was a seam.** A second compiler under the same zero-suppression rule
found 61 warning sites and two real portability bugs, so "portable" had meant
"MSVC accepts it" until clang said otherwise; that sweep was hours, and it
improved the Windows build too. A second frame loop broke the one public
signature the shell had: `Application::initialize` spelt `HINSTANCE`, so it
lost its arguments, and every caller changed in one batch. And a loop the
program does not own changed what a caller must do, not only what the engine
does: in a browser `Application::run` hands the loop over and the stack below
it is unwound, destructors included, before the first frame, so an
`Application` there lives in a static. Those three are the honest size of a
second platform here: the seams carried their half, and the half that was not
behind a seam - the compiler's dialect and the shell's own signature - was
paid once and is now paid for every platform after it.

### The boundary

The engine provides mechanism; the game provides policy (T1):

| The engine provides | The game provides |
|---|---|
| Scene container, game loop, fixed-step timing | The match: rounds, win conditions, scoring |
| Collision detection and response | What collides with what, and what a hit means |
| Renderer interface, cameras, viewports, split-screen | What is drawn: sprites, HUD, menus content |
| Input devices: pads, keyboard, mouse and touch | Which actions exist, their bindings, and any rebinding |
| Audio playback and mixing | Which sounds play, and when |
| Asset loading, registries, JSON parsing | The content: definitions, levels, tuning data |
| State machinery | The states: menu flow, gameplay flow |

The engine routes on data it does not interpret: collision layers and masks,
opaque game-owned tags, string keys, named spawn groups. Engine headers
contain no game nouns — no team, weapon, paint, menu or asset name. The
litmus test for any file: if a game built on the engine — yours or a
stranger's — would need to edit it, it is game code.

### The object model

- The engine imposes no modelling grammar. Game code meets the engine
  through small interfaces — `GameObject` (update, draw, bounds),
  `CollisionObject` (shape, layers, response) — and what stands behind an
  interface is the game's business: a class hierarchy, a plain struct, or
  a batch. Mechanism over policy applies to code style too (T1).
- Both ends of the spectrum are first-class. A game can be written in full
  OOP — one registered object per entity, hierarchies as deep as its
  author likes — or for full performance: one registered object standing
  for thousands of values updated in a tight loop. A paint-tile grid is
  one `GameObject`, not ten thousand. Interface granularity is the user's
  performance dial.
- A registered `CollisionObject` supplies one `Shape`. A `GameObject` may
  batch ordinary values for updating and drawing; independently swept
  geometry uses separately registered collision objects. The scene does not
  discover shapes inside another object's container or offer a compound
  collision registration.
- The engine's own internals, and everything it ships — the sample game
  in `samples/`, the tutorials — are value-first (T11): concrete types,
  contiguous storage, interfaces implemented at batch granularity where N
  is large. The paint-shooter is a client rather than shipped code and is
  bound by none of it; see T11's "Not a licence for".
- There is no garbage collector and no ambient object graph. Ownership is
  explicit and lexical (T11). `Scene::add` takes unique ownership of each
  registered object. Returned pointers borrow it until removal, retirement
  or scene destruction; keeping a pointer does not retain the object.
- No reflection. With one language (T10) and no editor, there is nothing
  for it to serve; spawning from data goes through the factory registry
  (see Content and assets).

### Structural types

One rule decides what form a concept takes:

- **An interface** where the engine calls into unknown game code: `State`
  (flow), `GameObject` (entities), `CollisionObject` (collision response).
- **A concrete class** where the engine provides machinery the game
  drives: the application shell — window, device, services, main loop, the
  state stack; the game constructs it and hands it a first state — and the
  `Scene` (registration, update/draw orchestration, culling, collision
  dispatch, cameras and views, spawn groups), widgets, registries.
- **No type at all** where the concept is policy: there is no engine
  `Player`, `Level`, `Match` or `Team`. The engine-worthy parts of
  "player" already exist as input slots and views; everything else about
  one is the game's. A game's level is a game-side class that owns a
  `Scene` and adds the rules.

A game, to the engine, is a set of states plus content. There is no
`IGame` to implement.

Structure comes from example, not enforcement. The sample game shows the
canonical shape — states, a level class owning a `Scene`, entities
implementing the interfaces — and code that many games want but the engine
must not contain, a traditional player class chief among them, lives in
the sample as starter code to **copy into your game and own**, never as
engine API to depend on.

### Services and lifetimes

- Every resource has exactly one owner, except for the bounded retention of
  an executing callback described in T11. A non-owning pointer is a documented
  loan: the member declaration says who owns the object and why it outlives
  the holder.
- Services are created once, at initialisation, and never reseated. Device
  loss recreates GPU objects in place; service identity is stable across it.
- Frame time is a parameter — `update(float dt)` — not shared state.
- Construction and destruction order are designed. If an ordering is
  load-bearing, it is either designed away or stated where it lives.

### Simulation and rendering

- `update()` writes; `draw()` is `const` all the way down and receives what
  it needs as parameters. All state changes — animation selection included —
  happen in `update()`.
- Objects draw into a recording target the renderer hands out — a draw list,
  not the renderer itself — which carries the camera, the viewport and the
  filter, so that a draw names only what varies per draw
  (`draw_sprite(texture, src, dst, tint, rotation, origin, flip, depth)`).
- The renderer is a concrete class with one implementation chosen at build
  time, not an interface with a vtable. A customisation point inside the loop
  that draws thousands of sprites is the tax T8 refuses, and a compile-time
  choice fails at link rather than at run time (T5). Promotion to an
  interface is the escalation held in reserve, spent only when a client needs
  two backends live in one process.
- The seam has two clients and owes a backend to each: a headless one with no
  device, and a second platform's. A seam with a single implementation behind
  it is a shape that has been cut, not a claim that has been tested. **Both
  are built, with four active render backends.** `render/gl/` is OpenGL 3.3 core
  and passes the same `RenderPixelTests`; `render/null/` has no graphics API and
  records what it was asked to draw, so a test can assert which sprites a frame
  submitted, in what order and from which texture, on a machine with no driver
  at all; `render/vulkan/` owns explicit synchronisation and lets the
  presentation engine, not the window, say the size changed — and is the one
  whose API a second platform such as Android would be reached through. Writing
  any of them changed nothing above the seam.

  **The audio seam owes the same two and now has both of them.**
  `audio/null/` records what it was asked to play — which wave, out of which
  bank, at which levels, in what order — so a test can assert playing on a
  machine with no sound card, and `audio/sdl3/` is the desktop platform's. The
  second platform is the browser, `audio/webaudio/`, which plays the same
  banks through the engine's own `.xwb` reader. An owned PCM route also takes
  WAV or generated wave data on all three backends: each owns its playback
  storage, and null exposes the samples as well as the calls. Streamed Ogg
  Vorbis music (`music_stream.h`, `AudioDevice::open_music_stream`) also ships
  across all three backends in `v0.5.0`. Containers and platform types stay
  outside game code.
  Android's backend is the whole of what `docs/port/android.md` §3.2
  has left. What the headless one bought was measured before it was written:
  with only DirectXTK behind that module, eight of `SoundBank`'s thirteen instance methods and five sites of level
  clamping were code no test in this repository could reach, because the one
  bank it could construct was a null pointer inside the platform's own class.
  That is this bullet's opening sentence with a number on it.
- Parallel rendering is sound because drawing is a pure read. The axis of
  parallelism is **views, not objects**: a worker owns one view and draws
  every object into it, so several workers enter `draw()` on the *same*
  object at the same time. Disjoint slices would make the pure read a
  convenience; view parallelism makes it the load-bearing guarantee, and
  `const draw()` is how the compiler holds new code to it.
- The fan-out obliges the backend too, and the obligation is weaker than it
  looks: a backend owes **one independently writable recording target per
  view**, not concurrent GPU command generation. Workers share nothing — no
  vertex arena, no state cache, no pipeline or sampler object created on
  first use — and replay depends on view order alone, never on which worker
  finished first. Those three terms are the whole of what the axis asks, and
  a backend that meets them honours it whether it records into a command
  stream or into memory.
- Objects expose bounds; the scene culls. Visibility is not each object's
  job.
- **Order is the depth.** A list draws in call order and no backend reads
  `layer_depth`; a scene draws its plain objects in the order they were
  added, then its collision objects in the order they were added, then the
  overlay, and a later scene covers an earlier one; nothing that leaves a
  scene reorders what stays. There is no per-object layer and no sort. Both
  clients build their layers from that order - LineSweeper adds its top-out
  banner after its sparks, and the other client adds its scenery, then its
  structures, then its players - and a foreground that must cover the
  collision objects is a second scene, which costs nothing per frame. A layer
  would be a number every object carries and a sort the game cannot see, to
  buy what an `add` in the right place already buys (T3). The shape held in
  reserve is a layer given to `add` and sorted once at `end_tick`, never per
  frame (T8); it is spent when a client has an ordering that insertion, the
  overlay and a second scene cannot express.

### UI

- The engine ships a small widget set — labels, images, buttons, containers
  — with the two things every controller game needs solved once: focus, and
  navigation between widgets (stick/d-pad movement, per-viewport focus for
  split-screen).
- The set is small because it is **open**, not because it is finished. Every
  leaf can be derived from and a container is itself a widget, so a compound
  — a row that is a label and a value, with the cursor landing on the row —
  is a class the game writes rather than one the engine has to ship. This is
  the place inheritance is the intended grammar rather than the last resort
  (T11): these are interfaces the engine calls unknown game code through,
  which is what Structural types reserves an interface for.
- Layout is manual: the game positions widgets explicitly. There is no
  autolayout engine — the widget machine stays small, cheap and teachable
  (T4, T10).
- Pointer hit arithmetic is a pure query over game-authored rectangles and
  enabled state. The game supplies enlarged targets and coordinate transforms;
  capture, input precedence, gesture completion and activation remain its policy.
- Widgets draw through the renderer interface like everything else, so
  menus are headlessly testable. Styling and content belong to the game.
- Accessibility follows that boundary (T1). The engine supplies keyboard,
  mouse, touch and pad input, focus and directional navigation. The default
  focus style distinguishes states by brightness; the game chooses its colours
  and any additional focus cues. The browser keeps Tab so keyboard focus can
  leave the canvas. Games own readability, contrast, palettes, actions,
  bindings and any rebinding. There is no engine action map or screen-reader
  narration of rendered game state.
- LineSweeper aims for keyboard and controller play, clear focus, readable
  contrast, reduced-motion options and selectable colour-vision-deficiency
  palettes for Protanomaly / Protanopia, Deuteranomaly / Deuteranopia and
  Tritanomaly / Tritanopia. The sample owns these presentation choices.
  Its documentation states what has been verified and any remaining
  limitations, and identifies features still to be implemented.
- Menus are C++ against the widget API (T10), with their text, assets and
  tuning in data where it is data (T7).
- Compounds more than one game wants — an option row, a slider — are
  **components**: small, tested pieces in the samples that a game copies
  into its own tree and edits, rather than links. They are where a compound
  is tried before anybody argues it into the engine. One that every client
  ends up copying unchanged has shown it is mechanism, and moves into the
  widget set by amendment here; one that each game edits was policy, and
  stays a component (T1). Gameplay pieces — a character controller, a camera
  that follows — are components or nothing: their rules are a genre's, and
  the engine supplies the collision, input and views they are built from.

### Collision

- Math primitives carry documented contracts — edge ordering, winding,
  zero-length behaviour, what throws — each pinned by behavioural tests in
  the commit that creates them (T3: simple, but exact).
- A broad phase prunes pairs; the narrow phase produces a contact manifold —
  normal and penetration depth — and resolution is analytic (MTV), not
  iterative search.
- Collidability is layer/mask filtering plus an opaque game tag. The engine
  decides *whether* things collide; the game decides what it *means*.
- Contact responses may mutate either participant. Pair dispatch follows
  input order (Scene's maintained registration order), measuring each live
  pair immediately before calling both halves with that one manifold and
  opposite normals. Retirement drops later pairs. Both halves of a started
  pair run. Scene defers admission, removal and destruction until `end_tick`.
  Callbacks keep participants alive and leave the collision phases to the caller.

### Content and assets

- Definitions — weapons, projectiles, level-object types — are JSON records
  loaded into registries. The object builder is a `map<string, factory>` the
  game registers into; unknown types fail naming the type and file (T6).
- The asset manifest is data the loader walks, not filenames in source.
- Names resolve to handles once, at load. Per-frame code touches no
  string-keyed map (T7, T8).
- Tuning changes rebuild nothing.
- The division of labour is final: C++ says *how*, data says *which* and
  *how much*. There is no scripting layer between them (T10).

### Performance

- Throughput is the measure: frame rate and object count, on the parallel path
  the engine commits to — the per-view render fan-out, and that one alone.
  Update is single-threaded and is not on a road to being otherwise: the axis
  of parallelism is views (Simulation and rendering), which is a thing only a
  frame has, and `update()` writes. Committing to a second axis would mean
  deciding what two objects writing at once means, which is the question the
  view axis exists to avoid answering.
- **The fan-out is opt-in, and the commitment above is to the axis, not to
  always taking it.** That sentence stood alone for a long time and read as
  though the parallel path were unconditionally the faster one. It is not, and
  the first run of it is what said so: below roughly **250 objects** — four
  panes over one arena, release build, null backend — cutting the view list up,
  submitting a task per range and waiting costs more than the work it divides,
  and one thread wins by better than two to one at sixty-four objects.
  `bench/fanout_bench_null.cpp` is the measurement and carries the caveats. So
  the engine does not choose: `Scene` takes its pool and its partitioner as
  constructor parameters, `nullptr` for either takes the serial path, and that
  pair is the dial — turned by a client that knows its own object counts, never
  by an engine guessing a threshold. Guessing one would bake a policy number
  into mechanism (T1), and a machine-specific number at that, because the
  crossing moves with the build and with the part. The reference machine below
  does not settle it either, and why not is worth the sentence: it names a
  graphics adapter, and cutting a view list up is CPU work. 250 stays a
  crossing.
- **None of that makes the axis the speculative framework T1 rules out.**
  `samples/local_multiplayer` draws two views through a `Scene` built on the
  shell's pool and partitioner, so a sample in this repository reaches the
  branch — and the axis was extracted from a client that draws four
  panes, which lives in its own repository now. "No caller in this tree" is the
  count The public face already refuses as an argument, and it is refused again
  here. The mechanism stays, and a caller here is one more reason it does.
  What changed is that it has been run, and that the document no longer
  implies taking it is free.
- Per-frame code performs no heap allocation and no string-keyed lookups;
  fixed-size geometry returns fixed-size containers; data the frame iterates
  is laid out for iteration.
- Benchmarks pin throughput the way tests pin behaviour: representative
  scenes with large object counts, run alongside the test suite. A
  throughput regression is a defect, not a curiosity.
- Beyond the designed shape, optimisation follows a profile — measured, not
  guessed.
- **"The low tier" is a named configuration, and this is it.** Backend
  comments size real decisions against that phrase, and it is defined here
  because it is a target and not a report: the 2048-sprite vertex page in
  `render/d3d11/backend.h` and the two-frame pipeline depth in
  `render/vulkan/device_resources.h`. It means the Radeon Graphics adapter
  integrated into the Ryzen 9000 desktop package (PCI `1002:13C0`) — two RDNA 2
  compute units drawing on shared system memory — at 1280x720, with the process
  held to four cores. **A configuration rather than a purchased part**, because
  naming hardware nobody can boot leaves every number exactly where it was
  while reading as though something had been decided, and because this one is a
  real driver: all three rasterising backends run on it the way they ship. WARP
  is not the alternative. A CPU rasteriser on a sixteen-core part is a fast CPU
  imitating a GPU, and it fails in a different shape from a slow GPU.
- **It names a GPU, and nothing has been measured on it yet.** Holding the
  process to four cores bounds how much CPU a frame may use, not how fast one
  core is, so every arithmetic figure in this tree remains a property of a fast
  desktop — sized *against* this configuration rather than proven *on* it.
  `LineSweeperFrameBench` draws one view with no pool, so it measures the
  single-view path; under the hold it bounds one serial frame, not the per-view
  fan-out, which needs a pool and more than one view. The four claims above do
  not all need the same evidence: a 256 KB vertex
  page is a memory budget and is checkable against a written spec, while the
  two about pipeline depth need latency evidence with stated endpoints. CPU
  update, CPU recording/submission, frame-start cadence, GPU execution and
  pipeline latency are separate measurements, each with its own p99 where
  measured. CPU phase times cannot establish GPU completion or presentation
  latency. The measurement decision in
  `docs/performance/2026-09-19-g6f-ratchet.md`, section 5, assigns each claim
  its evidence. Until that evidence exists no number here is a floor, and
  `samples/linesweeper/README.md` says so again where the claim is actually made.
- **Absolute frame timing is a declared hardware experiment, not an ordinary
  benchmark assertion.** `LineSweeperFrameBench` runs one fixed top-out frame,
  retains frame-start intervals with their pacing mode and the separate CPU
  update, begin, record-and-submit and present phases, and records the device
  the renderer actually selected. The low-tier measurement uses presentation
  pacing with synchronised presentation; begin and present remain diagnostics
  that can include waits. These CPU observations measure neither GPU execution
  nor display scan-out. It is deliberately
  outside CTest: the complexity gates above are portable, while a millisecond
  threshold belongs to one named machine, driver, build and display session.
  `tools/cloud_performance/` freezes those inputs for a disposable EC2 reference
  run. That profile is useful regression evidence and still is not the low tier
  named above: a partition of a modern discrete GPU does not become a two-CU
  shared-memory Radeon because it is repeatable.

### The public face

- Every public engine header is documented: the contract, the intent, and
  where it isn't obvious, a usage example. A stranger starts from the
  headers, not from reading the implementation.
- A minimal sample game lives in this repository, beside the engine. It is
  the standing answer to "how do I start a project on this engine" — and
  the permanent second client that keeps the boundary honest (T1).
  **It starts with its tests**: a library of its rules, a test target for it
  and a start-up check, all registered with CTest. A project copied from it
  is a project that is tested from its first commit, and the cost is about
  two hundred lines, nearly half of them comments, and doctest in its
  manifest — which is the price of the
  smallest thing that runs *and is checked*, weighed against T3 and paid,
  because a test target added later is reverse-engineered from a sample that
  was never meant to be copied.
- A second sample answers the other question, and the two are not merged
  because they are not the same artefact. "How do I start" wants the smallest
  thing that runs and is meant to be **copied**; "what does a finished game
  look like on this engine, and what does it cost" wants a whole game and is
  meant to be **read**. A sample big enough to answer the second is a bad
  answer to the first, and the instruction to copy it stops being true the
  moment its file count goes up. Both live in this repository and are compiled
  by the same build, because a sample nothing compiles is a sample that rots.
- A third kind of sample is copied a piece at a time. **Components** (UI, above)
  are each a header, a source file and their tests, small enough to read in
  one sitting and with no dependence on one another, and a gallery shows them
  running. They are not a library and carry no compatibility promise: the
  copy a game takes is the game's. That is what keeps them from being the
  plugin layer this engine does not have.
- **Amended 2026-12-25 (video series retired as an acceptance bar):** The
  original plan called for an "Introduction to C++" video series as the API's
  acceptance test (T10). In line with the 2026-12-13 C1 audience focus on
  C++20/systems indie developers, the unshipped video series is retired as a
  release or acceptance bar; the public API is now held to clear written
  guides, the generated header reference, and runnable samples instead.
  Optional HLSL pixel functions keep a separate rendering guide while selecting
  and setting a material in C++ stays straightforward.
- **Releases are versioned, and before 1.0 a release promises a record, not
  compatibility.** A release is a tag on `master`, and its notes link
  CHANGES.md. A 0.x tag promises one thing about the tag before it: every
  consumer-visible change between the two is an entry in CHANGES.md, with its
  migration where it has one. Breaking changes are deliberate, batched and
  documented — not incidental — and a tag is the batch. A tag and its notes
  are the whole of what a release promises: no release branches and no
  backports (T1), so a fix reaches a game as the next tag, with whatever else
  that tag carries.
- **The API settles after twelve weeks and two 0.x tags in which CHANGES.md
  gains no breaking entry (amended 2026-12-25).** The weeks are counted on
  CHANGES.md's own dates from its newest **breaking** consumer-visible change
  — a source break, a removed or retyped name, a moved header, a breaking
  change to dependencies or what `labrador_settings` gives the game, or a
  silent behaviour regression. Purely additive public APIs and non-breaking bug
  fixes are still recorded in CHANGES.md when useful to upgraders, without
  resetting the twelve-week 1.0 clock. 1.0 is the first tag cut once both have
  run, unless a break already decided is still to be made, which is a reason to
  wait that a clock cannot see. From 1.0, a tag that does not move the first
  number carries no source break, no removed or retyped name, no moved header
  and no change to what `labrador_settings` gives the game. Until a `v1` tag
  exists the criterion is unmet, and what is unmet is read from the date of
  CHANGES.md's newest breaking entry.
- **A public name is deleted with a caller count that says which
  repositories were counted.** The clients live in their own repositories;
  that is what the split is for. So `git grep` here answers "does anything
  in the engine call this", which is a narrower question than the one a
  deletion needs answered, and mistaking the two is how live client API
  gets deleted — twice, in one afternoon, by the same reasoning. No build
  step can close this: the engine cannot reach a repository that consumes
  it, and should not learn how. It is therefore a discipline, which is why
  it is written down. A count that cannot be taken is a reason to keep,
  not a reason to guess.
- **A count says who must move when a name goes, never that it may.** The
  count covers this repository, the paint-shooter's `master`, and the public
  repositories a code search finds pinning this one; the commit that removes
  or retypes a public name — one declared in a header the API reference
  publishes — names all three and what each held. Callers here move in that
  commit, and the paint-shooter's at its next pin. A stranger's private game
  is the half nobody can count, and a count that cannot be taken is a reason
  to keep, so having no caller is never the reason a name goes. What keeping
  it costs is: a contract it cannot keep (T2), a reading it gets wrong (T4), a
  check it leaves until run time (T5), a policy welded into mechanism (T1).
  Review weighs that argument, not the count; a name with no caller and no
  cost stays. A name in a header the reference leaves out — a backend's, or
  `engine/core/step_timer.h` — is not public, and a game that includes one
  has no promise.

  The name leaves by the route a pin already takes: an entry in CHANGES.md
  naming it, the reason and what replaces it, carried by the next tag and
  linked from its notes. Before 1.0 there is no alias and no `[[deprecated]]`
  (T1), and the attribute would not be gentler when a game links
  `labrador_strict_warnings`, whose `/sdl` and `/WX` make it an error. From 1.0
  a name leaves only at a tag that moves the first number.
- **The same count does not settle a decision about what the library is
  for.** A name with no caller today is evidence about today; a client can
  adopt it tomorrow and did. Where a whole family of primitives is in
  question, the argument has to be about whether a client would have to
  write them itself — a predicate a game needs belongs in the engine, at
  whatever count — and a decision resting on a measurement has to be
  re-taken when the measurement moves, not re-cited.

### Tests and toolchain

- Everything below the platform edge is testable headlessly. The boundary
  (targets) and the seams (draw list, parameterised draw) are half of what
  makes that true; the other half is an implementation behind each seam that
  needs no device, because a seam with only the platform's own implementation
  behind it still requires the platform in order to construct anything. A
  seam ships with its headless implementation, or it has not shipped.
- Pad fixtures can select a scripted source while linking the game's normal
  engine library. The source owns snapshots and output records; its lifetime
  is explicit and its selection is per reader, never a global override.
  The configured platform reader remains the default. This is the bounded
  mechanism a consumer needs to exercise its real input path (T1), without
  a game action map or replay system.
- A new public primitive ships with behavioural tests in the same commit.
- Warnings are errors with zero suppressions on engine targets (`LabradorEngine`,
  `LabradorMath` and top-level samples/tests); consumer targets linking
  `labrador_settings` receive required language, ABI, floating-point and
  platform flags and opt into strict warnings separately
  (`labrador_strict_warnings`). The language standard is current; `const`,
  `noexcept` and `[[nodiscard]]` carry information the compiler enforces (T5).
- Build time is iteration time (T10): every behaviour change is a compile.
  Compile speed is a maintained property — light headers, disciplined
  includes — and a build-time regression is a defect.
- There is no hot-reload machinery. The loop is edit, build, run — kept
  honest by fast builds, and by data (T7) carrying everything that
  shouldn't need a rebuild.

---

## Non-goals

Named so their absence is deliberate. Four of them are permanent: online play,
3D, an editor and a scripting layer. The others are revisited only explicitly.

- **Online play. Permanent, not provisional.** Labrador is a
  local-multiplayer engine — split-screen, shared screen, one machine.
  Being excellent at couch multiplayer is the niche; no design tax is paid
  for netcode, replication, or rollback determinism, ever.
- **3D. Permanent.** LabradorMath is a 2D library; the dimension is a design
  constant, not a parameter.
- **An editor. Permanent.** Content is data (T7); data files plus a text
  editor are the toolchain, and what tooling there is runs from the command
  line.
- **A scripting layer. Permanent.** Behaviour is C++ (T10); there is no second
  language, visual or textual, for a game's logic to live in. HLSL post
  materials describe pixels within the fixed rendering frame, not game logic.
- **Framework maximalism.** Composition where it pays, not an ECS for its
  own sake (T4).
- **Every genre.** The engine serves 2D sprite-based games and generalises
  when a real client game demands it — the paint-shooter and the sample game
  first, users' games later — never on speculation (T1).
