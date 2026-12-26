# Labrador — Architecture

The shape of the engine at build level: the targets, the tree, what a
module is, what a game project is, and where the engine/game boundary
runs. [PHILOSOPHY.md](PHILOSOPHY.md) holds the *why* behind every choice
here; this document is the *where things live*, and it is the
authoritative roster of modules and folders. Like the philosophies, it
describes the destination, not the current codebase.

## The targets

Product libraries, sample applications, benchmark executables and tests; one
dependency direction and one shared compiler-settings target (see the target
table in PHILOSOPHY.md).
An arrow reads "links against"; no arrow ever points the other way — an
engine file including a game header fails the build, and that is the
feature (T5).

It fails on the compiler *and* on a check, and the difference between
the two is worth stating plainly rather than leaving to be discovered.
Includes are written from the repository root, so an engine file says
`#include "engine/render/renderer.h"` — which means the engine's own
include root has to be the directory *above* `engine/`. That directory
used to hold `game/` too, and no include path admits the first spelling
and refuses `#include "game/objects/level.h"` while the two are
siblings; `cmake/check_engine_includes.cmake` was the whole of the wall
for exactly as long as that was true. The repo split ended it. The
paint-shooter is in its own repository consuming this one as a submodule,
nothing named `game/` sits beside `engine/` any more, and the offending
include now fails like any other missing header:

```
engine\scene\scene.cpp(1): fatal error C1083: Cannot open include file:
'game/objects/level.h': No such file or directory
```

The check stays anyway, and not out of sentiment. Standalone top-level builds
and CI's `lint` job run `cmake/check_engine_includes.cmake` inside
`if(PROJECT_IS_TOP_LEVEL)` in the root `CMakeLists.txt`. External subdirectory
consumers intentionally skip that repo check so they do not pay for or depend
on it.

```mermaid
flowchart TD
    subgraph apps["applications"]
        game["ColourWarsGame<br/>the paint-shooter"]
        sample["MinimalSample<br/>new-project template"]
        linesweeper["LineSweeperSample<br/>whole sample game"]
        collision_sample["CollisionSample"]
        gallery["ComponentsGallery"]
        audio_sample["AudioSample"]
        multiplayer_sample["LocalMultiplayerSample"]
        throughput["LabradorBench<br/>complexity gates"]
        frame["LineSweeperFrameBench<br/>declared hardware measurement"]
        capture["LineSweeperCapture<br/>exact images of the sample"]
        tests["tests"]
    end
    subgraph libs["static libraries"]
        engine["LabradorEngine"]
        math["LabradorMath"]
        minimal_rules["MinimalRules"]
        rules["LineSweeperRules"]
        collision_example["CollisionExample"]
        multiplayer_example["LocalMultiplayerExample"]
        components["ComponentsExample"]
    end
    subgraph edge["the bought edge (T9)"]
        sdks["platform SDKs<br/>graphics · SDL3"]
        rapidjson["rapidjson"]
        lodepng["lodepng"]
        stb["stb (LabradorStb)"]
    end
    game --> engine
    sample --> engine
    sample --> minimal_rules
    minimal_rules --> math
    linesweeper --> engine
    linesweeper --> rules
    collision_sample --> collision_example
    collision_example --> engine
    gallery --> components
    components --> engine
    audio_sample --> engine
    multiplayer_sample --> multiplayer_example
    multiplayer_example --> engine
    throughput --> engine
    frame --> engine
    frame --> rules
    capture --> engine
    capture --> rules
    tests --> engine
    tests --> math
    tests --> rules
    tests --> minimal_rules
    engine --> math
    engine --> sdks
    engine --> rapidjson
    engine --> lodepng
    engine --> stb
```

The sample game is a target from the day the split lands: it is the
permanent second client that keeps the boundary honest (T1), and the
template a new project copies.

## The build

CMake, plain and boring (T4). No IDE owns the project: an engine offered
to strangers cannot require their editor, and the eventual second
platform (Targets and layout, PHILOSOPHY.md) cannot be reached from a
`.sln`.

- The root `CMakeLists.txt` declares the targets and nothing else; each
  target directory owns its own. Nothing IDE-specific is committed — a
  solution file, for whoever wants one, is generated output.
- The shared-settings job is an `INTERFACE` target (`labrador_settings`) that
  every target links: the language standard, ABI, floating-point and platform
  flags in one place. Strict warnings (`/W4`, warnings-as-errors) live in the
  separate `labrador_strict_warnings` target linked by engine, sample and test
  targets, so consumers opt in separately (T5).
- The bought edge (T9) is declared, not clicked: `vcpkg.json` (manifest
  mode) names `sdl3` (`vulkan` on Windows/macOS; `vulkan` and `alsa` on Linux),
  `lodepng` for PNG decoding, `stb` for TrueType font baking and Ogg Vorbis
  streaming, and `doctest` for the tests; header-only rapidjson stays vendored
  in `external/`.
- Tests use a portable test framework and register with CTest: `ctest`
  runs everything, on a contributor's machine or in CI, with no IDE
  present. CI is `.github/workflows/ci.yml` - debug and release, configure,
  build and test. Headless audio checks use the null backend; the audio sample's
  checked-in wave bank also permits a separate playback check on a machine
  with an audio endpoint.
- Benchmarks register with CTest too, and assert on complexity class rather
  than on wall-clock: a phase that is linear in the object count must stay
  linear when the count quadruples, whatever the machine. An absolute
  threshold would either fail on a slow box or pass on a fast one after a
  real regression.
- Builds are out-of-source (`out/`, ignored); the source tree never
  contains build products.

Visual Studio remains a first-class way to work — it opens a CMake
folder natively, with debugging and IntelliSense intact. It just stops
being load-bearing.

## The tree

```
/
├── CMakeLists.txt          the root build file: lists the targets, nothing else
├── CMakePresets.json       the configurations: debug and release for each
│                           of the four render backends on Windows, SDL3
│                           GL/Vulkan/null presets for Linux and GL/null presets
│                           for macOS, the browser builds, and native-null ASan
│                           qualification
├── vcpkg.json              the bought edge, declared (T9)
├── cmake/                  the shared settings target, helper modules
├── engine/                 the product
│   ├── math/               LabradorMath — depends on nothing, and links
│   │                       nothing: no SDL3, no D3D11, no Windows
│   ├── core/               game loop, fixed-step timing, states, services,
│   │                       registries, the thread pool and the partitioner
│   │                       that slices its work, reading numbers out of a
│   │                       file, random numbers that match across platforms
│   ├── render/             the Renderer, cameras, viewports, colours, fonts,
│   │   │                   the file readers and the quad arithmetic — every
│   │   │                   decision that shows on screen
│   │   ├── sprite.hlsl     the sprite shader, compiled at build time by fxc
│   │   │                   for Direct3D 11 and by dxc for Vulkan — two
│   │   │                   backends, two compilers, a profile each
│   │   ├── post_frame.hlsli the post stage's frame, compiled the same way
│   │   ├── materials/      post materials, one function each in that frame
│   │   ├── d3d11/          the D3D11 backend: a device, buffers, five states
│   │   ├── gl/             the OpenGL backend: 3.3 core through WGL on
│   │   │                   Windows (default), SDL3 on Linux/macOS (and opt-in
│   │   │                   Windows), and WebGL2 in a browser — one context
│   │   │                   file each (`wgl_context.cpp`, `sdl_context.cpp`,
│   │   │                   `web_context.cpp`), and the same shader in GLSL
│   │   │                   under a #version line per context
│   │   ├── vulkan/         the Vulkan backend: the one API that reaches
│   │   │                   other platforms, and the one where the
│   │   │                   presentation engine rather than the window says
│   │   │                   the size changed
│   │   └── null/           no graphics API at all: it records what it was
│   │                       asked to draw, so a test can assert drawing on a
│   │                       machine with no driver
│   ├── collision/          contacts, the broad phase that prunes the pairs,
│   │                       the narrow phase, manifolds, resolution
│   ├── scene/              Scene: the object list, the view list, the tick
│   │                       phases, the per-view draw fan-out and the cull
│   ├── input/              devices: polling, deadzones, press edges, typed
│   │                       text, the direction a stick or a d-pad is
│   │                       pushed, and a pad's two rumble motors, sent a
│   │                       bounded request through the same backend that
│   │                       reads it. Four devices, one API shape, two ways
│   │                       in — the pads are read from a backend, the
│   │                       keyboard, mouse and touch are fed from the
│   │                       window (see below). The action map is deliberately not built
│   │                       - bindings and any rebinding are the game's
│   │                       (PHILOSOPHY, The boundary), so a client that
│   │                       rebinds keeps its own table (T1), and how it
│   │                       combines sources is its own rule. A Direction
│   │                       is not an action map: it names what a
│   │                       device did, not what the game calls it
│   │   ├── sdl3/           the SDL3 gamepad backend on desktop (Windows,
│   │   │                   Linux and macOS). The fed devices have no backend
│   │   │                   to select because their platform edge is the window
│   │   └── web/            the browser Gamepad API, which is polled exactly
│   │                       as SDL3 is
│   ├── audio/              playback, mixing, and streamed Ogg Vorbis music.
│   │   │                   AudioDevice is the seam and it is the whole of
│   │   │                   what an audio API does - open a container, find a
│   │   │                   name in it, build a voice, and start, stop, adjust
│   │   │                   or report one. Which wave a name means, which
│   │   │                   handles are valid and where a level is clamped are
│   │   │                   above it, and so is the .xwb reader, engine code
│   │   │                   as render/'s readers are
│   │   ├── sdl3/           the SDL3 backend and software mixer on desktop
│   │   │                   (Windows, Linux and macOS), using the engine's
│   │   │                   .xwb, .wav and Ogg Vorbis readers
│   │   ├── webaudio/       the browser's Web Audio, through the engine's
│   │   │                   .xwb reader. Its AudioContext is made on the
│   │   │                   page's first key, click or touch, which is when
│   │   │                   a browser first allows a sound
│   │   └── null/           no audio API at all: it records what it was asked
│   │                       to play, so a test can assert playing on a machine
│   │                       with no sound card
│   ├── ui/                 widgets, focus, controller navigation
│   ├── assets/             JSON loading, resource loaders, manifest, factories
│   └── app/                the application shell: window, device, services,
│       │                   main loop, state stack. window.h is neutral and
│       │                   stays here, with the platform behind it below
│       ├── win32/          the default Windows window: the pump, and every
│       │                   message translated into WindowNotify
│       ├── sdl3/           the SDL3 desktop window (default on Linux/macOS,
│       │                   opt-in on Windows via LABRADOR_WINDOW_BACKEND=sdl3)
│       └── web/            the page's canvas: its DOM events translated the
│                           same way, and a frame loop the browser owns
├── samples/               a starter, a whole game, focused guide examples
│                           and components to copy
│   ├── minimal/            the new-project template: the smallest thing
│                           that runs, and the one you copy. The
│                           paint-shooter that used to sit beside it under
│                           game/ is its own repository now, and consumes
│                           this one as a submodule
│   ├── collision/          layers, wall resolution and a trigger
│   ├── audio/              original playable tones and a sound bank
│   ├── local_multiplayer/  two players and two views of one world
│   ├── components/         pieces a game copies rather than links - an
│                           option row, a slider - each with its tests,
│                           and a gallery that shows them running
│   └── linesweeper/        a whole game, and the one you read. Three
│       ├── rules/          layers: rules/ links nothing, so the game is
│       ├── presentation/   playable from tests/ with no device;
│       └── states/         presentation/ reads a world and draws it; and
│                           states/ is the only place that includes both
│                           rules/ and engine/. Its own README records the
│                           decisions behind it
├── tests/                  module tests and sample behavior tests; collision
│   ├── app/                and audio examples keep theirs beside the sample
│   ├── asan/               AddressSanitizer detection probe
│   ├── assets/
│   ├── audio/
│   ├── collision/
│   ├── core/
│   ├── input/
│   ├── linesweeper/        the falling-block game and its particle field,
│   │                       in two targets: one links LineSweeperRules and
│   │                       no engine, the other links the engine and still
│   │                       needs no device
│   ├── local_multiplayer/  input ownership, cameras and per-view drawing
│   ├── math/
│   ├── minimal/            minimal sample smoke/state checks
│   ├── render/
│   ├── scene/
│   ├── ui/
│   └── web/                shared browser page runners, protocol helpers, and bundle drivers
├── bench/                  complexity gates beside ctest, plus the explicit
│                           hardware frame-cadence executable outside it
├── tools/                  development operations outside the product targets
│   ├── browser_debug/      extension setup for browser debugging sessions
│   ├── checks/             CI and local lint checkers (lint_local.py, check_*.py)
│   ├── ci/                 CI download, retry, gap/failure reporting, master_watch
│   ├── cloud_performance/  frozen EC2 reference measurement lane
│   ├── consumer_check/     starter ZIP, FetchContent and installed-game checks
│   ├── dev/                standalone utilities (build_cost, grid_sheet, lan_serve)
│   ├── flash_check/        WCAG flash analysis over captured frames
│   ├── ios_simulator/      iOS Simulator pilot driver
│   ├── lib/                shared helpers (git_local, strict_json, deterministic_zip)
│   ├── linesweeper_capture/ exact, repeatable images of the sample, for
│   │                       the website: a scripted match through the rules,
│   │                       drawn on a device and read back
│   ├── release/            release check, counters, rebuild and samples packager
│   ├── save_check/         save-recovery checks and browser reload drivers
│   ├── tests/              offline Python unit tests grouped by domain subpackage
│   ├── verify/             change planner, verification runner, ASan & D3D checks
│   ├── web_bundle/         a browser sample's bundle, for a host site
│   └── web_pacing/         browser frame-pacing instrumentation and analysis
├── external/               third-party source: rapidjson. SDL3, lodepng, stb
│                           and doctest are vcpkg packages (vcpkg.json)
├── website/                the public website, built with npm and never by
│                           CMake. It reads docs/design/, the samples and the
│                           engine headers from this same checkout, so what it
│                           publishes is the revision it was built from
├── .github/workflows/      CI: the engine, and the website beside it
└── docs/
    ├── design/             philosophies, conventions, this document
    ├── effects.md          post-processing and render-target specification
    ├── features/           bounded feature notes and candidate dispositions
    ├── hygiene/            code-hygiene lane and file-length audits
    ├── ops/                CI, dependency, release and enumeration procedures
    ├── performance/        scoped benchmark reports and measurement decisions
    ├── port/               browser, mobile and pacing port plans and status
    ├── product/            personas, journeys, gaps, stories and live backlog
    ├── review/             INDEX.md, live STATUS ledgers, colourwars-reports/,
    │                       and active Vulkan validation recipe
    ├── survey/             dated whole-tree surveys and their status records
    ├── verification/       verification guide, ASan, weekly, software-D3D
    │                       policies and release qualification records
    └── website/            website plan, inventory, versioning and triage
```

Every target directory owns its own `CMakeLists.txt`; the root file only
lists them. Every file picks its home the day it is created.
Platform-specific code
lives only in the backend subfolders (`render/d3d11/`, `audio/sdl3/`,
`audio/webaudio/`, `input/sdl3/`, `app/win32/`, `app/sdl3/`, `app/web/`), behind
engine-owned interfaces, so a second platform is an addition, not a rewrite. The
last of those is the shell's window, and it is named here rather than left to be
discovered. `app` is already the one module allowed to depend on everything,
PHILOSOPHY lists windowing alongside the rendering backend as platform code at
the edge, and the seam is the same shape as the others — `Window` translates
messages and `WindowNotify` is what the owner implements, so nothing above it
names a platform type. `app/window.h` is neutral, `Window` holds an `Impl` that
`app/win32/`, `app/sdl3/` and `app/web/` each define, selected by
`LABRADOR_WINDOW_BACKEND` (`win32` default on Windows, `sdl3` default on
Linux/macOS and opt-in on Windows, `web` on Emscripten).

**This paragraph used to say that when a second platform arrived the pair
would move down a folder without renaming the class or touching a call
site, and that move is the one the build refuses.** The include check
fails any file outside a platform folder that includes a header inside
one, and `app/application.h` includes `window.h`, so a `window.h` in
`app/win32/` would have made the shell's public header a platform header.
The class name survived by the shape `GamepadReader` and `ThreadPool`
already had — a neutral header and an `Impl` per platform, for one
pointer hop on a path that runs once per message. The call sites did not
quite: the constructor lost the two Win32 arguments it took, and
`Application::initialize` lost the same two, which was a source break
for every client and was made once, deliberately (docs/port/web.md, D2).
The check refused the move before anybody had argued for it, which is
what a check is for.

That third case now carries three of the four input devices, and the
asymmetry is worth stating because it looks like an inconsistency and is
not. A gamepad is **read**: `input/sdl3/` asks SDL3 (or `input/web/` asks the
browser Gamepad API) for a complete snapshot whenever `Gamepads::poll` wants
one, and owes the window
nothing. A keyboard, a mouse and a touchscreen are **fed**: they reach a
Win32 program only as messages in a window's queue, and a page only as
events on its canvas, and one of their channels — typed text — cannot be rebuilt from
device state at any price, because the shift resolution, the key repeat,
the dead keys and the IME have all happened inside the OS or the browser
before the character exists. The wheel is the same
shape for a different reason: it has no position to sample, only deltas
that are gone if nobody was listening. Touch is fed for a third reason:
a tap can begin and end between two frames, and only the messages saw it.

So the flow for those three is `app → input`, never the reverse. `Window`
translates the messages into `Key`, `MouseButton` and touch points in
client pixels — the engine's own names, so nothing above the window meets a
`VK_` constant, a DOM key code, a UTF-16 code unit or a pointer type, and
neither window lets one touch arrive a second time as the mouse input its
platform synthesises from it — `WindowNotify` carries them out, `Application` forwards them
into the devices, and the devices latch them into frames. The module
table is untouched by all of it: `input` still depends on `core` and
`math` alone, and nothing in it knows a window exists.

What a game sees is the same shape for all four devices — `state`,
`previous_state`, `held`, `pressed`, `released`, and an edge that
requires the device to have been live on both frames. That last rule is
`gamepad.h`'s, transplanted: a pad that was unplugged and a window that
lost the foreground produce the identical phantom press, and a client
should not have to learn two spellings to suppress one bug.

Those interfaces are **concrete classes, not abstract bases with vtables.**
The platform implementation is selected at build time. `Renderer` is declared
once in `engine/render/renderer.h`; a backend folder defines it. The two
things the seam exists for — headless tests and an eventual second
platform — are served by build-time selection for rendering and audio.
A virtual call per sprite is a tax on the
frame loop that T8 does not permit, and a compile-time choice fails at
link rather than at run time (T5). Promoting a concrete class to an
interface later is mechanical and changes no call site, so that option is
held, not spent — the same escalation as promoting a folder to a library.

`GamepadReader` also accepts a `ScriptedGamepadSource` explicitly at
construction. A consumer's fixture needs chosen snapshots and observable
output while linking the same engine library as its game, so this source is
available beside the configured SDL3 or web implementation. It constructs
and calls no platform pad backend. The source owns copied snapshots, a
controlled clock and bounded records; the reader borrows it, and
`ApplicationOptions::scripted_gamepad_source` selects that same path for the
shell. Ordinary construction retains the configured backend. This bounded
construction choice adds no action map, replay format or process-global
override, and changes no module dependency.

## Modules

A module is a folder inside `engine/`, not a build target. The walls
between modules are include discipline — every include names its module
(`#include "engine/collision/narrow_phase.h"`, see
[CONVENTIONS.md](CONVENTIONS.md)) — and review enforces the direction
below. If a wall ever needs to be load-bearing, the escalation path is
known and cheap: promote the folder to a static library, as LabradorMath
already is (T5). That option is held, not spent.

| Module | May depend on |
|---|---|
| `math` | nothing — and it links nothing, which is what makes this true |
| `core` | math |
| `collision` | core, math |
| `render` | core, math, lodepng, stb — D3D11 inside `d3d11/`, OpenGL inside `gl/`, Vulkan inside `vulkan/`, nothing inside `null/` |
| `scene` | core, math, collision, render |
| `input` | core, math — SDL3 inside `sdl3/`, the browser Gamepad API inside `web/` |
| `audio` | core, math, stb — SDL3 inside `sdl3/`, Web Audio inside `webaudio/`, nothing inside `null/` |
| `ui` | core, math, render, input |
| `assets` | core, math, render, audio, rapidjson |
| `app` | everything |

Dependencies point one way — toward `math` — and never sideways in a
cycle. `core` is the only module everything may lean on. Three modules
lean on peers, for the same kind of reason: `ui`, because widgets
genuinely are rendering plus input; `scene`, because a scene genuinely is
an object list plus a sweep plus a fan-out; and `assets`, because a loader
has to know what it is building.

`Scene` is why `scene` is a folder and not a file in `core/`. The review
filed it as `core/scene.*`, written before `collision/` existed. It cannot
go there: a scene owns collision objects and sweeps them, and `collision`
depends on `core`, so `core → collision` would close a cycle — and it
drives the renderer, which `core → math` does not allow. Both walls are
real, and a module is a folder, so the cheap answer is the right one.

Nothing points back at `assets`, and that is what keeps its arrows from
closing into a cycle. Resource types are passive: a sprite sheet is
handed its frame table and a sound bank its effect instances, already
parsed. No type on the draw path reads a file, so `rapidjson` reaches
`assets` and stops there — drawing a sprite does not compile a JSON
parser. It is a `SYSTEM PRIVATE` include on the engine, and that is now
literally true rather than nearly true: `assets/json.h` hands out
`JsonDocument` and `JsonValue`, whose only rapidjson is a `void*`
recovered inside `json.cpp`, so no engine header names the parser and no
client needs it to include one. `tests/assets` used to ask for rapidjson
on its own account and no longer does, which is the check. `assets/json.h` also provides `JsonWriter` and `write_json_file` for writing
JSON without exposing rapidjson headers to callers.

`JsonValue` is also the module's answer to a question every loader had
answered separately, or not at all. rapidjson's accessors assert on a
missing key or a wrong type, `NDEBUG` disarms the assert, and content
files are the one input a person types by hand — so an unchecked read is
a stopped debug build and a null dereference in a shipped one. Every
accessor on `JsonValue` checks, and throws naming the file and the
position in it (`'./levels/turbulence.json': collision_objects[17] has no
'colour'`), which is T6 applied to the input most likely to be wrong.
`where()` hands the same position to a caller with its own reason to
reject what it read — an unknown colour name is a content mistake exactly
like a missing key.

**A backend keeps its implementation files inside its own folder.**
A backend supplies `renderer.cpp`, `render_resources.cpp` and
`texture_factory.cpp`, plus the part of its API that is not about drawing: one
file, or for `render/gl/` one per platform it reaches (`wgl_context.cpp` for a
Win32 window, `sdl_context.cpp` for SDL3, `web_context.cpp` for a WebGL2
canvas), of which a build compiles exactly one, plus whatever it needs to build
its shader. A backend may split out private helpers and owners of API objects
whose lifetime its renderer still coordinates, such as
`d3d11/sprite_pipeline.{h,cpp}`, `d3d11/post_stage.{h,cpp}`,
`d3d11/draw_list.cpp`, `gl/post_stage.{h,cpp}`, `gl/draw_list.cpp`,
`vulkan/pipelines.{h,cpp}`, `vulkan/vulkan_device.{h,cpp}`,
`vulkan/device_setup.{h,cpp}`, `vulkan/draw_list.cpp`, and
`vulkan/post_stage.cpp` (non-exhaustive).
`render/gl/` is one backend with three contexts rather than three backends because everything that
draws is the same across them, which `docs/port/web.md` argues as D1.
`texture_factory.cpp` is there because exactly one step of loading content names a graphics
type — turning already-decoded bytes into a texture. Working out the path and
reading the file are `render/resource_factory.cpp` and the readers beside it,
written once for every backend.

**What a backend needs to build its shader is not always in its folder, and
that is the one thing above it that is shared rather than written twice.**
`render/sprite.hlsl` is compiled by two backends — at `4_0_level_9_1` for
D3D11 and `6_0` for Vulkan, into two byte arrays that never meet — because the
source they compile is character for character the same file. D3D11 goes through
`fxc` and produces DXBC; Vulkan goes through the Vulkan SDK's `dxc` and produces
SPIR-V, which is a different compiler and a different intermediate for one
unchanged source. A backend owns the profile it asks for and the binding it gives
the shader's `b0` — a constant buffer on D3D11, a uniform buffer at a shifted
descriptor binding on Vulkan — and it does not own the arithmetic, which is the
same rule as everything else on this page. The post stage's
`render/post_frame.hlsli` and its materials are compiled by the same two
backends under the same rule, and GL carries both shaders as hand
transliterations beside each other in its folder.

A game's post material follows the same frame. `labrador_add_material` wraps
one HLSL pixel function and generates a `MaterialSource` byte header for the
selected backend: fxc produces Direct3D bytecode, dxc produces SPIR-V, and
spirv-cross translates that SPIR-V to desktop GLSL or GLSL ES for WebGL2.
These tools run on the build host, including when the game targets wasm;
the optional vcpkg `materials` feature supplies dxc and spirv-cross. A game
that uses only built-in effects needs neither new tool. The renderer copies
each source and owns its `MaterialHandle` and backend pipeline for its lifetime,
including recreating it after device or context loss. No backend type enters
the game's C++.

**There are four backends**: `render/d3d11/`, `render/gl/`, `render/vulkan/`
and `render/null/`, chosen by `LABRADOR_RENDER_BACKEND` at configure time. The
first three are held to the same `RenderPixelTests` and to the same images in
`tests/render/golden/`; the fourth has no graphics API and records what it was
asked to draw, which is what makes drawing assertable where there is no driver.
Nothing outside any of the four folders names it, which is what makes selection
a list of files rather than a set of `#ifdef`s.

(`render/d3d12/` previously validated explicit engine-owned fence
synchronisation; it was removed in `v0.5.0` after Vulkan carried that role
alongside cross-platform reach.)

**Vulkan carries cross-platform reach and explicit synchronisation**, and it
still found a term the seam had never been asked.
`render/vulkan/` is here because Vulkan is the single API meant to carry the
engine to Android, Linux and — through MoltenVK — the Apple platforms, so an
engine that has it needs no further backend per platform to get there;
`docs/port/android.md` is where that is argued and where the rest of such a
port is costed. What it tested on the way in was **who says the window
changed**. Every other backend learns it
from the shell's window — Win32's messages, or in a browser the web window
measuring the canvas once a frame — and `Renderer::window_size_changed` is
written entirely in terms of
a caller that already knows; Vulkan's presentation engine answers
`VK_ERROR_OUT_OF_DATE_KHR` from an acquire or a present with no window message
anywhere near it. The contract held, because the frame is drawn into an image
the engine owns and blitted into a swapchain image at present, so what goes
stale is not what the seam calls the back buffer —
`render/vulkan/device_resources.h` carries that argument and it is the largest
decision in the port. It is also the one backend whose toolchain is not already
on the machine: SPIR-V at build time means the Vulkan SDK, which
`cmake/compile_shaders.cmake` states as the tax it is.

**`audio` is the second module with a seam and several backends, and it is the
one that shows the rule is about modules rather than about `render`.**
`engine/audio/audio_device.h` is a concrete class chosen at build time by
`LABRADOR_AUDIO_BACKEND`, exactly as the renderer is, with `audio/sdl3/` and
the browser's `audio/webaudio/` behind it and `audio/null/` — which records
what it was asked to play — as the headless implementation PHILOSOPHY requires
of every seam. What is *above* the
seam is the part worth stating, because it is where the cut was argued: which
name means which wave, which handles are valid, the clamp that folds a
volume into [0,1] and a pitch and a pan into [-1,1], and the sound group's
volume multiplied into every level a bank sends, are all engine arithmetic
and sit above the test for whether there is anything to play. Below it is what
an audio API actually does and nothing else. **The file-bank route delegates
its container**: `open_wave_bank` takes a directory and a bank
name, never a file name, so the extension and the reader are the backend's —
an `.xwb` on `sdl3/` and on `webaudio/`, and on `null/` the list of wave names the definition
JSON gave it, because that JSON is content this engine parses and the container
is not. What the format *is* the engine still writes down once:
`audio/xwb_file.h` reads an `.xwb` into 16-bit samples for every backend that
reads it, as `render/dds_file.h` reads a texture for every backend.

`open_memory_bank` takes the common owned `WaveBankData` instead. Its signed
16-bit PCM and frame-based loop regions are independent of a file container;
`audio/wav_file.h` supplies the bounded RIFF/PCM reader and generated sounds
use the same data. SDL3 retains owned PCM16 frames in its software mixer, Web
Audio copies into owned AudioBuffers, and null retains samples and metadata for
recording. No caller storage is borrowed after the call. The `wave` asset kind
builds a one-wave bank without a separate authoring tool, and `music` manifest
entries stream Ogg Vorbis audio via `stb_vorbis` (`audio/music_stream.h`,
`audio/ogg_vorbis_stream.h`).

A backend may publish a second header beside `backend.h` **as long as it names
no backend type** — `render/null/recording.h` is one, `audio/null/recording.h`
is the other, and both are meant to be included by tests. The rule
`cmake/check_engine_includes.cmake` enforces is the *folder*, not one filename
in it: any subfolder of an engine module — those of `render/`, `audio/`,
`input/` and `app/` are the ones there are — **is** a backend or platform folder
and its headers are its own, so a file outside one that names any header in it
fails the build.
It was written as `backend.h` by name once and that left `device_resources.h`
beside it as the way through. `assets/` declares which manifest entries become
textures and fonts and calls `render/resource_factory.h`, whose declarations
name nothing a backend owns.

**No engine file outside `render/<backend>/` includes the backend header, and
`cmake/check_engine_includes.cmake` fails the build for one that does.** The
shell is not an exception to that: it passes its window handle to
`Renderer::create_device` as a `void*`, because a window handle is not a
graphics type — it is this platform's window, and the backend casts it back.

The check reads literal, single-line, forward-slash includes in engine `.h`
and `.cpp` files. Backend targets are `.h` files anywhere below the owning
`engine/<module>/<backend>/` subtree; a nested source in that same subtree
may include them too. Dot components are normalized first. A spelling that
normalizes to `engine/...` uses the repository root alone. Other explicit
`./` or `../` relative operands are checked against the repository root and
the including file's directory. The source-directory interpretation identifies
a backend only when its owning module/backend directory exists; the header
itself need not exist. This avoids inventing a backend from a dotted vendor
path. Arbitrary vendor tokens such as `<rapidjson/error/en.h>` are not treated
as paths below the including file. A generated header in an
owning backend's build tree follows the same root spelling without having to
exist in the source tree. The game wall retains the named `game/` rule,
including leading parent components, and normalized paths that reach that
known tree; it does not guess other client folder names.

This is a source lint: macro includes, line continuations, block-comment
preprocessing, symlink resolution, arbitrary compiler search paths and
transitive includes are outside it. Inactive conditional branches are still
read. Tests are outside its engine source scan and may include the null
recording headers. `cmake/check_engine_include_fixtures.cmake` checks allowed
and refused forms without a compiler and retains its synthetic trees in `out/`.

The rule is about *any* file, and it is worth saying because it was once
written as a count of implementation files. Counted that way it missed the
include that carried the backend furthest: `assets/resource_loader.h` named
`ID3D11Device1` in a constructor, and `app/application.h` includes it, so
`<d3d11_1.h>` reached every state file in every client without anyone
choosing that. A header carries a backend further in one line than a
translation unit can, so the check reads both — and being a check rather than
a paragraph is the point (T5).

**The shell asks the machine two questions, once each, and each answer
decides one thing.** Where the executable is decides where content is found
(`content_root.h`). `ApplicationOptions::max_threads` defaults to the
logical-processor count and sizes the thread pool. It does not size
anything else, and it used to size two other things: the renderer's view
capacity and — through `ThreadPool::max_num_threads` — the partition
count. Those are three questions with three different right answers. A
pool's ceiling is a property of the machine; a view capacity is a property
of the *layout*, four for split-screen and one for a sample, on any
machine; a partition count is a property of the work. The conflation was
not untidy but expensive, because view capacity is what sizes the per-view
recording state before a frame starts, and on an integrated GPU that state
comes out of the same memory the game runs in.

`app` sits at the top and is the one module allowed to depend on all of
them, because assembling them is the whole of its job: it opens the
window, creates the device, constructs every service once, runs the loop
and owns the state stack. Nothing in the engine may point back at it —
that is the rule that keeps "depends on everything" from meaning "cycle
with everything", and it is what lets a game link the engine and use as
little of `app` as it likes.

## A game project

For readers arriving from Unreal, the translation:

| Unreal | Labrador |
|---|---|
| Project (`.uproject`) | a folder: a short `CMakeLists.txt`, a `main.cpp`, a `content/` directory |
| Module (`Build.cs`) | an engine folder with a fixed dependency direction — users don't write modules |
| Plugin | none. Mechanisms enter the engine by design (T1), not through a plugin registry |
| Content browser + `.uasset` | `content/`: plain JSON and standard formats, walked by the manifest (T7) |
| Blueprint | C++ against the engine API (T10) |

A project is an ordinary C++ application that links two static
libraries. There is no project file format, no generated game C++, no
module manifest — the `CMakeLists.txt` names the sources, links the
engine and the shared settings, and puts the content beside the program,
which is all that building and running the game needs, and it registers
the game's own tests with CTest. Its install rules stage the release
folder a player gets: the program, the DLLs and runtime it loads, the
content and the notices of what it carries. Starting
a game is copying `samples/minimal/`, renaming the target, and owning
everything inside — including the starter code the
sample exists to hand over (see Structural types in PHILOSOPHY.md).

Its anatomy is the sample's anatomy:

- **`main.cpp`** — constructs the application shell, hands it the first
  state. A browser build has **`main_web.cpp`** beside it, which does the
  same and keeps the shell in a static, because a browser's loop outlives
  `main`.
- **states** — the game's flow: menus, gameplay. The engine runs the
  state machine; the states are the game's.
- **objects** — types implementing `GameObject` / `CollisionObject` at
  whatever granularity the game chooses.
- **`content/`** — definitions, levels, tuning, assets. Data says *which*
  and *how much*; the code says *how* (T7).
- **optional `shaders/`** — HLSL pixel functions for post-processing. The
  build wraps each in the engine's material frame and embeds compiled bytes;
  the game owns the look and C++ chooses when to apply it.
- **rules and tests** — the game's rules in a library that links the
  maths and not the engine, a doctest target that runs them with no
  window and no device, and a `--smoke-test` switch that starts the game
  hidden, draws a few frames and quits, registered as a test beside it.
- **the shared settings target** — `labrador_settings` supplies required
  language, ABI, floating-point and platform flags; strict warnings
  (`labrador_strict_warnings`) are opt-in for consumer games (T5).

## The boundary

The engine provides mechanism; the game provides policy (T1). They meet
at a seam made of three small interfaces and of data the engine routes
but never interprets. Engine headers contain no game nouns; the litmus
test lives in PHILOSOPHY.md (The boundary).

```mermaid
flowchart LR
    subgraph ENGINE["the engine — mechanism"]
        scene["Scene, game loop,<br/>fixed-step timing"]
        collision["collision detection<br/>and response"]
        render["renderer, cameras,<br/>viewports, split-screen"]
        input["input devices:<br/>polling, deadzones, edges"]
        audio["audio playback<br/>and mixing"]
        assets["asset loading,<br/>registries, JSON"]
        states["state machinery"]
        widgets["widgets, focus,<br/>navigation"]
    end
    subgraph SEAM["the seam"]
        interfaces["small interfaces<br/>GameObject · CollisionObject · State"]
        data["uninterpreted data<br/>layers and masks · opaque tags<br/>string keys · spawn groups"]
    end
    subgraph GAME["the game — policy"]
        match["the match: rounds,<br/>win conditions, scoring"]
        meaning["what collides with what,<br/>and what a hit means"]
        drawn["what is drawn: sprites,<br/>HUD, menu content"]
        actions["which actions exist,<br/>and their bindings"]
        sounds["which sounds play,<br/>and when"]
        content["the content: definitions,<br/>levels, tuning"]
        flow["the states: menu flow,<br/>gameplay flow"]
    end
    ENGINE --- SEAM --- GAME
```

Everything the game is — to the engine — is a set of states plus
content. There is no `IGame` to implement, no engine `Player`, `Level`,
`Match` or `Team` (Structural types, PHILOSOPHY.md): the boundary is not
just where the code splits, it is where the vocabulary splits.
