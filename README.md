# Labrador

A small, readable **C++20 2D game engine** with explicit lifetimes, a `const`
`draw()` contract, built-in split-screen multi-view rendering, and zero-window
deterministic rules testing. Built from source with CMake and vcpkg for
**Windows** (Direct3D 11, OpenGL 3.3, Vulkan), **Linux** (OpenGL 3.3 and
Vulkan via SDL3), **macOS** (OpenGL 3.3 via SDL3), and **desktop browsers**
(WebGL2 + Web Audio via Emscripten). MIT-licensed.

- **Website & API reference:** [labradorengine.com](https://labradorengine.com/)
- **Quick start:** [Get Started](https://labradorengine.com/docs/get-started/)
  (starter ZIP with `build.cmd` / `test.cmd` / `play.cmd`,
  [GitHub template repository](https://github.com/matt439/labrador-starter-template),
  Git submodule, or CMake `FetchContent`)
- **Live browser demo:** [Play LineSweeper](https://mattharding.dev/demo/linesweeper/)
  (a complete falling-block sample built on Labrador)

<img src="website/src/assets/captures/linesweeper-play.png" width="1280" height="720" alt="LineSweeper: a scripted October 2026 frame with a yellow square above a multicoloured block stack, beside hold and next-piece slots and a score of 4694.">

*LineSweeper: a scripted 1280×720 D3D11 Release frame from the
[reviewed capture set](docs/website/plan.md), made with
[LineSweeperCapture](tools/linesweeper_capture/README.md).*

## What a game looks like

```cpp
#include "engine/app/application.h"
#include "engine/core/state_context.h"
#include "engine/input/keyboard.h"
#include "engine/render/label.h"
#include "engine/scene/scene.h"

using namespace labrador;

class PlayState : public State
{
public:
	explicit PlayState(Application* app) : app_(app) {}

	void init() override
	{
		const Vector2F size = app_->resolution_manager()->resolution_vec();
		scene_ = std::make_unique<Scene>();
		greeting_ = scene_->add(std::make_unique<Label>(
			"Hello from Labrador.", "body", position_,
			app_->render_resources(), Colour::white));
		scene_->end_tick();
		scene_->add_view(Viewport(RectangleF(Vector2F::zero, size)));
	}

	void update(float dt) override
	{
		const Keyboard& kb = *app_->keyboard();
		if (kb.pressed(Key::escape)) { app_->quit(); return; }
		if (kb.held(Key::right)) { position_.x += 240.0f * dt; }
		greeting_->set_position(position_);
		scene_->update(dt);
		scene_->end_tick();
	}

	void draw(Renderer& renderer) const override
	{
		scene_->draw(renderer);
	}

private:
	Application* app_ = nullptr;
	std::unique_ptr<Scene> scene_;
	Label* greeting_ = nullptr;
	Vector2F position_{120.0f, 120.0f};
};
```

## How Labrador compares

| | Labrador | Raylib | SDL3 | SFML 3 | Godot |
|---|---|---|---|---|---|
| **Model** | C++20 static library, explicit ownership, `const draw()` | C immediate-mode global state | C platform/window/input/GPU primitives | C++20 window, 2D graphics, audio | Full visual editor + GDScript/C# |
| **Multi-view / split-screen** | Built-in `Scene` multi-camera view fan-out | Manual render-texture / camera loops | DIY | Multiple `sf::View`s | SubViewports in scene tree |
| **Headless rules testing** | First-class (`LabradorMath` has zero deps; null render/audio backends) | Manual | Manual | Manual | Headless CLI / scene runner |
| **Platforms today** | Windows, Linux, macOS (SDL3), WebGL2 | Desktop, Web, Mobile | Desktop, Web, Mobile, Consoles | Desktop, Mobile | Desktop, Web, Mobile |
| **Non-goals** | No editor, no scripting, no 3D, no online | No editor | Not an engine | No editor | Batteries-included |

Choose Labrador when you want ordinary C++20, explicit data ownership, a
readable ~63k-line engine you can step into in a debugger, and deterministic
unit-testable game rules. Choose Godot if you want a visual editor or scripting;
see [Why Labrador?](https://labradorengine.com/why/) and
[What Labrador is not](https://labradorengine.com/#what-labrador-is-not).

## Samples and real client

Labrador's API is pressure-tested by
[ColourWars](https://github.com/matt439/ColourWars), a separate split-screen
paint-shooter that consumes this repository as a Git submodule (nothing in this
repository depends on it — see [The wall](#the-wall)).

Six samples ship in this repository:
- `samples/minimal` — starter template (~1,000 lines of C++ including rules
  tests, smoke test, and WebGL2 entry point).
- `samples/linesweeper` — complete falling-block game with a zero-dependency
  rules library tested byte-for-byte in `ctest` ([README](samples/linesweeper/README.md)).
- `samples/collision`, `samples/audio`, `samples/local_multiplayer` — focused
  examples for collision layers/contacts, XWB/WAV/streamed Ogg Vorbis music +
  `SoundGroup` mixing, and split-screen views.
- `samples/components` — eleven copyable UI/input components (option row, slider,
  text field, pointer capture, binding row/label, touch button/stick, nine-slice,
  animation preview, shape outline) plus a gallery demonstrating `set_clip_rect()`
  and `JsonWriter` + `user_save_directory()` persistence
  ([README](samples/components/README.md)).

```
engine/    ~63k lines   ten modules with a fixed dependency direction
samples/                starter template, LineSweeper, focused examples, copyable components
tests/     ~60k lines   doctest unit, pixel, and browser suites run by ctest
bench/                  complexity-class benchmarks run by ctest
docs/                   design docs, backlog, port plans, and live review ledgers
website/                public docs and API reference, built from this checkout
```

- **[docs/design/PHILOSOPHY.md](docs/design/PHILOSOPHY.md)** — tenets T1–T12
  and permanent non-goals.
- **[docs/design/ARCHITECTURE.md](docs/design/ARCHITECTURE.md)** — module
  table, dependency rules, and build enforcement.
- **[docs/design/CONVENTIONS.md](docs/design/CONVENTIONS.md)** — naming, file
  layout, and comment rules.

## Building

**Windows, Linux, macOS, and desktop browsers** (SDL3 desktop window, input,
and audio on Windows/Linux/macOS; see [BACKLOG.md](docs/product/BACKLOG.md)).
The renderer has four compile-time backends selected via
`LABRADOR_RENDER_BACKEND`: Direct3D 11 (default on Windows), OpenGL 3.3 core
(WebGL2 in a browser), Vulkan, and a null backend that records draw calls with
no graphics API — with scissor clip rects, filled triangles/polygons,
game-owned offscreen render targets, and load-time TrueType font baking. Audio
is a separate seam: SDL3, Web Audio, or null, covering sound banks, WAV assets,
and streamed Ogg Vorbis music. All rasterizing backends share the same
pixel-test suite and checked-in golden images.

*Platform notes:* Proton, Steam Deck, Steam Remote Play Together, and mobile
phones are outside verified support today
([support boundary](https://labradorengine.com/why/#external-platforms-and-streaming),
[web port](docs/port/web.md), [Android plan](docs/port/android.md)).
Ordinary Direct3D Release builds refuse known software adapters;
`LABRADOR_D3D_SOFTWARE_TEST=ON` explicitly enables Microsoft WARP for software
CI ([Direct3D software-test policy](docs/verification/render-software-tests.md)). Debug
retains WARP fallback.

Why each backend exists is in [ARCHITECTURE](docs/design/ARCHITECTURE.md),
*Modules*; where the browser build stands is in
[docs/port/web.md](docs/port/web.md), and Vulkan's route to other platforms in
[docs/port/android.md](docs/port/android.md).

### Prerequisites

#### Windows (primary, full hardware & CI qualification)

- **Visual Studio 2022 or newer**, with the "Desktop development with C++"
  workload. Ninja and CMake come with it.
- **The Windows 10/11 SDK**, for `d3d11.h` and friends, and for `fxc` — the
  Direct3D 11 backend compiles its shaders at build time (CMake auto-locates
  `fxc.exe` from installed Windows SDK folders as well as `PATH`). OpenGL's
  built-in shaders need no offline compiler.
- **The [Vulkan SDK](https://vulkan.lunarg.com/)**, with `VULKAN_SDK` set, and
  **only for the two Vulkan presets**. That backend compiles `sprite.hlsl` to
  SPIR-V using the SDK's `dxc` (not the Windows SDK's) —
  `cmake/compile_shaders.cmake` says how to tell them apart.
- **vcpkg**, with `VCPKG_ROOT` set. `CMakePresets.json` reads it for the
  toolchain file, and configuring fails without it. Visual Studio ships a copy
  at `<VS install>\VC\vcpkg` if you have no other.

#### Linux and macOS (SDL3 source-build tier)

- CMake 3.26+, Ninja, a C++20 compiler, `VCPKG_ROOT`, and SDL3's system build
  dependencies (see `.github/workflows/desktop-portable.yml`).
- `CMakePresets.json` defines `linux-{debug,release}-{gl,vulkan,null}` and
  `macos-{debug,release}-{gl,null}` (no macOS Vulkan presets).
- `.github/workflows/desktop-portable.yml` (non-required CI) builds and tests
  `linux-debug-null`, `linux-debug-gl`, and `macos-debug-null`. Physical
  Linux/macOS hardware qualification and desktop installers remain ahead.

#### Browser builds (Emscripten / WebGL2)

- **[Emscripten](https://emscripten.org/)**, with `EMSDK` set, and **only for
  the `wasm-*` presets**: the compiler, the toolchain file vcpkg chains to,
  and the Node the tests run under. On Windows, Visual Studio still puts CMake
  and Ninja on the path; on Linux/macOS, install CMake and Ninja via your
  package manager.
- The pixel tests, window input test, and sample page tests also want Chrome
  (or another Chromium named by `LABRADOR_TEST_BROWSER`) and are omitted from
  `ctest` when no browser is found.

Games may also write custom **post-processing shaders** in HLSL. Built-in
effects use the tools above; authoring a material for GL or WebGL2 additionally
needs dxc with SPIR-V support and spirv-cross on the build host. The optional
vcpkg `materials` feature supplies them; the [shader guide](https://labradorengine.com/docs/guides/your-shader/)
shows the feature, tool overrides and `labrador_add_material`. The starter
does not enable it unless a game opts in.

The standalone GL test builds, including wasm's WebGL2 presets, exercise
authored materials, so configure
them with `-DVCPKG_MANIFEST_FEATURES=materials` unless those host tools are
already installed. This does not change a starter project's default build.

Everything else — SDL3, doctest, lodepng, stb — is in `vcpkg.json` and is fetched
at configure time. rapidjson is vendored in `external/`.

### Configure, build, test

If you have not built C++ from a command prompt before, follow
[Get Started](https://labradorengine.com/docs/get-started/) instead: it gives
every step, what each prints and what each failure means. These are the short
commands for people who have. They run in Visual Studio's x64 Native Tools
Command Prompt (or a shell where `vcvars64.bat` has run), from the root of a
clone of this repository:

```
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --preset x64-debug
```

Each Windows backend has a Debug and a Release preset: the unqualified pair
selects Direct3D 11, and `-gl`, `-vulkan` and `-null` select the other three.
On Linux, replace `x64-` with `linux-` for `-gl`, `-vulkan` and `-null` presets
(`linux-{debug,release}-{gl,vulkan,null}`). On macOS, replace `x64-` with
`macos-` for `-gl` and `-null` presets (`macos-{debug,release}-{gl,null}`).
The `-null` pair takes no graphics API and no audio API, so it runs end to end
on a machine with neither. A backend is chosen at compile time, so asking for
one that was not built is a missing symbol at link.

Fresh standalone native MSVC Release builds enable checked interprocedural
optimization; `-DLABRADOR_NATIVE_RELEASE_IPO=OFF` opts out. Debug, browser and
consumer-parent defaults are unchanged.
[The build policy](docs/performance/native-release-ipo.md) gives the opt-out,
consumer target recipe and qualification limits.

The presets put the build in `out/build/<preset>/`. The sample lands at
`out/build/x64-debug/samples/minimal/MinimalSample.exe` and runs from
anywhere — the build mirrors its content beside it. Under a `wasm-*` preset
it is `out/build/wasm-debug/samples/minimal/MinimalSample.html`, with its
content packed into the module beside it; serve that folder over HTTP and open
the page. LineSweeper also builds as an ES module for another site to host,
and the build bundles it into `out/build/wasm-release/web-dist/linesweeper/`:
the module, an example page that starts it on a click, the licence notices
for what it links, and a `BUILD.json` naming the commit it came from. CI keeps
that folder from every run ([web.md](docs/port/web.md), section 7).

If `cmake` is not on your `PATH`, the copy inside Visual Studio is at
`<VS install>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\`, and
`cl.exe` needs a `vcvars64.bat` shell.

## Using Labrador in a project

Pick the integration route that fits your workflow:

1. **Starter ZIP (no Git required):** Download `labrador-starter-vX.Y.Z.zip`
   from a GitHub release, extract it, and run `build.cmd` / `test.cmd` /
   `play.cmd` (or CMake presets directly).
   [Get the starter project](https://labradorengine.com/docs/get-started/starter/).
2. **Git submodule (`add_subdirectory`):** Pin Labrador as a submodule at
   `external/labrador` and add it before the target that links it:

   ```cmake
   add_subdirectory(external/labrador)   # defines LabradorEngine, LabradorMath and labrador_settings

   target_link_libraries(YourGame PRIVATE LabradorEngine labrador_settings)
   target_include_directories(YourGame PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
   ```

3. **CMake `FetchContent`:** Pull a tagged release (or local checkout) directly
   from CMake without a submodule, and optionally use `labrador_add_game`:

   ```cmake
   include(FetchContent)
   FetchContent_Declare(
       labrador
       GIT_REPOSITORY https://github.com/matt439/Labrador.git
       GIT_TAG        v0.5.0
   )
   FetchContent_MakeAvailable(labrador)

   include("${labrador_SOURCE_DIR}/cmake/add_game.cmake")
   labrador_add_game(YourGame NATIVE_MAIN main.cpp SMOKE_TEST)
   ```

   (`tools/consumer_check/fetchcontent_check.py --execute` verifies this route
   offline and end to end, including zero leaked engine tests.)

Five things worth knowing:

- **You get the library and nothing else.** The tests, the benchmark and the
  samples are behind `PROJECT_IS_TOP_LEVEL`, so consuming Labrador via
  `add_subdirectory` or `FetchContent` does not put this repository's test
  targets into your `ctest`, or its executables into your build.
- **`labrador_settings` comes from here, and only from here.** It carries the
  mandatory C++20, `/utf-8`, `/fp:precise` (or `-ffp-contract=off`), Emscripten
  and Win32 settings every linked target needs (ARCHITECTURE, The build).
  Warning-as-error flags live in `labrador_strict_warnings` (`PRIVATE` on
  `LabradorEngine`/`LabradorMath`), so consumer games choose their own warning
  policy or link `labrador_strict_warnings` explicitly. Do not define your own
  `labrador_settings` target — CMake will fail on the duplicate name.
- **Checked JSON reading and writing are built in.** `engine/assets/json.h`
  provides `read_json_file`, `parse_json`, `JsonWriter` and `write_json_file`,
  and `engine/app/content_root.h` provides `user_save_directory` and
  `sync_user_save_directory` for save paths. rapidjson is
  `PRIVATE` to `LabradorEngine` and no engine header names it.
- **You need your own include root.** Includes are written from the repository
  root (CONVENTIONS), so your own `#include "yourgame/thing.h"` needs the
  directory above `yourgame/` on the include path. Labrador publishes its root,
  not yours.
- **Optional boilerplate helpers.** `cmake/add_game.cmake` provides
  `labrador_add_game(...)` (cross-platform `INSTALL_RELEASE`, `ICON_FILE`,
  `WEB_PRELOAD_DIR`, `WEB_IDBFS_SAVES`) and `labrador_bundle_web(...)` for
  Emscripten release bundles; `engine/app/run_app.h` provides
  `labrador::run_app(...)`, `report_startup_error()`, `has_smoke_test_flag()`,
  and `wrap_smoke_test_state()`.

See the complete 4-file `FetchContent` recipe in
[Start your own project](https://labradorengine.com/docs/get-started/your-project/#alternative-cmake-fetchcontent)
(verified by `tools/consumer_check/fetchcontent_check.py`). `add_subdirectory`
or `FetchContent` alone does not configure. A consuming project also needs:

- **A top-level `vcpkg.json` naming the engine's dependencies.** vcpkg reads
  the manifest of the top-level project only, so Labrador's own
  [vcpkg.json](vcpkg.json) is not read when Labrador is a subdirectory, and
  the engine's `find_package(SDL3)`, under the default desktop audio and input
  backends, fails without one. Copy its dependencies and its
  `builtin-baseline`. `lodepng` decodes PNG textures; `doctest` is for your
  game's tests, as the minimal sample's are.
- **A configure preset that chains the vcpkg toolchain**: `toolchainFile` set
  to `$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake`, as every configure
  preset in this repository's [CMakePresets.json](CMakePresets.json) has.
- **Windows 10/11 SDK for Direct3D shaders.** The default Windows backend
  (Direct3D 11) compiles its shaders at build time with `fxc.exe`, which CMake
  auto-locates from installed Windows 10/11 SDK folders as well as `PATH`. The
  Vulkan backend needs the Vulkan SDK instead, as [Building](#building) says.

The website's walkthrough,
[Start your own project](https://labradorengine.com/docs/get-started/your-project/),
builds a project of this shape from an empty folder: Labrador as a submodule,
`samples/minimal` copied in as the game, and every file the project needs.
Each release's `labrador-starter-vX.Y.Z.zip` is the same project ready-made,
with the engine as a plain folder: it is made by
[tools/consumer_check/starter_zip.py](tools/consumer_check/starter_zip.py),
and [Get the starter project](https://labradorengine.com/docs/get-started/starter/)
builds it. The walkthrough's files are in [website/src/walkthrough/](website/src/walkthrough/), whose
README says how they were checked. `samples/minimal` is the starting point it
copies, not a consumer: it is built inside this repository, so it uses this
repository's `vcpkg.json` and presets and has no include root of its own. It
is also the shape of a browser build: `main_web.cpp` beside `main.cpp`, chosen
in its `CMakeLists.txt` under `EMSCRIPTEN`, and a page in `web/shell.html`.
[Build for the browser](https://labradorengine.com/docs/guides/browser/)
adds that build to the walkthrough's project, with a `wasm` preset that names
no backend because `gl` is the default under Emscripten.
`samples/linesweeper` has that shape too, and adds one more thing worth
copying: a game's simulation as a static library that links nothing, so the
whole game is playable from `ctest` with no window and no device.

### Name the engine source in a release

After `add_subdirectory(external/labrador)`, a consumer's CMake can read
`LABRADOR_SOURCE_REVISION`. It is the engine's full Git commit hash, with
`-dirty` appended when tracked files have local changes. Untracked and ignored
files do not affect it. A source archive, an unavailable Git executable or
an unreadable revision produces the literal `unknown`, never the containing
game repository's commit.

For example, write the value into the game's build-info file:

```cmake
add_subdirectory(external/labrador)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/engine-revision.txt"
    "${LABRADOR_SOURCE_REVISION}\n")
```

This read-only INTERNAL cache value is refreshed on each configure. It is a
configure-time snapshot: reconfigure after changing the pin or the source,
before packaging a release. Building alone need not rerun configure. The web
bundle's `BUILD.json` queries the same Git facts when it bundles, since that
target runs on every build and needs the current build-time identity.

## The engine

Ten modules, each depending only on modules above it in the table
([ARCHITECTURE](docs/design/ARCHITECTURE.md) has the full version):

| Module | What it is |
|---|---|
| `math` | Vectors, shapes, intersection, 2D affine transforms. Depends on nothing and links nothing. |
| `core` | Game objects, handles, registries, the state stack, the thread pool. |
| `collision` | Layers and masks, a broad phase, a narrow phase, analytic resolution. |
| `render` | The renderer seam, cameras, viewports, sprites, text. Each graphics API lives in a folder of its own — `render/d3d11/` and the three beside it. |
| `scene` | One object list, one collision sweep, one per-view render fan-out. |
| `input` | Keyboard, mouse, touch and gamepads; deadzones, press edges, menu directions. SDL3 lives in `input/sdl3/` and the browser's Gamepad API in `input/web/`; the keyboard, the mouse and touch are fed by the window. |
| `audio` | Sound banks and effect instances, behind `AudioDevice`. SDL3 lives in `audio/sdl3/` and Web Audio in `audio/webaudio/`; `audio/null/` records what it was asked to play. |
| `ui` | Widgets, focus, directional navigation. |
| `assets` | The manifest, and checked JSON. |
| `app` | The window, the frame loop, and the services a game is handed. |

### The wall

`engine/` may not include from a client's tree, and the build fails if it does.
Standalone, that is now the compiler's own error — there is no `game/` beside
`engine/` to resolve, and an engine file reaching for one gets

```
fatal error C1083: Cannot open include file: 'game/objects/level.h'
```

`cmake/check_engine_includes.cmake` runs on standalone top-level builds
(`if(PROJECT_IS_TOP_LEVEL)`) and in CI's `lint` job, and is intentionally
skipped for external subdirectory consumer builds so consumers do not pay for
or depend on an internal repository check.

## Tests and benchmarks

```
ctest --preset x64-debug
```

What to check is `ctest`'s last line, `100% tests passed, 0 tests failed out
of N`. N is 22 on the Direct3D 11, OpenGL and Vulkan presets: seventeen
doctest targets, the pixel tests run a second time through the post stage, the
minimal and collision samples' start-up checks and the benchmark. The
`-null` presets have 23: the pixel tests need a device and are left out, and
the local multiplayer and audio samples' start-up checks, which record calls
instead of drawing or playing, and the minimal sample's states driven by keys
in a hidden window are added. The `wasm-debug` and `wasm-release` presets
register 20 entries when neither browser is found, 41 in Debug and 42 in
Release with Chromium alone, and 31 with Firefox alone. Chromium adds page
tests including one for every sample. Firefox independently adds eleven
entries for the samples, window, bundle and three pixel variants.
[`tests/ctest_inventory.json`](tests/ctest_inventory.json) lists the entries
each configuration registers, with both browsers. CI fails when one of its own
configurations differs, and `tools/ci/ci_gap_report.py` when one it runs does.

The benchmark (`bench/`) asserts on **complexity class** rather than on
wall-clock: a phase that is linear in the object count must stay linear when
the count quadruples, whatever the machine. Run `LabradorBench` directly to see
the table.

`LineSweeperFrameBench` measures frame times on real hardware and is not a
`ctest` entry. [The local procedure](docs/performance/local-frame-bench.md)
gives its exact desktop commands. Its runs, and how to read them, are in
[docs/performance/](docs/performance/); read
[`2026-09-19-g6f-ratchet.md`](docs/performance/2026-09-19-g6f-ratchet.md)
before any of their tables. For a scoped `x64-release` desktop snapshot
(Ryzen 9 9950X3D held to 4 cores, RTX 5080, D3D11: `LineSweeperFrameBench` CPU
`update_ns` 0.163 ms p99 / `record_submit_ns` 0.535 ms p99; `LabradorBench`
65,536 upright sprite quads in 471 us), see
[2026-12-13 desktop benchmarks](docs/performance/2026-12-13-desktop-benchmarks.md).

## Status

The engine is usable, and ColourWars, its client, runs on it. Releases are 0.x
tags, and [Changes](#changes) says what one promises. Open work is indexed in
[TODO.md](TODO.md), and [docs/product/BACKLOG.md](docs/product/BACKLOG.md) holds
its order.

Frozen historical reviews, raw findings dumps and archived evidence moved to
Git tag `archive/reviews-2026` on 2026-12-13. `docs/review/` keeps live
`STATUS.md` ledgers, `colourwars-reports/` (the engine's decisions on the
client's reports), and the active Vulkan validation recipe
(`vulkan/README.md`). The [review index](docs/review/INDEX.md) maps every
review to its current status owner and remaining verification.

Out of scope on purpose: online play, 3D, an editor and a scripting layer, for
good ([PHILOSOPHY](docs/design/PHILOSOPHY.md), *Non-goals*), and an
action-mapping layer over the input devices, because which actions exist and
how they are bound is the game's policy rather than the engine's mechanism
(PHILOSOPHY, *The boundary*, and T1).

### Development note

Parts of Labrador's codebase, tests, and documentation were drafted with AI
coding assistants under the repository owner's direction. The owner reviews,
tests, and takes responsibility for every committed change and release.

## Contributing

A change lands as one self-contained commit on a branch, through a pull
request that is rebase-merged once CI is green; [CONTRIBUTING.md](CONTRIBUTING.md)
is the whole procedure.

## Changes

Releases are tags, `v0.1.0` the first, and [CHANGES.md](CHANGES.md) lists,
newest first and under the tag that carries each, every change a game built on
the engine can see - source breaks, `vcpkg.json` and compile-option changes,
and silent behaviour changes - with the commit and the migration. Read it
before moving a pin from one tag to the next. Before 1.0 a tag promises that
record rather than compatibility; [PHILOSOPHY](docs/design/PHILOSOPHY.md),
*The public face*, says what 1.0 waits for, and
[CONTRIBUTING.md](CONTRIBUTING.md) how a release is cut.

## Licence

MIT — see [LICENSE](LICENSE). [NOTICE](NOTICE) records the third-party code
carried here: Microsoft's `DeviceResources` and `StepTimer`, Christer Ericson's
collision routines, and rapidjson. It also records the content that MIT does
not cover: the samples' font atlas, rendered from JetBrains Mono (licensed under
the SIL Open Font License 1.1, whose text travels beside every copy as
`OFL.txt`), and `tests/render/content/test_font.ttf`, KaTeX_Typewriter-Regular
(SIL Open Font License 1.1, Reserved Font Name `KaTeX_Typewriter`, licence text
in `tests/render/content/OFL-katex.txt`).
