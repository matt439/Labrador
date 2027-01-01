# Changes

What changed in the engine that a game built on it can see, newest first, with
the commit and the migration. A change is **consumer-visible** when it is any
of these: a source break, where code that compiled against the engine before
the change does not compile after it; a removed or retyped public name; a new
required package, or any change to the dependencies, features, overrides or
`builtin-baseline` in `vcpkg.json`; a moved header; a change to
the compile options or definitions `cmake/settings.cmake` gives
`labrador_settings`, and so gives the game; or a silent behaviour change, where
the game compiles as it did and does something different, such as
[92966b0](#92966b0)'s move of the content root. Purely additive public APIs and
non-breaking fixes may also be recorded here when useful to upgraders, without
restarting the 12-week 1.0 settle clock (see
[PHILOSOPHY.md](docs/design/PHILOSOPHY.md), *The public face*). A new free
function taking an engine type can still be a source
break: argument-dependent lookup finds it beside a game's own function of the
same name and signature, and the game's unqualified call becomes ambiguous.

## The rule

A commit that touches `engine/**/*.h`, `vcpkg.json` or a consumer build input
in the explicit inventory below either adds an entry to this file in the
same commit or says `not consumer-visible` in its commit message. The
merge procedure in [CONTRIBUTING.md](CONTRIBUTING.md) asks for it, and so does
the agent brief; CI's lint job fails a commit of a pull request that neither
touches this file, nor says `not consumer-visible`, nor is the commit this file
names as the exception to it (`tools/checks/check_changes_rule.py`). Whether the classification is right is
review's and the release audit's.

| Consumer build input | Where the consumer executes it |
|---|---|
| `CMakeLists.txt` | Configures Labrador as the game's subdirectory and wires the include wall. |
| `engine/CMakeLists.txt` | Declares and configures the engine library and selected backends. |
| `engine/math/CMakeLists.txt` | Declares the linked math library. |
| `cmake/settings.cmake` | Defines the compile settings the game links. |
| `cmake/native_release_ipo.cmake` | Checks and selects opt-in native Release IPO inside the engine's directory. |
| `cmake/sanitizers.cmake` | Declares the isolated sanitizer option and refuses incompatible selections before building. |
| `cmake/d3d_software_test.cmake` | Configures explicit native Direct3D WARP testing. |
| `cmake/source_revision.cmake` | Reports the engine source identity during configure. |
| `cmake/version.cmake` | Derives release/development version facts from the canonical manifest. |
| `cmake/dependencies.cmake` | Supplements missing selected package/tool discovery with consumer manifest advice. |
| `cmake/version_values.h.in` | Generates the version data compiled into the engine. |
| `cmake/release_identity.txt` | Identifies an exported release package without Git. |
| `cmake/compile_shaders.cmake` | Configures the selected backend's shader compilation. |
| `cmake/add_material.cmake` | Defines the optional game-authored material build commands. |
| `cmake/embed_material.cmake` | Runs those material commands' byte/source embedding step. |
| `cmake/add_game.cmake` | Defines the optional `labrador_add_game` helper for consumer game targets. |
| `cmake/check_engine_includes.cmake` | Enforces the engine include wall on top-level Labrador builds. |
| `engine/app/web/window_dependencies.js` | Declares the browser window's private JavaScript/native link dependencies. |
| `engine/app/web/idbfs_dependencies.js` | Force-retains `$addRunDependency` and `$removeRunDependency` when IDBFS save mounting is enabled. |
| `engine/app/web/idbfs_mount.js` | Optional Emscripten `--pre-js` hook mounting IDBFS at `/save` when `LABRADOR_WEB_IDBFS_SAVES=ON`. |
| `engine/audio/webaudio/audio_library.js` | Implements the browser Web Audio backend's JavaScript runtime library. |
| `engine/audio/webaudio/audio_stream_library.js` | Implements the browser Web Audio backend's music-streaming JavaScript runtime library. |

This inventory follows the root's includes, `engine/` subdirectories and
consumer build commands, including the optional material route. It does not
govern every file under `cmake/`: the citation, brief and other standalone
test checks run only for the engine's own top-level build. The engine's own
presets, samples, tests and maintainer tools are outside this path rule.

**Coverage expansion, 2026-11-16:** the original paths (`engine/**/*.h`,
`engine/CMakeLists.txt`, `cmake/settings.cmake`, `vcpkg.json`) retain their
whole-history checks. The additional inventory paths are governed after
`f5c17f32f57205f3eea4142380845e382fcc27de`, the last commit before this
implementation. The checker recognises that exact boundary and its ancestors;
an unrelated repository without it uses the complete current rule. A future
change has the same entry/declaration obligation for every inventoried path.

The browser-window JavaScript metadata joins the inventory with its first
introduction on 2026-11-17; the frozen boundary and earlier audit stay intact.

This is a policy boundary, not a classification of older changes. Auditing
the newly covered paths from `v0.1.0` through that boundary found nineteen
commits without an entry or declaration. Seventeen only change root CMake
code inside `PROJECT_IS_TOP_LEVEL` (standalone sample/test registration,
protocol lists, keys, scheduling and timeouts); `666e3cf8` changes include-wall
comments. `9bec49e3` changes what the consumer's include wall accepts and
refuses, including dot paths and ownership subtrees: it is a real consumer
build-behaviour change, not a non-visible exemption. The earlier policy did
not require its script path to carry a declaration. No historical commit is
rewritten or claimed to meet the expanded rule retroactively.

An entry is written for someone who did not make the change and is moving a
pin across it. It says what kind of change it is. A source break names the old
spelling, the new spelling, and the diff in this repository that made the same
change to a sample, which is the migration to copy. A behaviour change says
what a game sees before and after, and what to do if that matters to it.

An entry added in the commit it describes cannot know that commit's hash, so it
is headed by the date and the commit's subject; `git log --grep` with the
subject finds the hash. The backfill below was written after the fact and is
headed by hash.

An entry that answers an engine request links the issue it answers, so a pin
move across it shows which workaround it retires;
[CONTRIBUTING.md](CONTRIBUTING.md#how-a-request-is-closed) says how the
request is closed.

The text of an entry stays in this file. A header comment states the contract
as it is now and never what it used to be
([CONVENTIONS](docs/design/CONVENTIONS.md), *Comments*), so a change described
here is not described again in the header it changed.

There is no deprecation machinery: a name is changed in one commit, every
caller in this repository is changed with it, and the entry here is the notice
([PHILOSOPHY](docs/design/PHILOSOPHY.md), T1).

## Entries

Entries are grouped under the release that carries them, newest first. A
release is a tag, `v` and the `version-string` in `vcpkg.json`, and its heading
is `## v0.y.z (date)`, dated with the author date of the commit the tag is
cut on, which a rebase-merge keeps (`git log -1 --format=%as v0.y.z` reads it
back). An entry added after the newest tag goes under `## Unreleased` above it,
and the commit that prepares the next tag renames that heading to the tag's
([CONTRIBUTING.md](CONTRIBUTING.md), *Cutting a release*). A release heading
with no entry under it carried no consumer-visible change. Moving a pin across
several tags means reading every release after the one pinned, up to and
including the one moved to.

An entry is a heading under a release that names the one commit it describes,
with that commit's subject and date in its first line. Only breaking
consumer-visible entries restart the 12-week 1.0 settle criterion in
PHILOSOPHY; purely additive APIs and non-breaking fixes do not. A non-breaking
entry begins its first body line with `**Non-breaking...**` (for example,
`**Non-breaking.**` or `**Non-breaking (additive API).**`); entries without
that opening marker count as breaking for `tools/release/release_check.py`'s
settle-clock check. Prose under a release heading that is not under an entry,
such as the classification of a commit that needs none, is a note: it is not an
entry and restarts nothing.

From `v0.1.0` on, a change confined to a browser build is an entry like any
other. The backfill leaves such changes out because a game on `4cefb68` has no
browser build to break, and a game on a tag can have one.

Changing only `vcpkg.json`'s `version-string` to cut a release is recorded by
the release heading. Use `not consumer-visible` for that bookkeeping change.
`labrador::version()` reports the new version to games after they reconfigure
and build against the release.

## Unreleased

### 2027-01-02 — Add -Wshadow parity to labrador_strict_warnings

**Non-breaking (opt-in strict warnings).**
- `cmake/settings.cmake`: `labrador_strict_warnings` now passes `-Wshadow` on Clang, AppleClang, and Emscripten and `-Wshadow=local` on GCC, matching MSVC `/W4`'s shadowing diagnostics (`C4456`–`C4459`) while continuing to permit constructor parameters matching data-member names. Default consumer targets linking `labrador_settings` alone are unaffected; external consumers opting into `labrador_strict_warnings` on Clang, AppleClang, Emscripten, or GCC may need to rename shadowing locals or parameters under `-Werror`.

### 2027-01-02 — Flush OS buffers and rename write-through in write_json_file

**Non-breaking (reliability improvement).**
- `engine/assets/json.h` & `engine/assets/json_writer.cpp`: `write_json_file()` now opens its salted sibling temporary file exclusively without following symlinks (`CreateFileW` with `CREATE_NEW | FILE_FLAG_OPEN_REPARSE_POINT` on Windows; `open` with `O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC` on POSIX/Emscripten), flushes OS file buffers before closing (`FlushFileBuffers` on Windows; `F_FULLFSYNC` with `fsync` fallback on macOS; `fsync` on other desktop POSIX), and publishes with write-through rename on Windows (`MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`) or `rename` plus parent-directory sync on desktop POSIX. Target symlink paths remain allowed and browser IndexedDB persistence still requires `sync_user_save_directory()`.

### 2026-12-26 — Harden CMake packaging, material diagnostics, and tooling checks

- **`labrador_add_game(... INSTALL_RELEASE)` (`cmake/add_game.cmake`):** guards the vcpkg share copyright-file lookup on `NOT "${VCPKG_INSTALLED_DIR}" STREQUAL ""` so non-vcpkg Windows builds no longer probe empty `//share/.../copyright` paths, matching Linux and macOS.
- **`labrador_bundle_web()` (`cmake/add_game.cmake`):** requires `lodepng` and `stb` copyright notice files (via optional `LODEPNG_LICENCE` / `STB_LICENCE` arguments or `VCPKG_INSTALLED_DIR`), failing at configure time with `FATAL_ERROR` if missing instead of silently omitting them from `NOTICE.txt`; prefers `EMSCRIPTEN_ROOT_PATH` over `$ENV{EMSDK}/upstream/emscripten`, checks `CMAKE_CROSSCOMPILING_EMULATOR` before `$ENV{EMSDK_NODE}` and `node` on `PATH`, and uses `$<TARGET_FILE:...>` / `$<TARGET_FILE_BASE_NAME:...>` so custom `OUTPUT_NAME` targets bundle properly.
- **`labrador_add_material()` (`cmake/add_material.cmake`):** clarifies that `-DVCPKG_MANIFEST_FEATURES=materials` applies only to Labrador's own top-level build; consumer manifests should declare `directx-dxc` / `spirv-cross` with `"host": true` directly.

### 2026-12-26 — Harden app, window backends, IDBFS save mounting, and portability

**Source/behaviour changes (migration required for source breaks below).**
- **Non-const `Window` mutators and `Application::quit()` (`engine/app/window.h`, `engine/app/application.h`):** removed `const` from `Window::close()`, `set_title()`, `resize_client()`, `enter_fullscreen()`, `leave_fullscreen()`, `set_cursor_visible()`, `set_cursor_shape()`, `set_cursor_confined()`, `refresh_key_labels()`, and from `Application::quit()`. Migration: call mutating verbs on a non-const `Window` or `Application`.
- **`StepTimer` hidden from `application.h` (`engine/app/application.{h,cpp}`):** forward-declared `StepTimer` and moved `timer_` behind `std::unique_ptr<StepTimer>` so `engine/app/application.h` no longer includes `engine/core/step_timer.h`. Added direct `#include <string_view>` to `engine/app/application.h`. Migration: include `"engine/core/step_timer.h"` explicitly if referencing `StepTimer`.
- **Pre-`initialize()` `Application::renderer()` contract (`engine/app/application.cpp`):** moved `Renderer` construction into `Application::initialize()` so `renderer()` is `nullptr` before `initialize()`, matching the documented service contract, and guarded `on_window_moved()` / `on_window_size_changed()`.
- **Post-close `Application` setters (`engine/app/application.cpp`):** `set_resolution()` (both overloads), `set_fullscreen()`, `set_window_title()`, `set_cursor_visible()`, `set_cursor_shape()`, and `set_cursor_confined()` return without mutating `options_` or `resolution_manager_` once the window is closed (`handle() == nullptr`).
- **IDBFS save mounting (`engine/app/web/idbfs_dependencies.js`, `engine/app/web/idbfs_mount.js`, `engine/CMakeLists.txt`, `cmake/add_game.cmake`, `engine/app/content_root.cpp`):** added `engine/app/web/idbfs_dependencies.js` to force-retain `$addRunDependency` and `$removeRunDependency` whenever `LABRADOR_WEB_IDBFS_SAVES` / `WEB_IDBFS_SAVES` is enabled (added to the consumer build-input inventory above); `idbfs_mount.js` now throws explicitly if those helpers are missing instead of skipping initial sync; `labrador_sync_idbfs_save` deduplicates `on_done` callbacks per sync cycle; `sync_user_save_directory()` sets `SaveSyncState::syncing` before calling `labrador_sync_idbfs_save` so synchronous completion errors are not overwritten.
- **Startup errors & portability (`engine/app/run_app.{h,cpp}`, `engine/app/content_root.cpp`, `engine/app/motion_preference.h`, `engine/app/window.h`):** `report_startup_error()` now forwards to `Module.onError` on Emscripten and guards empty `std::string_view::data()` in `std::fprintf`; `content_root.cpp` uses lowercase `<objbase.h>` and only treats `\` as a path separator on `_WIN32`; updated `display_info()` comments for browser `content_scale` and `prefers_reduced_motion()` for non-Windows SDL3 `GTK_ENABLE_ANIMATIONS`.
- **Window backends (`engine/app/{web,win32,sdl3}/`):** Web `Window::Impl::listen(true)` unregisters a previous owner's Emscripten html5 callbacks and `pump_until_quit()` cancels a prior main loop; `WebCanvasMetrics` clears cached CSS dimensions on failure/zero size and returns `false` from `inside()`. Win32 handles `WM_EXITMENULOOP` and `WM_ACTIVATE` (deduplicated with `WM_ACTIVATEAPP`), releases cursor clip during menu loops, restores minimized/maximized windows before stripping styles in `enter_fullscreen()`/`leave_fullscreen()`, uses `live_handle()` for post-close reentrancy checks, guards `WM_DPICHANGED` on `self == nullptr || self->closed`, resets `message` on in-loop close without `WM_QUIT`, and removes unreachable drain code in `take_down()`. SDL3 disables `SDL_HINT_PEN_TOUCH_EVENTS` and filters `SDL_PEN_TOUCHID`, rethrows from `frame_completed()`, toggles window borderless state around hidden/deferred fullscreen sizing, flushes `SDL_EVENT_QUIT` during teardown, scopes global cursor mutations to mouse-focused/owning windows with `SDL_EVENT_WINDOW_MOUSE_ENTER` re-application, and cleans up `active_cursor_` in `~SdlWindowCursor()`.

### 2026-12-26 — Harden audio, input, scene, UI, and asset loaders and tighten AudioDevice constness

**Source/behaviour changes (migration required for source breaks below).**
- **Non-const `AudioDevice` mutators & mutable `AudioDevice*` (`engine/audio/{audio_device,sound_bank,music_stream}.h`):** removed `const` from the 16 mutating playback and resource-lifecycle methods on `AudioDevice` (`close_wave_bank`, `destroy_voice`, `play_wave`, `play_voice`, `stop_voice`, `pause_voice`, `resume_voice`, `set_voice_volume`, `set_voice_pitch`, `set_voice_pan`, `close_music_stream`, `play_stream`, `stop_stream`, `pause_stream`, `resume_stream`, `set_stream_volume`); `SoundBank` and `MusicStream` constructors and members now take `AudioDevice*` instead of `const AudioDevice*`. Migration: pass a non-const `AudioDevice*` / call mutating verbs on a non-const `AudioDevice`.
- **Ogg Vorbis security & validation (`engine/audio/ogg_vorbis_stream.cpp`):** pre-parses and bounds-checks the first three Ogg Vorbis header packets (BOS/serial/continuation, channels `1..2`, sample rate `8000..96000`, blocksize/framing, 4 MiB total header budget, 1 MiB vendor/comment string cap, 65,536 comment cap) before invoking `stb_vorbis_open_file`; checks `stb_vorbis_get_error` and `stb_vorbis_seek_start` after open; guards `read_looping_stereo_float` against null buffer / zero `max_frames`.
- **Web Audio & null audio (`engine/audio/webaudio/`, `engine/audio/null/`):** Web Audio tracks and stops active one-shots in `close_bank()`/`close()`, defers starting pending voices in `unlock()` while suspended (starting them on `resume_device()`), guards `start()` and `stream_resume()` against externally closed `AudioContext`, and settles `is_stream_looping()`. Null audio calls `reserve_bank()` in `open_wave_bank()` and checks `INT_MAX` in `open_music_stream()`. Added `<cstddef>`/`<cstdint>` to `engine/audio/wave_data_checks.h`.
- **Input (`engine/input/`):** `Mouse::on_wheel` / `on_wheel_horizontal` ignore non-finite deltas; `GamepadReader`/`Gamepads` track a discontinuity epoch across unobserved suspend/resume intervals to prevent spurious button edges on resume; Web dual-rumble checks `pad.connected`; fixed own-header-first include order in `sdl_gamepad.cpp` and `standard_gamepad.cpp`.
- **Scene (`engine/scene/scene.{h,cpp}`):** geometric reserve growth in `end_tick()`, reentrancy guard (`in_dispatch_`) throwing `std::logic_error` from `resolve()`/`end_tick()` during contact dispatch, finite `camera.translation` / `viewport.pixel_rect()` validation before culling, and cull viewport widened to cover `pixel_rect()`.
- **UI (`engine/ui/`):** `FocusGroup::remove()` falls back to the nearest remaining widget when all remaining widgets are disabled/hidden and `add()`/`add_slot_action()` fill any `< 0` slot; `FocusGroup::step()` steps relative to the disabled/hidden widget's registration index; `navigation.cpp` uses a two-pass fixed `gap_tie_tolerance` scan without allocating a temporary `std::vector<RectangleF>` (documented in `navigation.h`); `Button` adds `explicit Button(UiWidget*, std::nullptr_t)` and marks `SlotAction` constructor `explicit`; `UiObject::name_` defaults to `""` instead of `"error_name"`; cleaned include order and duplicate `<stdexcept>` in `widget.cpp`.
- **Assets (`engine/assets/`):** RAII `WaveBankGuard` and `CreatedVoicesGuard` close wave banks and destroy voices on unwind in `resource_loader.cpp` / `sound_bank_loader.cpp`; `load_manifest()` rejects cross-kind slot collisions and updates overridden recorded entries immediately; `asset_manifest_loader.cpp` rejects empty `kind`/`name`, path separators/drive colons/control chars/`.`/`..` in entry names, and `..` in relative directories; `sound_bank_loader.cpp` and `sprite_sheet_loader.cpp` reject empty identifiers; `truetype_font_loader.cpp` rejects absolute or `..` `"file"` paths; `json.{h,cpp}` adds `JsonValue::is_uinteger64()`, enables `kParseValidateEncodingFlag` (strict UTF-8), enforces regular-file and 64 MiB size limits, and guards moved-from `JsonDocument`/`JsonWriter`; `JsonWriter::string()`/`number()` check state before arguments; removed unused includes from `json_object_keys.h`.

### 2026-12-26 — Harden render backends, isolate D3D11 helpers, and tighten render API contracts

**Source/behaviour changes (migration required for source breaks below).**
- **Moved headers (`engine/render/d3d11/`):** `engine/render/throw_if_failed.h` moved to `engine/render/d3d11/throw_if_failed.h` and `engine/render/direct3d_startup.h` moved to `engine/render/d3d11/direct3d_startup.h` (with tests moved to `tests/render/d3d11/`). Neither header is public API outside the Direct3D 11 backend; `throw_if_failed.h` is removed from the published reference list.
- **Renamed handle aliases (`SpriteSheet`):** `SpriteSheet::frame_handle` -> `SpriteSheet::FrameHandle` and `SpriteSheet::strip_handle` -> `SpriteSheet::StripHandle` (`engine/render/sprite_sheet.h`, `texture_object.h`, `render_resources.h`). Migration: replace `SpriteSheet::frame_handle` with `SpriteSheet::FrameHandle` and `SpriteSheet::strip_handle` with `SpriteSheet::StripHandle`.
- **Renamed `Viewport` depth fields:** `Viewport::minDepth` -> `Viewport::min_depth` and `Viewport::maxDepth` -> `Viewport::max_depth` (`engine/render/viewport.{h,cpp}`). Migration: replace `.minDepth`/`.maxDepth` with `.min_depth`/`.max_depth`.
- **Explicit constructors:** `Camera(const Viewport&, float = 1.0f)`, `Viewport(const RectangleF&, float = 0.0f, float = 1.0f)`, and `Viewport(const RectangleI&, float = 0.0f, float = 1.0f)` are now `explicit`. Migration: construct `Camera(viewport)` or `Viewport(rect)` explicitly.
- **Mutable `Renderer&` on resource factories and `ResourceLoader`:** all eight functions in `engine/render/resource_factory.h` (`load_texture_asset`, `load_font_asset`, `add_font_asset`, `load_truetype_font_asset`, `add_white_texture`, `add_texture_asset`, `add_render_target`, `restore_render_targets`) now take `Renderer&` instead of `const Renderer&`, and `ResourceLoader::ResourceLoader` now takes `Renderer*` instead of `const Renderer*`. Migration: pass a non-const `Renderer&` / `Renderer*`.
- **Private `RenderResources` hooks:** `set_white_texture`, `record_render_target`, `forget_render_target`, and `forget_render_target_named` are now `private` (friended to `add_white_texture`, `add_texture_asset`, and `add_render_target`); added `#include <cstddef>` to `engine/render/render_resources.h`.
- **Backend & loader hardening:**
  - `engine/render/renderer_checks.{h,cpp}`: `check_begin_overlay` now requires `bool frame_submitted` and rejects `begin_overlay()` after `submit()` with `std::logic_error`.
  - `engine/render/truetype_font_file.cpp`: memoized compound glyph expansion with DAG component/vertex caps (4096 / 65536), depth check on cached subtrees, single-point off-curve contour check on all contours, `uint16_t` `advance_width` cast, selectable `cmap` format 2 rejection, `result.stand_in` set only when emitted, and `bytes.size() <= INT_MAX` guard.
  - `engine/render/gl/`: rethrow and clean up on second context loss in `restore_device`; per-element `post_frame[i]` uniform locations for built-in post programs; CPU decode fallback for non-multiple-of-4 S3TC textures; unconditional `<cstddef>` in `gl_functions.h`; `set_viewport` unchanged early return; `draw_list.cpp` dedup via `require_resources`.
  - `engine/render/vulkan/`: `VK_ERROR_SURFACE_LOST_KHR` recovery across swapchain creation/format/present mode queries; 3-state `SurfaceAreaState` in `present_without_swapchain`; `previous_colour` rollback in `window_size_changed`; moved `on_device_lost()`/`destroy_device_objects()` inside `try`; 16-byte-aligned staging buffer packing; `format_name(format)` in throw; `set_viewport` unchanged early return; `int64_t` `pixels.y + pixels.height`.
  - `engine/render/d3d11/draw_list.cpp`: moved invariant sprite pipeline state binding into `View::bind()` and added unchanged early return in `set_viewport()`.
  - `engine/render/null/renderer.cpp`: reset `frame_stats` in `create_device()`.
  - `engine/render/viewport_manager.{h,cpp}`: throw `std::invalid_argument` on `nullptr` `ResolutionManager*` or invalid `ScreenLayout` in `set_layout()`.
  - `engine/render/material_table.cpp`: guard `remove_last()` on empty tables and clear `selected_` when invalidated.
  - `engine/render/camera.cpp`: validate finite viewport extents and clamp negative extents to `0.0f` in `visible_rectangle()`.
  - `engine/render/block_decode.cpp`: added `<algorithm>` and rejected trailing `1x1` mip levels past chain length.
  - `engine/render/SEAM.md` & `docs/design/CONVENTIONS.md`: updated `render_resources.cpp` method list, SDL3 GL presentation mode docs, and added settled abbreviations (`rect`, `init`, `texcoord`, `vec`, `ivec`, `subrect`) to the allowlist.

### 2026-12-26 — Harden math, core, and collision invariants and broad-phase queries

**Source/behaviour changes.**
- `engine/collision/narrow_phase.cpp`: SAT candidate axes remain in `double` until selecting the winning normal (eliminating phantom overlaps on touching slanted edges), and symmetric/tied overlaps now break ties independently of argument order.
- `engine/collision/queries.cpp`: `segment_cast` pre-filters directly against raw `double` min/max coordinates instead of a rounded float-extent `RectangleF`.
- `engine/collision/broad_phase.{h,cpp}`: `query_aabb()` now queries the spatial grid (with linear fallback only for oversized/non-finite regions), `choose_cell_size()` uses the median extent rather than the mean, and internal buffers grow geometrically.
- `engine/collision/resolve.{h,cpp}`: `separation_along()` computes in `double` and throws `std::invalid_argument` on overflow; `slide()` now validates finite velocity and unit normal and throws `std::invalid_argument` otherwise.
- `engine/collision/tunnelling.h`: `can_tunnel()` returns `true` and `max_safe_displacement()` / `max_safe_speed()` return `0.0f` for out-of-domain non-positive/negative inputs.
- `engine/math/`: unified `RectangleRotated` constructor/mutator validation in `double` and changed default `y_axis_` to `Vector2F::direction_down`; rejected negative-extent/invalid rectangles in `test_AABB_AABB`, `intersects.cpp`, `RectangleF::contains`, and `RectangleI::contains`; made `RectangleI::right/bottom/bottom_right` and `Vector2I` `+`/`-`/`*`/`offset`/`scale` checked against `int` overflow (throwing `std::overflow_error`); guarded `inflate_convex_polygon` and `RectangleF::inflate` against negative/non-finite amounts; delegated `lerp` and `Vector2F::lerp` to `std::lerp`; promoted `ericson_math`, `Matrix3x2F`, `Segment::center`, `Quad::center`, and `Triangle::center` intermediates to `double`; guarded zero-radius circles and degenerate triangles consistently; replaced `typedef` aliases `Point2F`/`AABB`/`OBB` with `using` aliases (`docs/design/CONVENTIONS.md` documents the `ericson_math.h` transcription exception).
- `engine/core/step_timer.h`: widened `m_frameCount` / `GetFrameCount()` from `uint32_t` to `uint64_t` and capped the fixed-step snap window relative to `m_targetElapsedTicks` (requiring `timeDelta > 0`).
- `engine/core/diagnostic.cpp`: locks `stderr` across `fwrite` + `fputc` so concurrent diagnostics do not interleave.
- `engine/core/state_context.h` & `engine/core/random.h`: added `<utility>` include, expanded `StateContext` forwarding/reentrancy comments, and replaced archaeology prose in `random.h`.

### 2026-12-25 — Improve consumer CMake helpers, run_app, walkthrough templates, and starter scripts

**Source/behaviour changes and additive API.**
- `cmake/settings.cmake`: `labrador_base_settings` now propagates `$<$<COMPILE_LANGUAGE:CXX>:-std=c++20>` under GCC, Clang, and Emscripten so consumer C++ targets linking `labrador_settings` compile in strict ISO C++20 mode without GNU extensions.
- `cmake/add_game.cmake`: `labrador_add_game` now supports cross-platform `INSTALL_RELEASE` (no-op on Emscripten; sets `$ORIGIN`/`@executable_path` `INSTALL_RPATH` on Linux/macOS; skips vcpkg copyright checks when `VCPKG_INSTALLED_DIR` is empty on non-Windows), plus optional `ICON_FILE` (Windows RC generation), `WEB_PRELOAD_DIR` (`--preload-file` on Emscripten and content copy/install on native), and `WEB_IDBFS_SAVES`; added `labrador_bundle_web()` helper wrapping `tools/web_bundle/bundle.mjs` for Emscripten targets.
- `engine/app/run_app.{h,cpp}` & `engine/CMakeLists.txt`: added `report_startup_error()`, `has_smoke_test_flag()` (narrow `argc`/`argv` and wide `std::wstring_view` overloads), and `wrap_smoke_test_state()`; `run_app()` now catches non-`std::exception` failures (`catch (...)`) and defaults to `report_startup_error("Application failure", ..., options.visible)` when `on_error` is omitted.
- `website/src/walkthrough/`: added `x64-debug-null`, Linux, and macOS presets to `CMakePresets.json`; guarded Windows-only install/icon steps and set portable RPATH in `game-CMakeLists.txt`; added dynamic preset discovery and skip-reconfigure when `CMakeCache.txt` and `build.ninja` exist (with `-Reconfigure` override) in `helpers/starter_commands.ps1`; expanded `ci.yml` with headless null and Release install verification; moved optional `browser-ci.yml` to `ubuntu-latest`; updated starter-ZIP-safe references in `game-comments.json`.

### 2026-12-25 — Improve UI, FocusGroup, navigation, and copyable components ergonomics

**Source/behaviour changes and additive API.**
- `engine/ui/widget.{h,cpp}`: added UTF-8 `std::string_view` constructor overload to `UiText`; deleted copy/move on `UiContainer` (since containers borrow child pointers); `UiContainer::bounds()` and `cull_bounds()` now skip hidden children.
- `engine/ui/button.{h,cpp}`: added `Button::SlotAction`, slot-aware constructor, and `Button::activate(int slot) const`.
- `engine/ui/focus.{h,cpp}`: added `add_slot_action()`, `remove()`, `step()`, `set_slot_focused_colour()`, `clear_slot_focused_colour()`, `set_auto_paint()`, and `auto_paint()`; hidden widgets are now skipped by `move()`/`step()` and return `Activation::refused` from `activate()`.
- `engine/ui/navigation.cpp`: added a `2.0f` forward/wrap gap tie tolerance so mixed-height descenders stay in the same column instead of jumping sideways.
- `samples/local_multiplayer/join_state.{h,cpp}`: switched from mutable `activating_player_` to `FocusGroup::add_slot_action()`.
- `samples/components/`: prioritized touch press over deferred mouse release in `PointerCapture`; added `TextField::set_value()` and `set_on_confirm()`; added `touch_entry_` to `GalleryState::focus_`, unified row descriptor table, live pointer target enablement, and empty-space `BindingRow` cancel; moved `gallery/gallery_bindings.cpp` out of `ComponentsExample` into `ComponentsGallery`/`ComponentsTests`.

### 2026-12-25 — Improve audio lifecycle, JSON ergonomics, multi-manifest loading, IDBFS saves, and display scale

**Source/behaviour changes and additive API.**
- `engine/audio/audio_device.h` (all three backends): added `close_wave_bank(WaveBankHandle)`, `destroy_voice(VoiceHandle)`, and `unlocked() const` (`REV#85`).
- `engine/audio/sound_bank.{h,cpp}` & `engine/audio/audio_resources.h`: `SoundBank` is now non-copyable/non-movable with RAII `~SoundBank()` calling `close_wave_bank()`; added `clear_wave_group()`/`clear_effect_group()`; `set_effect_group()` and `clear_effect_group()` now immediately push updated volume to playing/paused effects (matching `MusicStream::set_group()`).
- `engine/audio/null/recording.h`: added `clear_recorded_audio(AudioDevice&)`.
- `engine/app/application.{h,cpp}`: exposed `Application::audio_device() const`.
- `engine/assets/json.{h,cpp}`: added `integer64()`, `as_integer64()`, `uinteger64()`, `as_uinteger64()`, `number_double()`, `as_number_double()`, `is_*()` predicates, `*_or()` optional-key helpers, and public `reject_unknown_keys(std::span<const std::string_view>) const`; documented atomic temp-file-rename on `write_json_file()`.
- `engine/assets/resource_loader.{h,cpp}` & `engine/app/application.h`: `load_manifest()` now accumulates entries across successful calls (replacing only matching `(kind, name)` entries in place; failed manifests are not recorded).
- `engine/app/content_root.{h,cpp}`, `engine/app/web/idbfs_mount.js`, `engine/CMakeLists.txt`: added `SaveSyncState`, `SaveSyncStatus`, `save_sync_status()`, callback overload of `sync_user_save_directory()`, one-shot browser diagnostic when `/save` is unmounted, and opt-in `LABRADOR_WEB_IDBFS_SAVES` CMake option (`OFF` by default). Added `engine/app/web/idbfs_mount.js` to the consumer build-input inventory above.
- `engine/app/window_display_info.h`, `win32/display_info.{h,cpp}`, `sdl3/window.cpp`, `web/window.cpp`: added `WindowDisplayInfo::content_scale` (`GetDpiForWindow/96.0f` on Win32, `SDL_GetWindowDisplayScale` on SDL3, `window.devicePixelRatio` on Web).
- `engine/app/sdl3/motion_preference.cpp`: check `GTK_ENABLE_ANIMATIONS` on non-Windows targets.

### 2026-12-25 — Improve render/text ergonomics and GPU observability

**Additive API and silent behaviour changes.**
- `engine/render/colour.h`: added `Colour::premultiplied()` and `Colour::premultiplied(float alpha)` for premultiplied-alpha blending; documented `Colour::with_alpha()` as straight alpha and pointed `Colour(const std::string&)` to `colour_from_hex()`.
- `engine/render/post_effect.{h,cpp}`: added `PostValues::set_slot(int slot, float x, float y, float z, float w)` (throws `std::out_of_range` outside `[0, 7]`).
- `engine/render/renderer.h` (all four backends): added `RenderFrameStats`, `Renderer::set_clear_colour(const Colour&)`, `Renderer::clear_colour() const`, `Renderer::frame_stats() const`, `DrawList::filter() const`, and two whole-texture `DrawList::draw_sprite()` overloads (`RectangleF destination` and `Vector2F position`).
- `engine/render/gl/` & `engine/render/vulkan/`: desktop GL now forwards `begin_marker`/`end_marker`/`set_marker` via optional `GL_KHR_debug` entry points when advertised (WebGL2 discards them); Vulkan now enables `VK_EXT_debug_utils` when advertised and forwards markers while a frame command buffer is recording (automatically closing unclosed labels before `vkEndCommandBuffer`).
- `engine/render/null/recording.h`: added `recorded_clear_colour(const Renderer&)`.
- `engine/render/draw_object.h`: corrected stale collision draw-order comment and pointed new standalone drawables to `Sprite`/`Label`.

### 2026-12-25 — Improve core, math, collision, scene, and input ergonomics (REV#35)

**Silent behaviour changes and additive API.**
- `engine/math/random.h` & `engine/core/random.h`: moved `Random` into `LabradorMath` so math-only rules libraries can use it directly (`REV#35`). `engine/core/random.h` remains as a forwarding header so existing includes keep compiling unchanged.
- `engine/collision/collision_object.h`: `CollisionObject::bounds()` now provides a default override returning `shape()->bounding_box()` (or `RectangleF::zero` if null), reducing required pure virtuals from 9 to 8.
- `engine/collision/queries.{h,cpp}`: `segment_cast()`, `raycast()`, and `query_region()` now throw `std::invalid_argument` on live, layer-matching objects with `ShapeType::none` (matching `narrow_phase()` and `shape() == nullptr`).
- `engine/collision/broad_phase.{h,cpp}`: added `BroadPhase::query_aabb()` to query caller indices from the last `find_pairs()`/`find_colliding_pairs()` call without allocating.
- `engine/scene/scene.{h,cpp}`: Debug builds emit a one-shot `report_diagnostic()` message when `Scene::draw()` runs with pending additions and zero admitted objects (missing `Scene::end_tick()` after `init()`).
- `engine/core/state.h`, `engine/core/state_context.{h,cpp}`, `engine/app/application.cpp`: added `State::on_window_size_changed(int width, int height)` and `StateContext::notify_window_size_changed(int width, int height)`, broadcast top-down to every live state including covered states beneath modal overlays.
- `engine/math/rectangle_rotated.{h,cpp}`: added `RectangleRotated::from_angle()` and `set_angle()` using clockwise y-down screen axes matching `DrawList::draw_sprite` rotation.
- `engine/input/mouse.{h,cpp}` & `engine/input/gamepad.{h,cpp}`: added `mouse_button_name()`/`mouse_button_from_name()`, `gamepad_button_name()`/`gamepad_button_from_name()`, and `gamepad_trigger_name()`/`gamepad_trigger_from_name()` mirroring `keyboard.h`.
- `engine/core/handle.h`, `engine/core/name_index.h`, `engine/core/registry.h`, `engine/core/name_table.h`: added `std::hash<labrador::Handle<Resource>>`, transparent `std::string_view` lookups (`resolve`, `get`, `contains`), and `size()`/`empty()`.

### 2026-12-25 — Fix build, CI, and tooling review findings (BCT-01..BCT-07, BCT-09..BCT-10)

**Consumer build-input behaviour changes.**
- `cmake/add_game.cmake`: `labrador_add_game(... INSTALL_RELEASE)` now installs `notices/lodepng.txt` unconditionally alongside `notices/stb.txt` and fails with `FATAL_ERROR` if either copyright file is missing (matching `SDL3.txt`).
- `cmake/dependencies.cmake`: `labrador_dependency_advice()` now guards every `string(JSON ...)` call with `ERROR_VARIABLE`, reads `.name` from object-form `default-features` entries, and avoids storing raw JSON arrays in semicolon-delimited CMake lists so semicolons inside dependency objects (such as `$comment` values) cannot drop entries.

### 2026-12-25 — Decouple logical window close from OS destruction and harden App/Window lifecycle (F066–F077)

**Silent behaviour changes.**
- `engine/app/window.h`, `engine/app/win32/window.cpp`, `engine/app/sdl3/window.cpp`: `Window::close()` and accepted close requests now hide the window, release capture/confinement/text input, stop delivering events (including mid-loop `on_text_event()` on SDL3), return `nullptr` from `handle()`, and end the frame loop while deferring `DestroyWindow`/`SDL_DestroyWindow` until `~Window()`. `Application` now tears down `StateContext` and `Renderer` while the native window handle is still alive.
- `engine/app/win32/window.cpp`: `pump_until_quit()` returns immediately on an already-closed window; stranded `WM_QUIT` is drained on exception unwind and in `take_down()`; `WM_GETMINMAXINFO` converts positive client minimums to outer track sizes; `WM_SIZE` and `WM_EXITSIZEMOVE` ignore non-positive client extents; `WM_KILLFOCUS` and `WM_ENTERMENULOOP` clear held modifiers and invoke `on_keyboard_lost()` (`WM_SETFOCUS` invokes `on_keyboard_gained()`); `window_class_name` rejects embedded NUL.
- `engine/app/sdl3/window.cpp`: constructor syncs high-DPI resizes with `SDL_SyncWindow()`, retains requested client size to restore after refused fullscreen in constructor/`frame_completed()`, guards `on_fullscreen_changed(false)` against exceptions in `frame_completed()`, and skips `SDL_ShowWindow()` if closed.
- `engine/app/web/window.cpp` & `engine/app/content_root.cpp`: `listen(false)` and `stop()` check `active_listener_owner`/`active_loop_owner` before removing shared Emscripten callbacks or cancelling the main loop; `sync_user_save_directory()` verifies `/save` is mounted as `IDBFS` and serializes/coalesces `FS.syncfs(false)`.
- `engine/app/application.{h,cpp}`: `Application::run()` rejects re-entry and closed windows with `std::logic_error`; `set_resolution()` and `set_fullscreen()` validate before mutating and roll back cached options/resolution state if the window call throws; `ApplicationOptions::validate()` validates `resolution` against `min_window_width`/`min_window_height` when `client_size` is unset and rejects embedded NUL in `window_class_name`.

### 2026-12-25 — Harden Audio streaming, Web Audio context guards, WaveHandle bounds, and Gamepads null check (F058–F065)

**Silent behaviour changes and new API.**
- `engine/audio/audio_device.h` & `engine/audio/wave_tables.h`: added `AudioDevice::wave_count(WaveBankHandle)` (implemented across `null`, `sdl3`, and `webaudio`) and validated `WaveHandle` bounds in `SoundBank::set_wave_group()` before resizing `wave_groups_`.
- `engine/audio/ogg_vorbis_stream.cpp`: `rewind()` drains stale `stb_vorbis` errors, calls `stb_vorbis_flush_pushdata()` before `stb_vorbis_seek_start()`, and records seek errors in `last_error_`.
- `engine/audio/sdl3` & `engine/audio/webaudio`: cleared `looping` (and `eof_reached` in `SoftwareMixer::push_stream_frames()`) whenever a music stream transitions to `SoundState::stopped`, including SDL3 `play_stream()` rewind failures; SDL3 `play_stream()` now refills streams when resuming from pause; SDL3 `resume()` destroys/nulls the stream if `SDL_ResumeAudioStreamDevice()` fails and `SdlOutputAdapter::update()` treats unexpected paused output as unhealthy; `SoftwareMixer::mix()` sanitizes stream volume and non-finite ring samples before accumulation.
- `engine/audio/webaudio/audio_library.js` & `engine/audio/webaudio/audio_stream_library.js`: guarded `resume_context()`, `stream_needs_frames()`, and `stream_push()` against missing or externally closed `AudioContext`s.
- `engine/input/gamepads.h` & `engine/input/gamepads.cpp`: `Gamepads::Gamepads(GamepadReader*)` now throws `std::invalid_argument` when passed `nullptr`.

### 2026-12-25 — Harden Scene transitions/view reset, UI null/NaN guards, and Assets validation (F046–F057)

**Silent behaviour changes.**
- `engine/scene`: `Scene::end_tick()` now defers destroying retired and removed objects until `owned_`, `removals_`, pending lists, and `collidables_` are consistent (zero allocations on steady-state ticks). `Scene::draw_views()` now calls `clear_clip_rect()` and `set_filter(TextureFilter::point)` at the start of every view so reused default-target slots cannot leak prior scissor or filter state.
- `engine/ui` & `engine/render`: `UiContainer::bounds()` now unions child `bounds()` (while `cull_bounds()` unions child `cull_bounds()`), and both skip non-finite child boxes to prevent order-dependent NaN poisoning. Parameterized `SpriteSheetObject` and `TextObject` constructors reject null `RenderResources*` with `std::invalid_argument`, `UiTexture::draw()`/`UiText::draw()` return early when unattached, and resource-dependent setters/accessors throw `std::logic_error`.
- `engine/assets` & `engine/audio/wave_tables.h`: `JsonWriter::key()`/`string()` validate bounded UTF-8 via `next_utf8_code_point()`; `JsonWriter::begin_object()`/`begin_array()` grow the nesting stack geometrically; `write_json_file()` rejects `"."` and `".."` filenames before creating directories or temp files; `JsonValue::child("")` renders empty keys as `""` instead of leaving `context_` empty. `read_sprite_sheet()` rejects non-positive `frame_time`. `ResourceLoader`, `read_truetype_font_definition()`, `resource_factory.cpp`, and `wave_tables.h` normalize missing trailing slashes and reject embedded NULs in `load_sound_bank()`/`read_truetype_font_definition()`. `build_sound_bank()` rejects duplicate effect names and resolves all wave indices before allocating voices.

### 2026-12-25 — Harden D3D11, OpenGL/WebGL2 recovery, texture upload, and DrawList parity (F025–F035)

**Silent behaviour changes.**
- `engine/render/d3d11` & `engine/render/gl`: `Renderer::create_device()` now tears down any existing device/context and resets view/frame state on re-entry (and rejects a null `native_window` before tearing down GL). `D3D11` `HandleDeviceLost()`/`OnDeviceRestored()` and `GL` `on_device_lost()`/`on_device_restored()` roll back on secondary failure without leaving partially initialized device handles or stale views.
- `engine/render/d3d11` & `engine/render/gl`: `set_post_material()` / `set_post_effects()` validate handle and frame state via `MaterialTable::check_select()` before mutating or allocating the scene target and roll back on failure; `D3D11PostStage::create_scene_target()` reuses the existing scene target when active dimensions and format match.
- `engine/render/gl`: `texture_factory.cpp` swaps BGRA channels per `TextureLevel`, drains queued GL errors before and after uploads while retaining the first error code for diagnostics, and guards `TextureOwner`/`TargetOwner` destructors against dead or non-current contexts. `wgl_context.cpp` masks `0xC0070000u`-packed WGL errors, and both `wgl_context.cpp` and `sdl_context.cpp` commit `swap_interval_stale`/`device_info` only after swap-interval configuration succeeds.
- `engine/render/{d3d11,gl}`: scissor and viewport Y-flip calculations evaluate in `std::int64_t` and clamp/skip out-of-range coordinates instead of overflowing 32-bit signed integers.
- `engine/render/{d3d11,gl,vulkan,null}`: `DrawList::draw_triangles()` and `DrawList::draw_polygon()` now throw `std::logic_error` when `Renderer::set_resources` is unset or when sampling the view's own active render target, matching `draw_sprite()`/`draw_text()`.

### 2026-12-25 — Harden Vulkan device-loss recovery, present error handling, and physical-device scoring (F036–F045)

**Silent behaviour changes.**
- `engine/render/vulkan`: `DeviceResources::try_commands()` reports recovery instead of silently opening a command buffer on a replacement `VkDevice`, preventing cross-device `VkBuffer`/`VkImage` recording in `read_back_buffer()` and null-swapchain/uninitialized-VRAM `present()`.
- `engine/render/vulkan`: `create_window_size_dependent_resources()` no longer recurses into `handle_device_lost()` during recovery or initial `create_device()`. `handle_device_lost()` guards `on_device_restored()` with pipeline rollback and emits `DeviceNotify::on_device_lost()` at most once per loss event.
- `engine/render/vulkan`: `present()` guards `abandon_commands()` inside its `catch`, recreates/validates `frame.acquired` before acquiring, handles `VK_ERROR_SURFACE_LOST_KHR` via recovery, and destroys the swapchain after waiting idle on non-`OUT_OF_DATE`/`SUBOPTIMAL` present errors.
- `engine/render/vulkan`: `read_back_buffer()` triggers device-loss recovery when `VK_ERROR_DEVICE_LOST` surfaces at `wait_for_frame()`, `window_size_changed()`/`create_colour_target()` commit sizes only after creation succeeds (refreshing `present_mode` and resetting swapchain metadata on `destroy_swapchain()`), `create_device()` validates `native_window` before tearing down a live device, `submit()` pre-reserves `cleared_targets`, and `select_vulkan_physical_device()` ranks `DISCRETE_GPU > INTEGRATED_GPU > VIRTUAL_GPU > OTHER > CPU`.

### 2026-12-25 — Harden SFNT TrueType validation, render helpers, and null Renderer re-init (F013–F024)

**Silent behaviour changes.**
- `engine/render/truetype_font_file.cpp`: `bake_truetype_font_bytes()` / `read_truetype_font_file()` now reject `'typ1'`, `CFF `/`CFF2` tables, zero-offset or directory-overlapping SFNT tables, invalid `cmap` format-4 search parameters / non-`0xFFFF` terminators, unsupported selectable `cmap` formats, truncated or invalid simple/compound `glyf` payloads, unsupported compound point-matching flags, and cyclic or overly deep compound glyph graphs with `std::runtime_error`.
- `engine/render/viewport.cpp`: `Viewport::pixel_rect()` now throws `std::invalid_argument` on non-finite coordinates/extents, throws `std::out_of_range` outside `[INT_MIN, INT_MAX]`, and clamps negative pixel extents to `0`.
- `engine/render/post_effect.cpp`: `crt_source_position()` rejects `NaN` inputs instead of returning them as in-bounds hits, and `crt_values()` rejects non-finite outputs after division.
- `engine/render/sprite_geometry.cpp`: unrotated `quad_bounds()` now normalizes negative extents to match rotated bounds.
- `engine/render/block_decode.cpp`: `decode_block_compressed()` now validates positive top-level dimensions, level-0 agreement, and the mip-halving sequence.
- `engine/render/null/renderer.cpp`: `Renderer::create_device()` resets `view_count`, frame flags, `overlay_start`, and recorded state on re-entry, and clamps stored width/height to at least `1`.
- `engine/render/materials/crt.hlsl` & `engine/render/gl/post_shader.h`: `clamp_to_region()` orders its bounds so sub-pixel regions never pass `minVal > maxVal` to `clamp()`; `frame_terms.xy` comments and `SEAM.md` / `docs/effects.md` match current APIs.

### 2026-12-25 — Harden math, collision, and StateContext boundary invariants (F001–F012)

**Silent behaviour changes.**
- `engine/math`: `circle_segment_intersect`, `closest_pt_point_triangle`, `test_circle_triangle`, `point_in_convex_polygon`, `Quad::is_valid`, `test_segment_AABB`, `intersects.cpp` polygon predicates, `Vector2F`, and `closest_pt_point_segment` now reject non-finite or degenerate/invalid inputs upfront and evaluate intermediates in `double` to avoid float32 overflow/underflow. All `RectangleRotated` mutators now reject collapsing edges to zero length when axes and extents are valid.
- `engine/collision`: `segment_cast_shape` / `segment_cast` / `raycast` eliminate `b*b - a*c` catastrophic cancellation against circles; `narrow_phase` rejects non-positive/non-finite `RectangleF` extents consistently with `test_AABB_AABB`; `shape_intersects_rectangle` and `query_region` reject zero-area `Triangle`, `Quad`, and `RectangleRotated`.
- `engine/core`: `StateContext::pop()` now counts an in-flight `push()` while its covered state's `on_suspend()` runs, so queueing pops against the post-push stack no longer throws prematurely.

### 2026-12-23 — Harden CI workflows, CMake packaging, and consumer starter integrity (T11)

**Silent behaviour changes in consumer CMake helpers and starter packaging.**
- `cmake/add_game.cmake`: `labrador_add_game(... INSTALL_RELEASE)` now fails loudly on Emscripten as well as Linux and macOS (matching its Windows-only contract), removes the redundant `if(WIN32)` install wrapper, and no longer installs `notices/SDL3.txt` when `SDL3::SDL3` is not linked.
- `cmake/add_material.cmake`: `labrador_add_material()` now evaluates its `LABRADOR_MATERIAL_<name>` reuse and signature-collision guard before creating `${CMAKE_CURRENT_BINARY_DIR}/materials/<name>` or writing `pixel.hlsl`.
- `tools/consumer_check/assemble.py` now packages `tools/lib/native_process_observation.h` with the engine tree so the starter's `game/native_process_report.h` compiles when opted in, and `native_process_observation.h` parenthesizes `(std::numeric_limits<std::uint64_t>::max)()` so it compiles without `NOMINMAX`.

### 2026-12-23 — Stop Web Audio pump_stream spin when a stream chunk cannot be scheduled

**Silent behaviour change.**
- Web Audio `audio_stream_library.js` `stream_push()` now reports whether a chunk was scheduled, and `AudioDevice::Impl::pump_stream()` breaks out of its refill loop when a chunk cannot be scheduled (such as a non-finite `AudioBuffer.duration` or `AudioContext.currentTime`) so `AudioDevice::update()` cannot spin indefinitely on a looping stream.

### 2026-12-23 — Harden audio streaming, decoder invariants, and wave-bank contracts (T10)

**Silent behaviour changes and minor internal contract tightening.**
- SDL3 `AudioDevice::play_stream()` now rewinds a stopped stream before transitioning its mixer slot to `SoundState::playing`, leaving the stream stopped if `rewind()` fails instead of wedging without EOF.
- `OggVorbisStream::read_looping_stereo_float()` drops its unused `bool& rewound` out-parameter and now rewinds only on a clean EOF (`last_error() == 0`), preserving mid-stream decode errors instead of looping early.
- Web Audio `Impl::pump_stream()` now allocates all three scratch vectors into locals before committing them together, and `audio_stream_library.js` `schedule_stream_chunk()` rejects non-finite buffer durations, offsets, and context times so `stream.next_time` cannot be poisoned with `NaN`.
- `read_xwb_file()` now rejects zero-frame PCM and MS-ADPCM entries with `std::runtime_error` naming the path and entry, decodes only the MS-ADPCM blocks needed for `duration`, releases excess capacity after trimming, and accounts `max(size, capacity)` against the 256 MiB bank memory budget.
- SDL3 `AudioDevice::open_wave_bank()` now reports wave validation refusals as `std::runtime_error` naming the container path (matching `audio_device.h` and optional-bank fallback), while `open_memory_bank()` avoids repeating `validate_wave_bank_data()`.
- SDL3 `detail::StreamDecoder` now owns its scratch-buffer sizing through `initialize()` and `ensure_scratch()`, covered by 24/44.1/96 kHz resampling tests.
- `SoundBank::SoundBank()` now throws `std::invalid_argument` on null `AudioDevice*` and `std::out_of_range` on invalid `WaveBankHandle`, matching `MusicStream` and `sound_bank.h` (`SoundBank::silent()` uses a private `SilentTag` constructor).

### 2026-12-23 — Harden D3D11, OpenGL/WebGL2, and Null render backend parity and lifecycle (T9)

**Silent behaviour changes and lifecycle hardening.**
- `DrawList::draw_text()` now throws `std::logic_error` on the Null, OpenGL/WebGL2, and Vulkan backends when sampling the font atlas that is also bound as the view's render target, matching Direct3D 11 and `renderer.h`.
- `Renderer::window_size_changed()` now clears `frame_submitted` when restarting an open frame across Null, OpenGL/WebGL2, and Direct3D 11, matching Vulkan so draws and `set_view_target()` calls after a post-submit resize are not rejected or dropped.
- Direct3D 11 `D3D11PostStage::create_scene_target()` now creates the texture, RTV, and SRV into local `ComPtr` objects before committing them together, and `Renderer::submit()` reuses a `cleared_targets` vector on `Renderer::Impl` instead of allocating one per frame.
- OpenGL/WebGL2 `release_gl_resources()` and `release_scene_target()` now check `GlContextToken::alive` and `is_current()` before calling `glDelete*`; `create_device()` runs `create_context()` inside its rollback `try`/`catch` with staged context state; `restore_device()` cleans up partial GL objects and marks the context unready on non-loss failure; `read_back_buffer()` throws `std::logic_error` before `create_device()` (reserving the lost-context `std::runtime_error` for an initialized lost context); `create_gl_offscreen_target()` drains prior GL errors and checks `glGetError()` after framebuffer setup; and `info_log()` captures the written length and strips trailing NUL bytes.
- `dxgi_device_kind()` now folds ASCII uppercase letters without locale-dependent `std::tolower()`.

### 2026-12-23 — Harden Vulkan device lifecycle, synchronization, and resource safety (T1)

**Silent behaviour changes and lifecycle hardening.**
- Added non-throwing `Registry::find(handle)` and updated Vulkan `RenderResources::release_texture()` to use it so releasing an already-released texture slot is idempotent, matching the other backends.
- Vulkan `set_post_effects()`, `set_post_material()`, and `DeviceResources::set_scene_target()` now commit state atomically only after scene target creation/destruction succeeds, and `draw_post()` guards against an empty `post_effects` vector.
- Vulkan `Renderer::read_back_buffer()` now throws `std::logic_error` when called without an initialized device and non-zero colour target, and waits idle on the buffer's captured owning device in its catch block instead of retrying a failed timeline wait.
- Vulkan `Renderer::create_device()` now waits idle and destroys existing device-dependent resources, frame state, and the prior device before re-creating; `teardown_device()` waits idle (after the timeline wait) and resets `frame_index_` and `timeline_value_`.
- Vulkan `create_swapchain()`, `rebuild_swapchain()`, `create_window_size_dependent_resources()`, `handle_device_lost()`, `present()`, `acquire_swapchain_image()`, `wait_for_frame()`, `allocate_descriptor_set()`, `surface_has_area()`, `choose_swapchain_format()`, and `device_setup.cpp` now guard partial failures, `vkDeviceWaitIdle` results, `VK_ERROR_DEVICE_LOST` from surface queries and frame waits, post-acquire present exceptions, descriptor pool `push_back` throws, bounded `OUT_OF_DATE` acquire retries with acquire-time `VK_SUBOPTIMAL_KHR` handling, Wayland `maxImageExtent == {0, 0}`, `VK_FORMAT_UNDEFINED`, portability enumeration guards/deduplication, and device-extension query errors.

### 2026-12-23 — Harden SDL3 windowing, Application lifecycle, and save-directory safety (T5)

**Silent behaviour changes and lifecycle guards.**
- Under the SDL3 window backend, hidden fullscreen windows now keep `options.client_size` until `enter_fullscreen()` is called; touch motion/up/cancel dispatch for tracked contacts even when `windowID` differs and tracked touches clear on minimize and focus loss; `size_to_monitor_bounds()` throws on missing/invalid display bounds; failed fullscreen entry notifies `on_fullscreen_changed(false)`; `report_pixel_size()` teardown runs consistently across `resize_client()`, `enter_fullscreen()`, and `frame_completed()`; display scale changes reapply minimum window size and cursor confinement; teardown filters only events for the destroyed window ID instead of flushing process-wide events; key label validation reuses `detail::is_key_label_control()` and rejects ill-formed UTF-8; and on Windows, `window_icon_resource` now loads and applies executable icons via `LoadIconW` and `WM_SETICON` (documented as ignored on Linux, macOS, and browser builds).
- `Application::initialize()` now throws `std::logic_error` on any retry after a prior attempt or `on_closed()`, guards `CoInitializeEx` against duplicate initialization, and suspends `gamepad_reader_` whenever `!(foreground_ && shown_)` (leaving `audio_device_->suspend()` gated on `!shown_`).
- `user_save_directory()` now frees `SHGetKnownFolderPath` buffers via RAII on throw, rejects `<`, `>`, `"`, `|`, `?`, and `*` uniformly, and documents its trailing separator and validation rules; `sync_user_save_directory()` logs non-null IDBFS sync errors.

### 2026-12-23 — Harden font/asset parsing, bounds checks, and JSON serialization safety (T2)

**Silent behaviour changes and stricter validation.**
- `bake_truetype_font_bytes()` and `read_truetype_font_file()` now reject CFF/OpenType (`OTTO`) fonts, duplicate required SFNT tags, non-empty `glyf` spans shorter than 10 bytes, `cmap` format 2, truncated `cmap` format 0/4/6 subtables (including format 4 `segCountX2`/`searchRange`/`rangeShift` and `idRangeOffset` bounds), and out-of-range glyph indices before calling `stbtt_GetGlyphHMetrics`. Documentation now specifies TrueType-outline `.ttf`/`.otf` fonts.
- `AnimationStrip::AnimationStrip()` now throws `std::invalid_argument` when `frame_count` is negative instead of wrapping to a huge `vector::reserve()` size.
- `ResourceLoader::load_music()` now closes the opened `StreamHandle` via an RAII guard if constructing `MusicStream` throws.
- `JsonValue::has()` and key lookups via `JsonValue::child()` now throw `std::invalid_argument` for a null `key`, and `read_json_file()` rejects directories before opening and checks `file.bad() || !file.eof()` after reading.
- `read_truetype_font_definition()` now rejects surrogate endpoints and surrogate-overlapping ranges, rejects empty code-point requests naming `root.where()`, and reports a clear integer-or-string error when `stand_in` has an invalid type.
- `JsonWriter` now validates value slots and sizes before mutating `root_written` or `has_key`, and `write_json_file()` adds a per-process 64-bit random hex salt to sibling temporary filenames.
- `ByteReader::read_bytes()` now allocates the output vector before advancing `at_`, and `read_file_bytes()` bounds file size against the minimum of `size_t::max`, `std::streamsize::max`, and `vector::max_size()`.
- `build_sound_bank()` now throws `std::invalid_argument` when `device` is null.

### 2026-12-23 — Tighten input focus handling, touch bounds, and Web gamepad guards (T6)

**Silent behaviour changes and defensive bounds.**
- `Mouse::poll()` now clears `live_.buttons` when unfocused so unfocused button presses cannot remain latched after refocusing, while preserving same-frame click-to-focus.
- `MouseState` appends `uint64_t focus_epoch = 0;` (preserving existing 6-field positional aggregate initializers); `Mouse::set_focused(false)` increments it (capture-only `cancel_buttons()` does not) and `motion()` returns zero across a mismatch.
- `Keyboard::on_key_down()` and `Keyboard::on_text()` now ignore input while unfocused, and `Keyboard::poll()` clears `current_.keys`, `live_.keys`, and `typed_` when unfocused.
- `TouchState::find()`, `TouchState::active()`, and cancellation lookup now clamp `count`/`cancelled_count` to `[0, TouchState::capacity]`.
- Web gamepad rumble `EM_JS` helpers now call `navigator.getGamepads()` inside `try/catch`, null-guard the returned array, and normalize promise `.catch()` handling via `Promise.resolve(...)`.

### 2026-12-23 — Enforce scene admission, state activation, and UI focus uniqueness invariants (T4)

**Silent behaviour changes and argument validation.**
- `Scene::end_tick()` now reserves `objects_`, `collision_objects_`, and `collidables_` before running the bounds sweep, retires `for_deletion()` entries from `pending_collision_objects_` before admission (preventing unvalidated retired pending colliders from entering the live scene for a tick), and drops the redundant second `collidables_.reserve()`.
- `StateContext::notify_activation()` now serializes re-entrant calls so each top-down pass completes before delivering a newer requested edge, and `StateContext::clear()` destroys pending queued states LIFO to match `frames_`.
- `FocusGroup::add()` now throws `std::invalid_argument` if the same `UiWidget*` is registered more than once.

### 2026-12-23 — Harden math numerical stability, shape validity, and collision query invariants (T3)

**Silent behaviour changes (math and collision edge cases).**
- `test_2D_segment_segment`, `closest_pt_point_triangle`, `test_segment_convex_polygon`, `inflate_convex_polygon`, `test_circle_circle`, `test_circle_triangle`, `circle_segment_intersect`, and `circle_point_intersect` now evaluate critical cross products, projections, barycentric terms, squared-radius checks, and mitre offsets in `double` with explicit finiteness and collinearity guards to prevent float32 catastrophic cancellation and overflow. `test_segment_convex_polygon` also rejects non-finite segment endpoints and AABB-disjoint segments upfront.
- `test_circle_AABB` now rejects negative-width/height boxes without modifying the out-parameter `p`.
- `RectangleRotated::set_center`, `offset`, `inflate`, `set_half_extents`, `set_half_x_width`, `set_half_y_width`, `set_axes`, `set_x_axis`, and `set_y_axis` now throw `std::invalid_argument` on non-finite centers, offsets, extents, or overflowed corners while leaving existing state unchanged; `edges_valid()` (checked by constructors and `is_valid()`) rejects non-finite or collapsed zero-length edges.
- `Matrix3x2F::inverse()` now verifies all six output elements are finite before returning and throws `std::invalid_argument` otherwise.
- `narrow_phase()` now computes axis projections and separation intervals in `double` with an infinity sentinel so valid finite overlaps are not dropped when the opposite separation overflows `float` or equals `FLT_MAX`.
- `collision/queries.cpp` now rejects infinite-vertex polygons before returning on `start_inside`, checks `right()`/`bottom()` finiteness in `is_finite_rectangle()`, rejects inverted or non-finite rectangles symmetrically in `shape_intersects_rectangle()`, and skips AABB pre-filtering on non-finite bounding boxes (preserving valid large-radius `Circle` hits).
- `BroadPhase` now excludes negative-extent boxes from `choose_cell_size()` and routes them directly into `large_` before cell-span calculation.

### 2026-12-20 — Split SDL3 window/audio helpers and extract Web Audio streaming library

**Consumer build-input addition (Web Audio).**
- Music-streaming JavaScript helpers moved from `engine/audio/webaudio/audio_library.js` into `engine/audio/webaudio/audio_stream_library.js`, which `engine/CMakeLists.txt` links alongside `audio_library.js` via `--js-library` and lists in `INTERFACE_LINK_DEPENDS`. It joins the consumer build-input inventory above.
- No public C++ API or behaviour changed. Consumers linking `LabradorEngine` via CMake pick up the second `--js-library` automatically.

### 2026-12-20 — Organise `tools/` into category subfolders and `samples/components/` into `gallery/` and `tests/`

**Script and sample-path reorganisation.**
- Top-level scripts in `tools/` moved into `tools/lib/`, `tools/checks/`, `tools/ci/`, `tools/release/`, `tools/verify/`, and `tools/dev/` (including `tools/input_drive/hold_key.ps1` → `tools/verify/hold_key.ps1`, `tools/grid_sheet.py` → `tools/dev/grid_sheet.py`, and `tools/package_windows_samples.py` → `tools/release/package_windows_samples.py`). `tools/tests/` mirrors this layout in subpackages.
- `samples/components/` moved gallery sources into `gallery/` and tests/fixtures into `tests/`, keeping the eleven copyable component pairs at `samples/components/`.

### 2026-12-20 — Move shared browser test runner from `tests/render/web/` to `tests/web/`

**Consumer-visible test-runner path change.**
- The 27 shared browser page runners, protocol helpers, and bundle drivers moved from `tests/render/web/` to `tests/web/` (keeping only the 6 render-specific WebGL2 files in `tests/render/web/`: `context_loss_tests.cpp`, `test_window.cpp`, `shell.html`, `pixel_artifacts.mjs`, `pixel_diagnostics.mjs`, and `webgl_extension.mjs`).
- Consumers invoking the runner in CI should update:
  - old: `external/labrador/tests/render/web/run_page.mjs`
  - new: `external/labrador/tests/web/run_page.mjs`
  (similarly for `run_firefox.mjs`, `run_safari.mjs`, `page_harness.mjs`, `page_wait.mjs`, and `sample_key.mjs`).
- Extracted Emscripten browser discovery and page-test registration from root `CMakeLists.txt` into `cmake/web_page_tests.cmake`; no CTest names or counts change.

### 2026-12-20 — Tolerate RPC_E_CHANGED_MODE in Windows COM initialization and refresh live docs (H14)

**Silent behaviour change.**
- On Windows, `Application::initialize()` now tolerates `RPC_E_CHANGED_MODE` from `CoInitializeEx(nullptr, COINITBASE_MULTITHREADED)` when the calling thread has already joined an apartment (for example STA initialized by SDL3 or shell dialogs), without throwing and without calling `CoUninitialize()` on destruction. Other `FAILED(hr)` results still throw `std::runtime_error`.

### 2026-12-20 — Reset BroadPhase::cell_size() on fewer than two candidates (H08)

**Silent behaviour change.**
- `BroadPhase::find_pairs()` and `BroadPhase::find_colliding_pairs()` now reset `cell_size()` to `0.0f` inside `clear_buffers()` when fewer than two live candidates are submitted, instead of returning the previous call's cell size.

### 2026-12-20 — Fix CMake shader/tool discovery, warning isolation, consumer packaging, CI workflows, and tooling hygiene (H11, H12, C083)

**Cross-platform shader-compiler discovery, third-party warning isolation, safer consumer packaging, and tooling/CI hygiene.**
- Shader & material builds: added shared `labrador_find_fxc()` (with `NO_CMAKE_FIND_ROOT_PATH`) in `cmake/compile_shaders.cmake` and reused it in `cmake/add_material.cmake`; searched both `$ENV{VULKAN_SDK}/Bin` and `$ENV{VULKAN_SDK}/bin` for SPIR-V `dxc`, restricting `NO_DEFAULT_PATH` to Windows hosts so Linux/macOS can use `PATH` while Windows still rejects the Windows SDK non-SPIR-V `dxc.exe`; anchored `cmake/embed_material.cmake`'s uniform check to line/statement start so comments and identifiers containing `uniform` are allowed.
- Targets & consumer helpers: split `labrador_base_settings` out of `labrador_settings` in `cmake/settings.cmake` so `LabradorStb` keeps base language/ABI/Emscripten flags without inheriting top-level strict warnings (explicit `/w` or `-w` on `LabradorStb`); quoted Emscripten `SHELL:` paths (rejecting embedded quotes) in `cmake/add_game.cmake`, restricted `INSTALL_RELEASE` to Windows, checked `CMAKE_INSTALL_CONFIG_NAME` at install time for multi-config generators, and failed loudly if `SDL3::SDL3` is linked without `sdl3/copyright`; inspected `default-features` and `features` in `cmake/dependencies.cmake` even when top-level `dependencies` is absent; registered `vcpkg.json` and `cmake/release_identity.txt` in `CMAKE_CONFIGURE_DEPENDS` in `cmake/version.cmake`; added CTest `TIMEOUT` (`page_TIMEOUT + 30`) in `labrador_page_test`; extended whitespace checking to `*.hlsli`; and added `linux-release-null`, `macos-release-null`, `linux-debug-vulkan`, `linux-release-vulkan`, and explicit `LABRADOR_WINDOW_BACKEND: web` in `CMakePresets.json`.
- Consumer packaging & CI/tooling: added `tools/web_bundle/bundle.mjs` and `tests/render/web/page_wait.mjs` to `tools/consumer_check/assemble.py`; added explicit workflow-level `permissions: contents: read`, extracted shared local composite actions under `.github/actions/` (`vulkan-sdk`, `swiftshader`, `mesa-llvmpipe`, `firefox-job`), hardened `msvc-env/action.yml`, aligned `desktop-portable.yml` caching/device/artifact checks, aligned `website.yml` concurrency, and aligned `tools/master_watch.py` polling timeout with `master-watch.yml`; fixed UTF-8 decoding, timeouts, pipe/socket cleanup, atomic Windows sample ZIP writing with required notices/`SDL3.dll`, `guide_check.py` stdout-only JSON parsing, `verify_changes.py` sibling import path, `fetchcontent_check.py` CMake 3.26 + non-empty `--work-dir` refusal, `save_check` POSIX desktop support + Win32 RAII `ScopedHandle`, `hold_key.ps1` `try`/`finally` key-up, and retired `d3d12`/`directxtk` references.

### 2026-12-20 — Fix render backend lifecycle, target clearing, GL context safety, and Vulkan sync/portability defects (H04)

**Safer D3D11/GL/Vulkan/Null lifecycle, context-token teardown, target clear ordering, and Vulkan portability.**
- Shared render & checks: moved `PostFrameConstants`, `pack_post_frame_constants()`, `effective_post_effect()`, `check_post_values_for_builtin()`, `check_render_target_request()`, and `check_view_target_call()` into `engine/render/renderer_checks.{h,cpp}` with zero graphics API types; `check_view_index()` takes a `caller` label; `crt_values()` rejects non-finite `back_buffer_size`; `intersect_clip_rect()` widens edge arithmetic to `int64_t` and clamps negative extents in both branches; `TextObject` measures into locals before committing state; `ViewportManager` throws `std::invalid_argument` on invalid `ScreenLayout`; `RenderResources::forget_render_target_named()` clears stale render-target metadata when a non-RT texture overwrites a name.
- D3D11: removed eager deferred-context clears from `set_view_target()` (clearing each unique active game render target once on the immediate context in `submit()` before `ExecuteCommandList`), validates targets before mutating view state, clears `frame_begun` on device loss and before resize (restoring only on `rebuilt && restart`), separates `release_device_dependent_resources()` from `OnDeviceLost()`, sizes `create_scene_target()`/`back_buffer_size()` from `GetScreenViewport()`, clears new render targets to transparent black, checks device/RTV and resizes pixels before `Map()` in `read_back_buffer()`, adds self-sampling check in `draw_text_impl()`, defers `requested_swap_interval` updates to `end_frame()`, returns `ComPtr<ID3D11CommandList>` from `finish()`, and clamps negative viewport extents to `0`.
- OpenGL / WebGL2: added `GlContextToken` liveness/generation checks so `~GlTexture()` only deletes objects on the alive, matching-generation, current context; added `glDeleteBuffers`/`glDeleteVertexArrays`/`glDeleteSamplers` and `release_gl_resources()` called from `~Impl()` and `create_device()` failure cleanup; guarded GL entry points on `context_ready()`; cleared `frame_begun` at the start of `begin_frame()`; shared `create_gl_offscreen_target()` with RAII ownership; verified `SDL_WINDOW_OPENGL` and `SDL_GL_GetAttribute` RGBA8/double-buffer/3.3-core on SDL3 GL (querying `SDL_GL_GetSwapInterval` even if setting fails); skipped non-positive viewports in `replay()`, validated before clearing `clip_rect` in `set_view_target()`, guarded `wglMakeCurrent(dc, nullptr)` on current context, and added `"apple software renderer"`/`"swrast"` software checks.
- Vulkan: `release_texture()` waits for device idle before destroying live resources; enabled validation layers under `#if !defined(NDEBUG)`; added `VK_KHR_portability_enumeration`, `VK_KHR_swapchain`, and `VK_KHR_portability_subset` probing; added swapchain format & composite-alpha fallbacks and committed `present_mode_`/`present_mode_stale_` only after swapchain creation succeeds; clamped signed `output_size_` before `uint32_t` cast; guarded `end_upload()` free and staging-buffer unwind with `vkDeviceWaitIdle`; called `abandon_commands()` on non-device-lost `vkEndCommandBuffer`/`vkQueueSubmit` errors; added `teardown_device()` for failed/repeated `create_device()`; cleared frame/view state in `on_device_lost()` (restoring on `rebuilt && restart`); ensured the post-pass render-target layout barrier runs on unwind via RAII guard; widened scissor bounds to `int64_t`; and validated image format properties and framebuffer limits in `add_render_target()`.
- Null: added `target` and monotonic cross-primitive/cross-view `order` fields to `RecordedSprite`/`RecordedTriangle`, restored default back-buffer viewport in `begin_overlay()`, and committed `device_created = true` last in `create_device()`.

### 2026-12-20 — Fix app lifecycle and Win32, SDL3, and Web window defects (H02)

**Initialization guards, Win32/SDL3/Web window state safety, and SDL3 HiDPI/input/key-label fixes.**
- `Application` now tracks `initialized_` explicitly: a second `initialize()` throws `std::logic_error`, `run()` requires prior `initialize()`, `set_resolution()`/`set_fullscreen()` guard missing window/resolution state, and `initialize()` suspends audio and gamepad readers when starting hidden/suspended.
- `run_app` on Emscripten constructs and initializes into a local `std::unique_ptr<Application>` before moving into the static lifetime holder, resets it on startup exception, and uses `"application failure: %s\n"` for fallback stderr diagnostics.
- SDL3 `Window` disables quit-on-last-window-close and touch-synthesized mouse events, flushes stale window/quit events on teardown, enables `SDL_WINDOW_HIGH_PIXEL_DENSITY`, sizes fullscreen windows to monitor bounds and reports initial pixel size on visible `defer_show` / hidden `enter_fullscreen`, syncs and checks `SDL_SetWindowFullscreen` (forwarding `on_fullscreen_changed`), guards minimize/restore with `resume_from_minimized()` and rounded-up wait timeouts, deduplicates pixel size reports, filters indirect/mouse-emulated touch and maps `(touchID, fingerID)` to collision-free `uint32_t` IDs, populates key labels in `refresh_key_labels()`, validates options before `Impl` construction and throws on cursor creation failure, and wraps `resize_client()` notification exceptions.
- SDL3 `utf8_from_wide()` delegates to `labrador::narrow()`, `sdl_keys` adds `sdl_scancode_from_key()`, and SDL3 video/audio/gamepad shutdown calls `SDL_Quit()` once `SDL_WasInit(0)` reaches zero.
- Web `Window` restores the Wasm stack in `finally` on pointer callbacks, gates `preventDefault()` on `!closed`, schedules `on_closed` before `Module.onError`/`Module.onQuit`, guards multi-callback handlers on `!closed`, clears held buttons and notifies `on_mouse_capture_lost()` on hidden visibility transitions, handles `webkitfullscreenerror` and removes stale deferred fullscreen calls, and notifies `on_suspending()` when opened in a hidden tab.
- Win32 `Window` updates `HWND_TOPMOST`/`HWND_NOTOPMOST` Z-order and validates state safely across fullscreen transitions, guards reentrant close in handlers/loops, assigns `created->handle` in `WM_CREATE`, zero-initializes and checks `GetClientRect` results, and dirties key labels only on activation (`WM_ACTIVATEAPP` with `w_param != 0`); `win32/key_labels.cpp` caches the reverse key-position table once.

### 2026-12-20 — Fix audio streaming, ownership, SDL3 mixer, and Web Audio defects (H03)

**RAII stream closing, mono Ogg stereo duplication, resampler continuity, and Web Audio lifecycle fixes.**
- Added `AudioDevice::close_music_stream(StreamHandle)` across SDL3, Web Audio, and Null backends (with tombstone slots so existing handles remain valid and closed handles throw `std::out_of_range`).
- `MusicStream` is now non-copyable and non-movable, validates non-null `device` and valid `stream` in its public constructor (keeping `MusicStream::silent()` separate), and closes its stream automatically in `~MusicStream()`.
- `OggVorbisStream` duplicates mono channels to L+R, clamps `max_frames` against `int` overflow, mirrors `byte_reader.cpp` file/directory checks, propagates `VORBIS_outofmem` as `std::bad_alloc`, returns `bool` from `rewind()`, tracks `last_error()`, and removes unused `seek_frame()`.
- SDL3 audio adds a persistent source-frame carry buffer for non-48 kHz streams (eliminating dropped frames and phase resets), preallocates stream rings outside the audio mutex, moves `WaveTables` access off the audio mutex, reserves parallel voice/stream tables before committing, stops empty looping streams on EOF, resets playback before resuming recovered output (checking `SDL_ResumeAudioStreamDevice`), and sanitizes NaN/extreme pitch/loop wrapping in `SoftwareMixer`.
- Web Audio preserves unplayed chunks across `stream_pause`/`stream_resume` and finishes cleanly instead of wedging near EOF, settles stream completion before branching in stream verbs, reserves C++ tables before JS mutation with rollback in `add_stream`, uses unsigned `>>> 2` pointers in `stream_push`, tracks/converges `suspend()`/`resume()` promises, releases device slots in `finally` on `close()` throw, drops `play_wave` when `context.state !== "running"`, and reuses `pump_stream` scratch buffers.

### 2026-12-20 — Harden untrusted input parsers, texture admission, and JSON/save safety (H05)

**Stricter validation and safer writes across parsers, render texture upload, and save paths.**
- `write_json_file` now writes to a sibling temporary file, verifies `flush()` and `close()`, rejects paths with no filename, and atomically replaces the target via `std::filesystem::rename`; `JsonWriter::key`/`string` handle empty `std::string_view` safely and reject lengths past `rapidjson::SizeType`.
- `user_save_directory` now rejects `DEL` (`0x7F`), trailing space or dot, and reserved Windows device names (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`, bare or before `.`).
- `read_xwb_file` now rejects >2-channel PCM as well as MS-ADPCM, performs MS-ADPCM arithmetic in `uint64_t` with overflow guards, and enforces a 256 MiB cumulative decoded PCM budget per bank; SDL3 `build_mixer_bank` validates channels, sample rate, whole frames, portable limits, and loop bounds.
- `add_texture_asset` validates `TextureData` dimensions, mip chain shape, per-level layout, and overflow-safe pixel-buffer bounds across D3D11, GL, Vulkan, and Null backends (after existing device-limit checks).
- `decode_png` disables text and unknown ancillary chunks, caps `max_icc_size` at 256 KiB, and bounds `zlibsettings.max_output_size` to the inspected filtered scanline byte budget (including Adam7 interlacing).
- `bake_truetype_font_bytes` validates SFNT/TTC directory and table bounds (`head`, `hhea`, `maxp`, `cmap`, `hmtx`, `loca`/`glyf`) before calling `stb_truetype`, bounds `padding` to `[1, 64]` and `max_atlas_side` to `[64, 16384]`, guards glyph packing and atlas doubling against overflow, and validates and includes BMP `stand_in` in the baked codepoint set.
- `read_sprite_sheet` rejects duplicate frame and animation strip names; `MaterialTable` validates `source.name` for empty/NUL before formatting diagnostics; D3D11 `CreateWindowSizeDependentResources` clamps signed dimensions before casting to `UINT`; sample `nine_slice` and `Slider` reject non-finite geometry/scales and guard `value_at(NaN)`.
- Updated `SECURITY.md` for current backends, `stb_truetype`/`stb_vorbis`, ASan status, and parser bounds; hardened `tests/render/web/run_page.mjs` `--collect` and `tools/flash_check/flash_check.mjs`.

### 2026-12-20 — Fix core, collision, scene, UI, asset-loader, and input hygiene defects (H06)

**Stricter preconditions and correctness fixes across core, math, collision, scene, UI, assets, and input.**
- `Scene::add(nullptr)` now throws `std::invalid_argument` instead of queuing an unremovable null pointer; `Scene::set_bounds` now rejects non-finite bounds with `std::invalid_argument`.
- `StateContext::push` callback overloads now reject empty `std::function` callbacks immediately with `std::invalid_argument`; `StateContext::pop` now checks projected stack depth across queued operations.
- `segment_cast_shape` and `shape_intersects_rectangle` now use `shape.bounding_box()` for `ShapeType::rectangle` (avoiding UB on custom `Shape` subclasses), compute cast intermediates in `double`, return `false`/empty for negative-extent regions, and reject null collider shapes with `std::invalid_argument`.
- `KeyboardState` adds `focus_epoch` (incremented on focus loss) so losing and regaining focus between two polls suppresses phantom `released()` edges; `Mouse` ignores unfocused wheel deltas and publishes zero buttons/wheel while unfocused.
- `GamepadReader::vibrate` now runs `check_vibration()` consistently on SDL3 and Web as well as `ScriptedGamepadSource`; SDL3 stops vibration on departed/replaced slots before closing handles and flushes joystick/gamepad events after `SDL_UpdateGamepads()`.
- `read_truetype_font_definition` decodes UTF-8 strictly to BMP scalar values and propagates out-of-range integer `stand_in` errors; `ResourceLoader::register_kind` rejects empty `load` callbacks and built-in loaders check subsystem pointers before dereferencing.

## v0.5.0 (2026-12-13)

### 2026-12-13 — Phase 5.1: verify CMake FetchContent consumption and document adoption routes (REV#65)

**Additive Release notice installation in `cmake/add_game.cmake` and verified `FetchContent` support.**
`labrador_add_game(... INSTALL_RELEASE)` in `cmake/add_game.cmake` now also copies
`${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/stb/copyright` to
`notices/stb.txt` when present, matching the `stb` dependency added in Phase 4.5.
Added `tools/consumer_check/fetchcontent_check.py` to verify offline and end-to-end
CMake `FetchContent` consumption without leaking engine tests or samples. Existing
consumers require no changes.

### 2026-12-13 — Phase 4.6: add streamed Ogg Vorbis music across SDL3, Web Audio, and null backends (GAP#2)

**Additive streamed Ogg Vorbis music.**
Added `AudioDevice::StreamHandle` and stream verbs (`open_music_stream`,
`play_stream`, `stop_stream`, `pause_stream`, `resume_stream`,
`set_stream_volume`, `stream_state`, `is_stream_looping`) in
`engine/audio/audio_device.h`, `engine/audio/music_stream.h` (`MusicStream`
with sound-group volume integration and `MusicStream::silent()`), music
registry methods in `engine/audio/audio_resources.h`, and the built-in
`"music"` manifest kind (`<directory><name>.ogg`) in `ResourceLoader`.
Implemented incremental Ogg Vorbis decoding via `stb_vorbis.c` across SDL3
(ring-buffered 48 kHz mixing with decoding in `AudioDevice::update()`), Web
Audio (chunked `AudioBufferSourceNode` scheduling, fixing `AudioContext`
unlock for stream-only apps), and Null (validated stream recording). Existing
consumers require no changes.

### 2026-12-13 — Phase 4.5: add stb and load-time TrueType font atlas baking (GAP#12)

**New vcpkg dependency (`stb`) and additive TrueType font atlas baking.**
Added `"stb"` to `vcpkg.json` (MIT or public domain CC-PDDC) and compiled
`stb_truetype.h` / `stb_rect_pack.h` in a private `LabradorStb` static library.
Consumers using vcpkg must add `"stb"` to their own `vcpkg.json` dependencies
when moving their engine pin across this commit.
Added `engine/render/truetype_font_file.h` (`CodepointRange`,
`TrueTypeFontOptions`, `bake_truetype_font_bytes`, `read_truetype_font_file`),
`add_font_asset` / `load_truetype_font_asset` in
`engine/render/resource_factory.h`, `engine/assets/truetype_font_loader.h`, and
the built-in `"truetype_font"` manifest kind in `ResourceLoader`.

### 2026-12-13 — Phase 4.4: add game-owned offscreen render targets across all render backends (GAP#3)

**Additive game-owned offscreen render targets.**
Added `add_render_target` and `restore_render_targets` in
`engine/render/resource_factory.h`, `RenderResources::is_render_target` in
`engine/render/render_resources.h`, and `Renderer::set_view_target` /
`view_target` in `engine/render/renderer.h` across Direct3D 11, OpenGL 3.3 /
WebGL2, Vulkan, and Null renderers. A view bound to a render target clears
transparent (`(0, 0, 0, 0)`), draws in top-row-first pixel coordinates, and can
be sampled by subsequent views in the same frame. Existing consumers require no
changes.

### 2026-12-13 — Phase 4.3: add DrawList::draw_triangles and draw_polygon across all render backends (GAP#6)

**Additive filled untextured primitives.**
Added `PrimitiveVertex`, `DrawList::draw_triangles`, and
`DrawList::draw_polygon` in `engine/render/renderer.h` across Direct3D 11,
OpenGL 3.3 / WebGL2, Vulkan, and Null renderers (reusing the built-in white
texture and premultiplied blend, with camera transform, clip-rect support, and
exact call-order interleaving with sprites and text). Existing consumers
require no changes.

### 2026-12-13 — Phase 4.2: add DrawList scissor clip rectangles across all render backends (GAP#5)

**Additive `DrawList` scissor clipping.**
`DrawList::set_clip_rect`, `DrawList::clear_clip_rect`, and
`DrawList::clip_rect` restrict subsequent draws to a pixel-space rectangle
intersected with the active viewport across Direct3D 11, OpenGL 3.3 / WebGL2,
Vulkan, and Null renderers. Existing consumers require no changes.

### 2026-12-13 — Phase 4.1: add JsonWriter, write_json_file, and user_save_directory (OCA-76)

**Additive JSON writing and save-directory helpers.**
`engine/assets/json.h` now exposes `JsonWriter`, `write_json_file`, and
`JsonValue::as_integer` / `as_number` / `as_boolean` (keeping RapidJSON hidden
behind pimpl). `engine/app/content_root.h` now exposes `user_save_directory`
(Windows `%LOCALAPPDATA%`, Linux `$XDG_DATA_HOME` / `~/.local/share`, macOS
`~/Library/Application Support`, WebAssembly `/save/<app_name>`) and
`sync_user_save_directory`. Existing consumers require no changes.

### 2026-12-13 — Phase 3.5: add SDL3 desktop window, GL/Vulkan SDL3 contexts, and Linux/macOS presets & CI

**New window backend & portable desktop presets (`LABRADOR_WINDOW_BACKEND=sdl3`).**
`LABRADOR_WINDOW_BACKEND` (`win32`, `sdl3`, or `web`) now selects the shell's
window implementation behind `engine/app/window.h`, defaulting to `win32` on
Windows, `sdl3` on Linux/macOS, and `web` on Emscripten (with opt-in
`-DLABRADOR_WINDOW_BACKEND=sdl3` on Windows for `gl`, `vulkan`, and `null`
renderers). Added `engine/app/sdl3/` (`Window`, key/mouse/cursor translation,
motion preference), `engine/render/gl/sdl_context.cpp` (OpenGL 3.3 Core over
`SDL_GL`), `SDL_Vulkan_CreateSurface` support in
`engine/render/vulkan/device_resources.cpp`, Linux/macOS presets in
`CMakePresets.json`, and `.github/workflows/desktop-portable.yml`. Existing
Windows and WebAssembly consumers require no changes.

### 2026-12-13 — Phase 3.4: make desktop core, Vulkan surface types, and samples portable

**Additive portability (`content_root`, `ThreadPool`, `gl_functions`, Vulkan `DeviceResources`, `labrador_add_game`).**
`executable_directory()` now supports Linux (`/proc/self/exe`) and macOS
(`_NSGetExecutablePath`), `ThreadPool` provides a persistent C++20 worker pool
on non-Windows desktop platforms, `engine/render/gl/gl_functions.h` and
`engine/render/vulkan/device_resources.h` no longer depend on Win32 `HWND` or
`RECT` types on non-Win32 builds, and `labrador_add_game(...)` plus the six
desktop samples build without Windows-only `WIN32`/manifest options on POSIX
hosts. Existing Windows and WebAssembly consumers require no changes.

### 2026-12-13 — Phase 3.3: replace XAudio2 audio backend with SDL3 and retire DirectXTK

**Backend replacement & removed dependency (`LABRADOR_AUDIO_BACKEND=sdl3`, removed `directxtk[xaudio2redist]`).**
The XAudio2/DirectXTK audio backend (`engine/audio/xaudio2/`) has been replaced
by `engine/audio/sdl3/`, powered by `SDL3::SDL3` pull-mode audio streams and a
deterministic stereo 48 kHz software mixer. `LABRADOR_AUDIO_BACKEND` now
defaults to `sdl3` on desktop (`webaudio` on Emscripten); `xaudio2` is no longer
a valid backend value, and `directxtk` (with `xaudio2redist`) has been removed
from `vcpkg.json`.

Migration: remove any explicit `-DLABRADOR_AUDIO_BACKEND=xaudio2` override (or
change it to `sdl3`), remove `directxtk` from your consumer `vcpkg.json` (keeping
`sdl3`), and replace the `DirectXTK.txt`, `DirectXMath.txt`, and
`XAudio2Redist.txt` install notice rules with `notices/SDL3.txt`:

```diff
-install(FILES "${vcpkg_share}/directxtk/copyright"
-    DESTINATION notices RENAME DirectXTK.txt)
-install(FILES "${vcpkg_share}/directxmath/copyright"
-    DESTINATION notices RENAME DirectXMath.txt)
-install(FILES "${vcpkg_share}/xaudio2redist/copyright"
-    DESTINATION notices RENAME XAudio2Redist.txt)
+install(FILES "${vcpkg_share}/sdl3/copyright"
+    DESTINATION notices RENAME SDL3.txt)
```

### 2026-12-13 — Phase 3.2: replace XInput gamepad backend with SDL3

**Backend replacement & new dependency (`LABRADOR_INPUT_BACKEND=sdl3`, `sdl3` in `vcpkg.json`).**
The desktop `GamepadReader` backend (`engine/input/xinput/`) has been replaced
by `engine/input/sdl3/`, powered by `SDL3::SDL3` (`sdl3` 3.4.14 in `vcpkg.json`),
expanding desktop gamepad support beyond XInput-only controllers to DualSense,
Switch Pro, 8BitDo, and other SDL3-mapped controllers. `LABRADOR_INPUT_BACKEND`
now defaults to `sdl3` on desktop (`web` on Emscripten); `xinput` is no longer
a valid backend value.

Migration: remove any explicit `-DLABRADOR_INPUT_BACKEND=xinput` override (or
change it to `sdl3`) and add `sdl3` to your consumer `vcpkg.json` if you
maintain your own manifest.

### 2026-12-13 — Phase 3.1: remove render/d3d12 backend

**Removed backend & source break (`LABRADOR_RENDER_BACKEND=d3d12`, `MaterialKind::d3d12`).**
The Direct3D 12 render backend (`engine/render/d3d12/`), its CMake presets
(`x64-debug-d3d12`, `x64-release-d3d12`), and `MaterialKind::d3d12` in
`engine/render/material.h` have been removed per the 2026-12-13 C3 adoption
decision. The engine now maintains four render backends: `d3d11`, `gl` (desktop
OpenGL 3.3 / WebGL2), `vulkan`, and `null`.

Migration: switch any `LABRADOR_RENDER_BACKEND=d3d12` preset to `d3d11` (the
Windows default) or `vulkan`, and remove any `MaterialKind::d3d12` switch arms:

```diff
-	case labrador::MaterialKind::d3d12:
 	case labrador::MaterialKind::d3d11:
```

### 2026-12-13 — Phase 2 (B4): add labrador_add_game CMake helper and labrador::run_app

**Additive consumer build helper (`cmake/add_game.cmake`).** Consumers that add
Labrador as a subdirectory now receive the `labrador_add_game(...)` CMake
function (handling Windows and Emscripten targets, content mirroring/embedding,
optional smoke test registration, and optional Release staging) alongside the
platform-neutral `labrador::run_app(...)` entry helper in `engine/app/run_app.h`.
Existing CMake files continue to work unchanged.

### 2026-12-13 — Phase 1 (A5): apply API and performance paper cuts

**Source break (`RectangleF::from_center`).** The 3-argument constructor
`RectangleF(const Vector2F& center, float half_width, float half_height)` is
replaced by the named static factory
`RectangleF::from_center(const Vector2F& center, float half_width, float half_height)`
to prevent confusion with `RectangleF(position, size)` and
`RectangleF(x, y, width, height)`. Migrate callers as in
`samples/local_multiplayer/arena.cpp`:

```diff
-RectangleF(this->positions_[player], player_half_size, player_half_size)
+RectangleF::from_center(this->positions_[player], player_half_size, player_half_size)
```

**Source break (`SoundBank` mutators).** Playback and control methods on
`SoundBank` (`play_wave`, `play_effect`, `stop_effect`, `pause_effect`,
`resume_effect`, `set_effect_volume`, `set_effect_pitch`, `set_effect_pan`) are
no longer `const`. Callers holding a `const SoundBank*` to play or adjust audio
should use `SoundBank*` (already returned by `AudioResources::sound_bank`).
Query methods (`audible`, `resolve_wave`, `resolve_effect`, `effect_state`,
`is_effect_looping`) remain `const`.

**Behaviour change (`ApplicationOptions::view_capacity`).**
`ApplicationOptions::view_capacity` now defaults to `1` instead of `4`.
Single-view games no longer need to override it; multi-view or split-screen
games that previously relied on the default of `4` must set
`options.view_capacity` explicitly to their maximum simultaneous view count.

### 2026-12-13 — Phase 1 (A4): decouple consumer CMake settings, auto-locate fxc, and clean up DirectXMath/json buffer

**Build behaviour change.** `labrador_settings` now carries only mandatory
language, ABI, floating-point and platform settings (`cxx_std_20`, `/utf-8`,
`/fp:precise` / `-ffp-contract=off`, Emscripten exception/stack options and
Win32 macros). Warning-as-error flags (`/W4 /WX /permissive- /sdl` on MSVC;
`-Wall -Wextra -Wpedantic -Werror` on Clang/GCC) moved to a separate
`labrador_strict_warnings` interface target that `LabradorEngine` and
`LabradorMath` link `PRIVATE` and that top-level Labrador builds attach to
`labrador_settings` under `PROJECT_IS_TOP_LEVEL`. External consumer targets
linking `labrador_settings` are no longer forced to compile with `/WX` or
`-Werror`; link `labrador_strict_warnings` explicitly if you want the engine's
warning policy on game targets.

`check_engine_includes` now runs only for top-level Labrador builds rather than
every external consumer build, and `compile_hlsl()` auto-locates installed
Windows 10/11 SDK `fxc.exe` folders before falling back to `PATH`.

### 2026-11-20 — Allow contact responses to mutate either participant

**Source break.** `CollisionObject::on_contact` now receives
`CollisionObject& other` in place of `const CollisionObject& other`. Drop
`const` from the first parameter of the override in `samples/collision/body.h`
and its definition in `samples/collision/body.cpp`, as in this sample migration.

```diff
-void on_contact(const labrador::CollisionObject& other,
+void on_contact(labrador::CollisionObject& other,
     const labrador::Vector2F& normal, float penetration) override;
-void Body::on_contact(const CollisionObject& other,
+void Body::on_contact(CollisionObject& other,
     const Vector2F& normal, float penetration)
```

Each pair is measured before dispatch. Both halves receive that manifold with
opposite normals, and mutation during a pair can affect later measurements.
Retirement during dispatch preserves the pair's second callback and skips
later pairs involving the retired object. Scene destroys it at `end_tick`.
See the [contact contract and migration evidence](docs/review/colourwars-reports/contact.md)
for [issue #124](https://github.com/matt439/Labrador/issues/124).

### 2026-11-20 — Refuse known software in ordinary Direct3D Release startup

**Behaviour change.** Direct3D 11 and 12 use the reported device kind to
exclude software adapters from hardware selection. The check covers the
DXGI flag, Microsoft Basic Render Driver IDs and its known name. Ordinary
Release builds now refuse an unflagged known software adapter. Debug keeps
its hardware-first selection and WARP fallback.

Set `-DLABRADOR_D3D_SOFTWARE_TEST=ON` at configure time to force WARP for the
selected native Direct3D build and its linked programs. It defaults to OFF,
persists in the CMake cache and reports the selected device and software kind.
See the [configuration and consumer contract](docs/verification/render-software-tests.md).

### 2026-11-20 — Distinguish renderer startup requirement refusals

Renderer startup throws `RenderDeviceUnavailable` when an explicit device or
capability check rules out startup. Examples include no acceptable Direct3D
adapter, missing required WGL capabilities, Vulkan driver or required extension
absence, and a browser without WebGL2. The exception retains the backend
diagnostic and its native error code where available.

Callers can catch this category before the ordinary startup-failure handler.
Runtime recovery, ambiguous WebGL context creation, invalid state, content,
shader and audio failures keep their own error paths. Unexpected enumeration
and capability errors remain API failures. See the
[Windows release guide](website/src/content/docs/docs/guides/windows-release.mdx)
for a consumer catch example.

### 2026-11-20 — Expose best-effort keyboard labels for rebinding

`Keyboard::label(Key)` supplies a borrowed UTF-8 display label when a position
has a usable label. `label_revision()` changes when `poll()` publishes a
different label map. The label view is valid until the next poll or destruction.
Key positions and saved tokens keep their existing meanings, including
`international_backslash`.

Win32 uses the active thread layout. Browsers use observed unmodified printable
keys on the canvas, so unseen keys can lack labels. The rebinding gallery
falls back to the saved token for unavailable, unrenderable or oversized
labels. Direct `Window` owners can call `refresh_key_labels()` before polling
keyboard input. See the [rebinding guide](website/src/content/docs/docs/guides/rebinding.mdx)
for the display and platform limits.

## v0.4.0 (2026-11-17)

### 2026-11-17 — Select native and canvas cursor shapes

`Window` and `Application` now offer `set_cursor_shape`/`cursor_shape` with
`CursorShape::arrow`, `hand`, `text`, `crosshair`, `move` and `not_allowed`.
`ApplicationOptions` and `WindowOptions` append an optional `cursor_shape`
field with a `std::nullopt` default, preserving existing positional fields.
The default leaves the native arrow or page-authored canvas CSS in charge;
`std::nullopt` clears an explicit choice. Read-back is the requested choice,
not the physical pointer or computed page style. Invalid choices throw before
changing a live selection.

Visibility and confinement remain independent. Hiding/showing retains the
selected shape. A browser now restores the prior canvas cursor value and
priority instead of clearing an authored inline cursor when showing again.
Close, destruction and failure release a still-owned cursor override; a
later page value/priority change is preserved. Code that wants an explicit
arrow rather than page CSS can request `CursorShape::arrow`.

The components gallery chooses its own hover and captured-drag cues; engine
widgets gain no automatic pointer policy. System handles remain OS-owned,
and these APIs change no system cursor theme or other page element.

### 2026-11-17 - Define a specific renderer-startup refusal category

**New API.** `RenderDeviceUnavailable` in
`engine/render/device_unavailable.h` derives from `std::runtime_error` and
preserves the backend reason in `what()`. It represents genuine startup
device/context requirement absence rather than proof of a physically missing
GPU. Existing runtime-error handlers remain compatible; a consumer may catch
the narrower category first to choose its own startup message or graphics
policy. It does not select a fallback backend. Content, authored shaders,
invalid arguments/state, unrelated API failures, audio and runtime device-loss
recovery are outside the category. Backend classification is qualified
separately from this additive exception type.

### 2026-11-17 - Report selected-device texture dimension limits

**New API and load diagnostics.** `Renderer::texture_dimension_limit()` returns
the selected API device's maximum 2D texture width or height in texels as an
optional unsigned value. It is absent before successful device creation,
during device loss or recreation, and on the null renderer. Restoration
refreshes the selected-device bound before notifying the game. This describes
a dimension bound, not format support or an allocation guarantee; it is
separate from `RenderResources::texture_size(texture)` and Direct3D 12's
256 texture-name capacity.

An upload beyond a known device bound now fails before allocation with the
texture name, requested width and height, and selected-device limit in its
diagnostic. Existing format, image-data and narrower per-format checks stay
in force. Split or reduce an oversized image rather than relying on a later
graphics-API failure. PNG's independent 16384 admission bound is unchanged;
a larger reported device limit does not raise it, and a missing device limit
does not impose a guessed one.

GL uploads made while a context is lost or awaiting restoration are refused
by texture name, instead of publishing a resource from ignored GL calls.

### 2026-11-17 - Set native window titles and select optional icon resources

**New API and optional native resources.** `Application::set_window_title`
and `Window::set_title` update a native caption; a browser host keeps its
document title. `ApplicationOptions::window_icon_resource` and the matching
WindowOptions field select a named icon in the process executable. An
explicit missing resource fails startup by name. An unset choice still tries
`IDI_ICON` and permits its absence. Shared icon handles belong to the process
resource cache, and the window does not destroy them. Browsers ignore the
native icon choice and retain their favicon.

The template's optional `GAME_ICON_FILE` builds a caller-supplied `.ico` into
the executable as `GAME_ICON`; `main.cpp` explicitly selects it only with
that option enabled. Copies wanting the recipe take `game_icon.rc`, the
native CMake block and the guarded main.cpp assignment together. The installed
game needs no loose icon file or additional installer.

**Checked text.** Native startup titles containing embedded NUL now throw
`std::invalid_argument` instead of being silently truncated. The new runtime
setter refuses them too. Remove or deliberately truncate such text before
handing it to the window; empty captions remain valid. New option fields are
appended with defaults, preserving earlier aggregate field positions.

### 2026-11-17 - Load direct PCM WAV assets and owned memory banks

**New audio input.** A `wave` manifest asset loads `<directory>/<name>.wav`
as a one-wave bank with a same-name persistent effect. The first-sound guide
uses this route without XWBTool. Existing `sound_bank`/XWB content and playback
remain supported; no dependency or notice changes are required.

`AudioDevice::open_memory_bank(WaveBankData)` takes owned decoded PCM, so
caller containers may be released after loading. Null retains samples for
recording, XAudio2 owns SoundEffects and Web Audio owns AudioBuffers. The
portable route accepts nonempty mono/stereo signed 16-bit frames at
8000–96000 Hz, with checked names, a 2 GiB decoded payload limit per wave
and frame-based loop regions.
Looping voices play from the beginning before repeating the stored region;
zero loop length loops the whole wave. Banks/voices stay with their owning
device implementation; replacing a SoundBank resource does not free them.

`read_wav_file` supports little-endian RIFF PCM8/PCM16 and an optional single
forward integral `smpl` loop, returning owned signed 16-bit samples. Other
encodings, malformed chunk geometry and inconsistent PCM fields fail by name
before publication. `WaveData`, `WaveBankData` and `WaveEncoding` now have
the neutral `engine/audio/wave_data.h` header; `xwb_file.h` continues to
include them, preserving existing type spellings and includes. The audio
sample adds A for the WAV ping alongside its XWB controls. Compressed codecs
and streamed music remain separate work. Web Audio buffer failures now retain
the browser's original reason beside the bank and wave names.

### 2026-11-17 - Share pointer hit arithmetic over authored targets

**New API.** `PointerTarget` and `hit_pointer_target` in
`engine/ui/pointer_target.h` provide a pure query over a page's explicit
rectangles and enabled state. The first enabled match wins, with left/top
edges included and right/bottom edges excluded; the returned index remains
in the original span. Nonfinite points miss. Targets with nonpositive
dimensions or nonfinite coordinates, dimensions or computed endpoints are
skipped. Negative origins remain valid.

The components gallery and LineSweeper pause menu use the same query while
keeping their existing expanded row bands, minimum widths and camera
transforms. Capture, input precedence, focus and gesture completion remain
game policy. A new copy of the gallery uses the engine query instead of the
sample-local `components::PointerTarget` and `components::hit_target`;
`GalleryState` shows the migration to the engine names. `PointerCapture`
still supplies only the copyable gesture policy. Existing engine callers need no migration.

- The components sample now includes a copyable keyboard capture row and a
  game-owned two-action table. The gallery refuses duplicate or protected
  keys, waits for held keys to release, supports cancel/reset and uses stable
  key tokens for data; the new rebinding guide shows the page-owned policy.

### 2026-11-17 - Report defined native process memory and startup endpoints

**Additive timing API and optional reports.** `FrameTimings::first_completed_frame_utc`
records the UTC system-clock endpoint taken just after the first successful
`end_frame`, latched only when that frame is published. It remains unknown
until then and is retained across resets and suspension. It is neither a
steady duration nor GPU completion or display latency; original aggregate
prefixes still compile.

`LineSweeperFrameBench --process-observations on` and the minimal sample's
off-by-default `LABRADOR_SAMPLE_PROCESS_OBSERVATIONS` build option report
native peak resident working set, private committed bytes at a named
live-process exit endpoint and process-creation-to-first-completed-frame
timing. Missing/failed observations stay explicit. No hard limits, new
package or scheduled collection are added.
[The procedure and bounded collection](docs/performance/native-process-observations.md)
define the clocks, endpoints, provenance and comparison limits.

### 2026-11-17 - Report nominal window display metadata

**New API and additive benchmark metadata.** `Window::display_info()` and
`Application::display_info()` return `WindowDisplayInfo`: a session-local
UTF-8 logical monitor id and optional configured whole-Hz nominal refresh.
Windows queries the window's current/nearest monitor and its current mode
on every call. Default, invalid and unavailable values remain unknown;
mode failure can retain a known id without a rate. Browser, closed and
windowless queries are unknown. A native null renderer still has its real
Win32 window's supported metadata. Query on the window/application thread.

Frame-benchmark JSON adds `window_display` start/end snapshots and labels
their sampling context and nominal-only meaning. Collection sits outside
retained frame timings. Analysis preserves and labels this optional metadata
without changing existing pools, targets or verdicts; legacy records remain
valid. Neither the API nor the metadata measures fractional refresh, VRR,
achieved FPS or scan-out. Workload pacing and renderer selection are unchanged.

### 2026-11-17 - Retain matching symbols for optimised Release builds

**Optional copied build recipe.** A game can include
`website/src/walkthrough/release-symbols.cmake` before its engine/game
subdirectories and select `MYGAME_RELEASE_SYMBOLS=ON` for native MSVC Release.
It adds `/Zi /ZH:SHA_256` and full PDB linking with explicit Release
elimination/folding and non-incremental choices. It preserves optimization,
precise floating-point, runtime and IPO selections. The assembler and ordinary
Release path do not enable it, and install rules do not distribute PDBs.
The guide and explicit local tooling cover matching executable/PDB/source
checks and private retention, with no crash upload, signing or publication.

### 2026-11-17 - Declare browser stack dependencies before optimized linking

**Build fix.** Browser consumers retain the private stack helpers used by the
window's pointer callback bridge before optimized native linking. This fixes
undefined stack-operation symbols in Release null-render and ES-module
consumers, which Debug exception tracing could hide. The engine supplies the
exact SDK helper metadata through `--js-library`, including an incremental
link dependency on that file. Existing runtime/export settings and strict
undefined-symbol checks remain in effect. No API migration or new tool is needed.

### 2026-11-17 — Name the ISO extra keyboard position

The ISO extra position between left Shift and Z now reports as
`Key::international_backslash`, with the saved-binding token
`"international_backslash"`. It was previously unmapped. Win32 maps
non-extended set-1 scan `0x56` (normally `VK_OEM_102`); the browser maps
`IntlBackslash`. `Key::backslash` keeps its existing separate position.
All 97 prior valid-key ordinals and tokens are preserved; `Key::count`
continues to be an exclusive bound rather than a key or saved token.

An exhaustive consumer `Key` switch needs a case for the new value.
`key_name` in `engine/input/keyboard.cpp` shows the added case; existing
bindings need no migration. This adds no layout-dependent character label or
binding policy. The mapping tests are synthetic, with no physical ISO-keyboard
acceptance claim.

### 2026-11-17 - Keep the walkthrough's package lookup compatible with released engines

**Configure fix.** The shared game CMake file now checks whether the selected
engine provides `labrador_find_package` before using it. A `v0.3.0` engine
uses `find_package(doctest CONFIG REQUIRED)` instead, so copying the current
walkthrough file after selecting that release does not fail with an unknown
CMake command. Current development engines retain the additional dependency
diagnostic. An existing ordinary lookup needs no change; a copy containing
the unconditional new call can take the conditional block from
`website/src/walkthrough/game-CMakeLists.txt`.

### 2026-11-17 - Share measured-text alignment with explicit snapping

**Additive API.** `aligned_text_position` in `engine/render/text_alignment.h`
places a measured text layout at a point or within a manually supplied
rectangle, using nine `TextAlignment` choices. `TextSnapping::none` preserves
fractional coordinates; `floor` rounds the final position down in the supplied
coordinate space. It does not change the renderer's pixel or camera policy,
align individual lines, or place rotated/mirrored text. The helper's scale is
finite and positive; measured/anchor extents are finite and nonnegative,
including empty text. Invalid inputs fail explicitly.

LineSweeper's pause and top-out rows select floor; its touch labels retain
unsnapped placement. Existing positions and the four website captures are
unchanged. The [guide](website/src/content/docs/docs/guides/sprites-and-text.mdx)
shows the measured call and explains coordinate-space limits.

### 2026-11-17 - Handle browser fullscreen refusal within its owning Window

**Behaviour change.** A browser's asynchronous refusal of a Window-owned
fullscreen entry or exit is handled and reported through
`on_fullscreen_changed` with the actual status on a later frame. It leaves
the game running, without an unhandled Promise rejection. A deferred entry
still waits for eligible user activation. Leaving or closing cancels that
window's queued request, and late owned Promise settlement cannot notify its
closed owner. Current window listeners still report actual platform fullscreen
events, which carry no request identity. Page-owned requests keep their own rejection handling;
other page errors and `Module.onError` remain visible. Games moving their
engine pin need no API or template changes.

### 2026-11-17 - Enable qualified standalone native MSVC Release IPO

**Build default.** Fresh standalone native MSVC Release configurations now
enable capability-checked IPO (`/GL` and `/LTCG`), preserving `/fp:precise`.
The five native Release backends, complete and incremental builds, ordinary
and IPO consumer links and installed game startup were qualified on the named
Windows desktop. Compile/link costs and executable sizes vary; the measured
record includes the larger test executable and longer one-file rebuild.
`-DLABRADOR_NATIVE_RELEASE_IPO=OFF` retains ordinary compilation when no
separate CMake IPO override is set. Existing cache selections persist. Debug,
browser, other compiler and consumer-parent defaults are unchanged; games
choose their own IPO policy. See [the policy and evidence](docs/performance/native-release-ipo.md).

### 2026-11-17 - Explain missing consumer dependencies at configure

**Configure diagnostics.** Missing selected config packages now name the
consumer's manifest obligation and the engine manifest to compare, retaining
CMake's package-failure reason, considered configurations/versions and
directory hints. If the consumer already
declares the port, the advice points to toolchain, triplet, feature and
installed-package discovery instead of adding a duplicate or replacing a
working baseline. Package declarations are inspected best-effort; no manifest
or dependency installation is changed.

The native DirectXTK/XAudio2 packages remain conditional on their selected
backends. Missing optional material tools name host dependency objects;
built-in-only projects gain no new tool requirement. The minimal template
and starter use `labrador_find_package(doctest)` for the same advice on their
rules-test dependency. A failed package lookup is never retried: a partial
import cannot turn the failed configuration into a success. Existing
`find_package(doctest CONFIG REQUIRED)` calls
remain valid; a copy can opt into the additional diagnostic by replacing that
line after moving its engine pin.

### 2026-11-16 - Refuse non-finite collider data at scene and contact boundaries

**Behaviour change.** `find_contacts` now throws `std::invalid_argument`
for non-finite defining coordinates or extents in any active collider,
including lone objects and objects with non-colliding masks. It clears the
contact list before validating the whole input, so failure emits no partial
contacts. The message names the object's tag, shape kind and field.
`CollisionObject::validate_finite_shape()` exposes the same read-only check.
Finite negative/degenerate geometry and overflow in a finite shape's derived
bounding box retain their existing semantics; low-level `BroadPhase`,
`narrow_phase` and intersection predicates retain their total behaviour.

`Scene::in_bounds` validates even without world bounds. `Scene::end_tick`
expires contacts first, then validates live and pending colliders before
bounds retirement or admission. A failure keeps ownership, pending additions
and removal requests, without setting new deletion flags: repair the object
or call `remove` and retry. Already flagged or explicitly removed objects are
excluded. Invalid pending additions are diagnosed at `end_tick`, rather than
at `add`. `Scene::resolve` uses the checked contact sweep; dispatch also
validates before each pair's remeasurement, and earlier callback effects are
not rolled back if a callback corrupts geometry. Games that intentionally
used NaN/infinity to disable a collider must instead change its collision mask
with finite geometry, or retire/remove it.

### 2026-11-16 - Add explicit native MSVC Release IPO selection

**Build option.** `-DLABRADOR_NATIVE_RELEASE_IPO=ON` enables checked
Release-only interprocedural optimization for targets in Labrador's CMake
directory tree. The default remains off during qualification. The setting
keeps `/fp:precise`, leaves Debug and browser compilation unchanged and does
not set a consumer game's own target properties or global IPO policy.
Configure `OFF` to opt out of this selection; a separately supplied CMake IPO
override remains the caller's responsibility. See
[the policy and consumer recipe](docs/performance/native-release-ipo.md).

### 2026-11-16 - Publish release and development version identity

**Additive API and configure metadata.** `engine/core/version.h` exposes
`Version` and `version()`: numeric parts, an `X.Y.Z` or `X.Y.Z-dev` string,
and a development flag. CMake publishes the same facts through
`LABRADOR_VERSION`, `LABRADOR_VERSION_MAJOR`, `LABRADOR_VERSION_MINOR`,
`LABRADOR_VERSION_PATCH`, `LABRADOR_VERSION_STRING` and
`LABRADOR_VERSION_IS_DEVELOPMENT`, after the engine's `add_subdirectory`.
The numeric value comes only from `vcpkg.json`'s `version-string`.

A clean engine checkout exactly at its matching tag identifies the release.
Between tags, with tracked changes, or without verifiable release metadata,
it identifies development even while the numeric baseline stays unchanged.
Git source archives carry exported exact-tag metadata, and the release
starter ZIP stamps it after verifying its clean exact tag. An unstamped
source copy is development. Archive metadata identifies the packaged release;
it does not detect later manual edits. `LABRADOR_SOURCE_REVISION` remains
independent and is still `unknown` without the engine's own Git metadata.
Reconfigure after changing the pin, tracked source or tags. These facts
promise no compatibility before 1.0; read CHANGES.md when moving a pin.

### 2026-11-16 - Validate authored sprite regions against their atlas

**Source break and content validation.** The public
`read_sprite_sheet(json_path, texture)` becomes
`read_sprite_sheet(json_path, texture, texture_size)`, with positive
`Vector2I` atlas dimensions in texels. A two-argument call cannot validate
sampled regions against the real texture. Pass
`resources.texture_size(texture)` after loading the atlas, or its decoded
`TextureData` width and height for a headless tool. The migration in
`samples/components/animation_preview_content_tests.cpp` shows the latter.
`ResourceLoader` supplies the dimensions automatically for manifest callers.

Named frames and every expanded strip frame now refuse sampled endpoints
outside the atlas, naming the sheet and offending frame or strip. The loader
checks strip bounds before allocating its rectangle cache. Content
that depended on sampler clamping must move or resize its region or provide
the intended atlas. Valid negative widths and heights retain their sampling
order; individual zero-area frames stay valid when their endpoints fit.
Nonempty zero-area strips remain refused, and zero-count strips continue to
ignore unused first-frame geometry. A rejected definition does not publish a
partial sheet or replace an existing valid one. Direct `draw_sprite` sampling
semantics remain unchanged.
Device restoration retains sheet definitions and reloads their texture
storage; a replacement atlas must still contain those retained regions.

### 2026-11-16 - Capture non-fatal engine diagnostics

**New API and behaviour change.** `engine/core/diagnostic.h` supplies one
process-wide `set_diagnostic_callback(callback, context)` and a synchronous
`report_diagnostic(message)`. The callback is `noexcept`, borrows its context
and message, and may be called concurrently on reporting threads. Install or
replace it only while engine and diagnostic calls are stopped; reset it
before destroying its context, after the engine's objects and callbacks stop.
Passing `nullptr` restores standard error.

Engine-owned Direct3D and Vulkan notices now use this route instead of
`OutputDebugString`; their default destination is stderr, with a terminating
newline. Optional-bank fallback notices and a browser owner's final
`on_closed` exception use the same callback. Redirect stderr or install a
callback to retain those messages. Vulkan forwards the validation layer's
message without the former `Vulkan: ` prefix. Direct3D's own debug-layer
queue, fatal exception propagation and browser `Module.onError` are unchanged.

### 2026-11-16 - Construct scripted pad input beside the configured backend

**Additive fixture API.** `ScriptedGamepadSource` supplies copied slot
snapshots, a controlled clock and bounded lifecycle/vibration records to
`GamepadReader(source)`, in the same engine library as the ordinary configured
reader. `ApplicationOptions::scripted_gamepad_source` selects it for the
Application's real input path; its default remains the configured backend.
Scripted readers never poll or vibrate physical pads. The immovable source
is borrowed by one reader and must outlive it, including moves and teardown.

This answers the pad portion of [issue #122](https://github.com/matt439/Labrador/issues/122):
fixtures can remove their link-order replacement of GamepadReader members.
The Registry name-removal rider is declined under its retained-slot contract.
The [testing guide](website/src/content/docs/docs/guides/testing.mdx#script-pad-input)
shows the construction and lifetime. Scripted results do not qualify physical
controller mapping or rumble.

### 2026-11-16 - Expose the platform reduced-motion preference

**New API and sample behaviour.** `engine/app/motion_preference.h` supplies
`prefers_reduced_motion()`, a fresh read of Windows' client-area animation
setting or the browser's media query. An unavailable setting returns false;
the engine changes no effects. LineSweeper now uses the same startup query on
both platforms, so Windows users with client-area animations disabled get its
existing reduced particle counts. The browser keeps its startup-only policy.
Explicit `Motion` selections remain game policy and are retained across pauses
and restarts. Games that offer an effects setting can use the query as their
default and retain the player's explicit choice.

### 2026-11-16 — Reveal application windows after the first completed frame

**Behaviour change.** A normally visible native `Application` stays hidden
through initialization, content loading and its first draw, then shows after
`Renderer::end_frame` succeeds. Requested full screen and launcher-requested
maximized geometry are sized before device creation, with the ordinary restore
placement retained. A startup failure before that frame reveals no window, and the
window class no longer paints a system background brush over rendered content.
`visible=false` remains hidden even when the process launcher requests a visible
window. STARTUPINFO still controls the first show of a normally visible game.
A game needs no native show call; remove any workaround that reveals the window
before the engine's first frame. Browser visibility remains page-owned.

### 2026-11-16 - Let states answer native window-close requests

**New API and template behaviour.** Native X, Alt+F4 and system-menu Close now
ask the top state's `State::on_close_requested()`. Its default `true` keeps
immediate closure for existing games. Return `false` to decline or defer the
request while a game-owned confirmation runs; stack changes are applied after
the handler returns. Later requests ask the current top, and recursive
requests are ignored. `StateContext::notify_close_requested()` lets a root
state forward to a nested stack. `WindowNotify` exposes the same hook for
owners that use the window directly.

`Application::quit()` and `Window::close()` remain final and bypass the hook;
destruction calls no request handler. The minimal template now uses its
existing quit question for native close and ignores further requests while
that question is open. Copy its `HelloState::on_close_requested`,
`ask_to_quit` helper and `ConfirmState` override to adopt that policy. Browser
tab closure/navigation, session shutdown and forced termination cannot be
vetoed through this API.

### 2026-11-16 - Retain short mouse-click edges

**Behaviour change.** A mouse press and release delivered between fixed
updates now makes both `pressed` and `released` true on the next update,
exactly once; `held` and `MouseState::buttons` still report the live state.
The snapshot helpers use `MouseState::pressed_buttons` and
`released_buttons` as well as held-state transitions. Multiple clicks in one
update coalesce without retaining their order or count. Focus loss and capture
cancellation discard pending gesture edges, including when focus returns
before the next update. Keyboard semantics are unchanged. A game that assumes
`pressed` implies `held`, or that the two edges cannot coincide, must handle
the completed click explicitly. The copied `PointerCapture` sample provides
that policy: it presses now and releases next tick at the sampled position,
unless cancelled; existing copies can take its header and source together.

### 2026-11-16 - Report malformed hex colours explicitly

**Additive API.** `colour_from_hex(std::string_view)` returns a colour for
exactly six `RRGGBB` or eight `RRGGBBAA` hex digits, accepting either case,
or no value for malformed input. Prefixes, whitespace and shortened forms
are refused. Six digits are opaque; eight use the final byte as straight
alpha, with `00` transparent and `ff` opaque. The existing `Colour` hex
constructor and `set_from_hex` retain their opaque-black fallback.

### 2026-11-16 - Query loaded texture dimensions through RenderResources

**New API.** `RenderResources::texture_size(TextureHandle)` returns the current
texture's width and height as a `Vector2I` in texels on every render backend.
Unresolved or released handles throw `std::out_of_range`; a handle retained
across a reload reads the replacement texture's dimensions. The first-picture
guide uses this query in place of manually copied dimensions. Existing code
needs no migration.

### 2026-11-16 - Refuse unsupported camera scales when consumed

**Behaviour change.** Camera transforms now throw `std::invalid_argument`
unless the camera scale is finite and greater than zero. This includes
forward rectangle, position and scale transforms, inverse transforms, and
the drawing and scene-culling paths that consume them. Directly assigning
the public `scale` field is checked when the value is used. Previously a
negative scale could silently cull a view or produce mirrored geometry;
zero and non-finite forward transforms could reach draw calculations.
Keep camera zoom finite and positive. Camera mirroring is unsupported;
`SpriteFlip` remains available to flip a sprite's texture.

### 2026-11-16 - Check integer geometry conversions and division

**Behaviour change.** Float constructors of `Vector2I` and `RectangleI` now
throw `std::invalid_argument` for NaN or infinity and `std::out_of_range` when
a truncated coordinate cannot fit in `int`. Valid values still truncate
toward zero. `Vector2I` division now throws `std::invalid_argument` for zero
divisors and `std::overflow_error` for `INT_MIN / -1`; compound division leaves
both components unchanged on failure. These inputs previously invoked undefined
behaviour. Validate untrusted geometry before conversion, or handle these
exceptions at its input boundary. Other integer arithmetic is unchanged.

### 2026-11-16 - Build and use game-authored post-processing materials

**New API and optional build dependencies.** `labrador_add_material(target
name SOURCE path DEPENDS ...)` wraps one HLSL pixel function in the engine's
post frame and generates `materials/name.h`, exposing `labrador::name` as a
`MaterialSource` for the configured backend. `Renderer::add_material` copies
the source and returns a `MaterialHandle` owned for that renderer's lifetime;
`set_post_material(handle)` selects it and
`set_post_values(handle, values)` supplies its eight `float4` parameters.
Selecting built-in effects switches back to the built-in chain. Materials
are recreated after device or context loss and run before overlay views.

GL and WebGL2 materials are compiled through dxc to SPIR-V and translated
with spirv-cross. The opt-in vcpkg `materials` feature supplies both host
tools; starter projects enable neither by default. The standalone desktop GL
and WebGL2 test builds now compile authored fixtures and require these host tools;
configure with `-DVCPKG_MANIFEST_FEATURES=materials` or select installed tools.
Direct3D uses
the existing fxc and Vulkan the existing SPIR-V compiler path. The
[authoring guide](website/src/content/docs/docs/guides/your-shader.mdx) gives
the build and C++ steps. This provides one custom post pass; game render
targets and multi-pass effects retain their separate milestones.

### 2026-11-15 - Await owned asynchronous close before classifying resume cancellation

**Behaviour fix.** Firefox can reject a pending Web Audio resume before its
context reports `closed`. Commit `13ccb040` waits for the engine's own close
Promise before treating the exact known resume-cancellation error as intentional
teardown. If that pending close Promise rejects, an `AggregateError` preserves
both resume and close errors; a context that remains open does not suppress
the resume failure. Other resume errors remain observable. A browser game
moving its engine pin needs no API or template change.

### 2026-11-15 - Own pending Web Audio resume during fast quit

**Behaviour change.** Web Audio coalesces concurrent resume requests and handles
Firefox's specific pending-resume rejection when the device's own teardown
closes its context. Other resume failures remain observable; no running state
is assumed before the browser reports it. No caller API changes.

### 2026-11-14 - Add a built-in CRT post effect on every backend

**New API.** `PostEffect::crt` draws the frame's processed views through a CRT monitor inside one screen rectangle: barrel curvature, scanlines that thin on dark rows, an aperture-grille mask, a vignette and red/blue fringing, each off at zero. `CrtSettings` names the terms; `crt_values(settings, back_buffer_size)` packs and validates them for `Renderer::set_post_values` and throws `std::invalid_argument` for a NaN, a negative value, a 0..1 strength above 1, a screen or back buffer with no area, or, with scanlines on, fewer than `min_pixels_per_scanline` (4) output pixels a line; `crt_values_are_neutral` says whether every term is off, and a backend then draws identity, so a neutral CRT is the direct frame byte for byte; `crt_source_position` maps a point on the curved screen to the flat picture's, for pointer hits. `post_effect_count` is 2. All five backends implement it; OpenGL and WebGL2 carry a hand transliteration of `engine/render/materials/crt.hlsl`. [docs/effects.md](docs/effects.md) section 7 is the design.

### 2026-11-14 - Port the post stage to Direct3D 12, OpenGL and Vulkan

**Behaviour change.** Direct3D 12, OpenGL and Vulkan implement the post stage and no longer refuse a non-empty chain: with the identity chain set, the processed views draw into an engine-owned scene target the size and format of the back buffer (on Vulkan, of the output image present copies), rebuilt on resize and on device or context loss, and `submit()` draws it through the material before any overlay view, also with no views. Every backend now behaves as Direct3D 11 does, and with no chain nothing changes.

### 2026-11-14 - Add a post stage: an identity chain and an overlay boundary

**New API.** `Renderer::set_post_effects(std::span<const PostEffect>)` sets, outside a frame, the materials `submit()` draws the frame's processed views through before any overlay view; `Renderer::begin_overlay()` declares, inside a frame, the first view drawn over that output unprocessed; `Renderer::set_post_values(PostEffect, const PostValues&)` sets an effect's values. `engine/render/post_effect.h` declares `PostEffect`, whose one value is `identity`, and `PostValues`. A chain is at most one effect. Direct3D 11 and null implement it; Direct3D 12, OpenGL and Vulkan refuse a non-empty chain with `std::logic_error` until they do, and all five implement `begin_overlay`, which with no chain only declares a view. `begin_overlay` needs one view of capacity beyond the frame's own. With no chain, nothing a game draws changes. [docs/effects.md](docs/effects.md) is the design.

### 2026-11-13 - Classify an unflagged Basic Render Driver as a software device

**Behaviour change.** The Direct3D 11 and 12 backends' `Renderer::device_info().kind` is `RenderDeviceKind::software` for an adapter DXGI does not flag as software when its vendor and device numbers (`0x1414`, `0x8c`) or its name identify the Microsoft Basic Render Driver; it was `hardware` there. Adapter selection is unchanged, so a release build still starts on such an adapter and now reports it as `software`. ([#125](https://github.com/matt439/Labrador/issues/125))

### 2026-11-13 - Count allocations across warmed frames outside the backends (REV#126)

**Behaviour change.** `ThreadPool` keeps the slot and Win32 work object it builds for each submission and reuses them after `wait_for_tasks_to_complete`. Once a pool has held as many tasks between two waits as it is given now, `add_task` allocates nothing for a callable that `std::function` stores in place, and a warmed fanned-out `Scene::draw` makes no heap allocation. A task's callable, and its captures, are now destroyed by the wait that follows its submission, on the waiting thread. They used to be destroyed on the worker right after the task ran. The pool's work objects stay open until the pool is destroyed.

### 2026-11-13 - Size the web drawing buffer to the snapped device-pixel box (REV#97)

**Behaviour change.** In the browser, the drawing buffer is the canvas's `device-pixel-content-box` where the browser reports one within a pixel of the CSS size times `devicePixelRatio`. This keeps a canvas at a fractional device-pixel position from being resampled and blurred. `on_window_size_changed` can therefore report one pixel more or less than before. A browser that reports no such box keeps the rounded product.

### 2026-11-13 - Refuse a 32-bit Windows compiler at configure and add an LNK4272 entry

**Behaviour change.** Configure now stops on a Windows build with a 32-bit compiler, such as one from the plain Developer Command Prompt, with `Labrador needs the 64-bit compiler, and this build folder has a 32-bit one`, naming the x64 Native Tools Command Prompt and the build folder to delete. Before this, a game configured and built as 32-bit without any message, and its next build from the x64 prompt failed to link with `LNK4272`. The check is in Labrador's top-level `CMakeLists.txt`, so a project that adds Labrador gets it with no change of its own. Browser builds are unaffected. (REV#106)

### 2026-11-13 - Refuse a NaN audio level above the seam (REV#125)

**Behaviour change.** `SoundBank::play_wave`, `play_effect`, `set_effect_volume`, `set_effect_pitch`, `set_effect_pan` and `AudioResources::set_group_volume` now throw `std::invalid_argument` naming the call and the level for a NaN volume, pitch or pan, before the handle is checked. Before, `clamp` passed NaN through to the device, where Web Audio threw a `TypeError` inside the frame and XAudio2 received it as a level. An infinity still folds into range. (REV#125)

### 2026-11-13 - Refuse non-finite input and a zero or non-finite scale in Camera

**Behaviour change.** `Camera::frame` now throws `std::invalid_argument` for a NaN or infinite world-rectangle position or extent, a NaN or infinite viewport extent, and world/viewport sizes so far apart that the scale would underflow to zero or overflow to infinity. Before this, those inputs returned a NaN camera or one with a zero or infinite scale. `Camera::visible_rectangle` and `Camera::world_position` now refuse a NaN or infinite scale as well as a zero one. A negative scale is still accepted unchanged.

### 2026-11-13 - Refuse an invalid circle in every circle predicate

**Behaviour change.** `circles_intersect`, `circle_triangle_intersect`, `circle_quad_intersect`, `circle_segment_intersect`, `circle_point_intersect`, `test_circle_circle` and `test_circle_triangle` now return false for a circle with a negative radius or a nonfinite centre or radius, as `test_circle_AABB` already did. Before, they squared the radius, so a radius of -3 acted as 3. A rejected circle leaves the point out-parameter unchanged. The new `Circle::is_valid()` states the rule: the centre and radius are finite and the radius is not negative. A zero radius is a point and is valid.

### 2026-11-10 - Sleep between steps and draw nothing while minimised

**Behaviour change.** On Windows, a minimised window no longer draws, and its loop sleeps between fixed steps. Before this change the loop ticked as fast as it could while minimised and rendered every tick into a window with no area. Now `update` still runs at `ApplicationOptions::target_fps`, as `engine/core/state.h` says it does for a state that was not told of the background, but no state's `draw` is called, no frame is presented and `Application::frame_timings().frame` does not advance until the window is restored. The sleep ends when the system's timer says, so a wake can be late and the steps then owed run together in one tick, as they do after any slow frame; the count of updates is kept. A game that advances something from `draw`, or waits in `update` for `frame_timings().frame` to move, sees it stand still while minimised and should move that work into `update` or pause in `on_deactivated`. A window created hidden with `ApplicationOptions::visible = false` is not minimised and draws as before. `WindowNotify` gains `tick_minimized()`, with a default that calls `tick()` and asks for no wait, so a type that implements `WindowNotify` compiles and behaves as it did. The browser build is unchanged.

### 2026-11-10 - Throw from load_manifest and run before initialize (REV#16)

**Behaviour change.** Before `initialize()`, `Application::load_manifest` throws `std::logic_error` reading `Application::load_manifest was called before Application::initialize().` and `Application::run` throws `std::logic_error` reading `Application::run was called before Application::initialize().` Before, each dereferenced a null member and ended in an access violation with no message. `run()` now throws before it enters the first state, so that state's `init()` is not called. A game that calls `initialize()`, then `load_manifest(...)`, then `run(...)` sees no change. A game that meets either message has lost or reordered its `app.initialize();` line.

### 2026-11-05 - Name formats, not file counts, in texture refusals

**Behaviour change: two texture refusal messages.** Under OpenGL, a texture in a format the backend cannot upload (b4g4r4a4_unorm in practice) is still refused by `add_texture_asset` (and so `load_texture_asset`) with a `std::runtime_error`. The message now names the format as well as the texture, as the Direct3D and Vulkan refusals already did: `Texture '<name>' is b4g4r4a4_unorm, a pixel format this backend cannot upload (texture_format.h). ...`, where it read `Texture '<name>' is in a pixel format this backend cannot upload ...`. Under Vulkan, a block-compressed texture on a device without `textureCompressionBC` is still refused at the same point, and its message no longer counts how many of the engine's `.dds` files are block compressed. The exception types, when they are thrown and the texture name in each message are unchanged. A game that matched the old wording should match the texture name or the format name instead.

### 2026-11-05 - Refuse a ScreenResolution outside the four presets

**Behaviour change.** `ResolutionManager::set_resolution(ScreenResolution)` and `ResolutionManager::convert_resolution_to_string` now throw `std::invalid_argument` for a value that is not one of the four presets. Only a cast can produce such a value. Before this change, `set_resolution` stored it with a size of -1 by -1, which reached `ViewportManager` and everything that divides by the size, and `convert_resolution_to_string` named it "-1x-1". `set_resolution` now throws before it changes either the label or the size. A game that casts an integer to `ScreenResolution` should keep the integer between 0 and `ScreenResolution::max`, which is the range ColourWars' option cycling already uses.

### 2026-11-05 - Share the render seam's checks and say each backend fact once (hygiene H15)

**Behaviour change: the Renderer::view out-of-range message.** On every backend, `Renderer::view(index)` with an index outside the frame's views still throws `std::out_of_range`. The message now reads `Renderer::view(<index>) - this frame has <count> views.`; the old trailing sentence `Asking for one nobody set up used to answer with a fullscreen pane and draw a whole extra pass.` is gone. Under Vulkan, a texture refused for a `TextureFormat` value outside the enum, which only a cast produces, now names it `TextureFormat <n>` instead of `r8g8b8a8_unorm`, as Direct3D already did. The exception types and every other result are unchanged. A game that matched the old text should match the `Renderer::view(` prefix, or check the index against the view count before asking.

### 2026-11-05 - Rename Shape::AABB_intersects to bounding_boxes_intersect

**Source break: `Shape::AABB_intersects` is now `Shape::bounding_boxes_intersect(const Shape&)`, and the pointer overload is removed.** To migrate, replace `a.AABB_intersects(b)` with `a.bounding_boxes_intersect(b)`, and replace `a->AABB_intersects(b_pointer)` with `a->bounding_boxes_intersect(*b_pointer)`. The answer is unchanged. No sample called it, and the engine's one caller, the contact pass, is updated.

### 2026-11-05 - Test a point against a Quad as one convex polygon, and pre-check by boxes

**Added: `Quad::points()`, returning the four points as `const std::array<Point2F, 4>&`, the same type `RectangleRotated::points()` returns.** `quad_point_intersect` now tests the quad as one convex polygon with `point_in_convex_polygon`, with the boundary counted as inside, as the other quad and rotated-rectangle routines already did. Before, it tested the two triangles either side of a diagonal. The outer edges are evaluated exactly as before. The only possible difference is a rounding-level change for points within floating-point error of the internal diagonal, which the old split could misplace. `rectangles_rotated_intersect` and `triangle_rectangle_rotated_intersect` now pre-check with a bounding-box test where they ran a full shape-against-box intersection. Their answers are unchanged.

### 2026-11-05 - Move Partitioner from collision to core, beside ThreadPool

**Source break: `Partitioner` moved from `engine/collision/partitioner.h` to `engine/core/partitioner.h`.** The class is unchanged. It splits work for the thread pool and is not part of collision, so it now sits beside `ThreadPool`, and its reference page moved from the collision module to core. Change `#include "engine/collision/partitioner.h"` to `#include "engine/core/partitioner.h"`. Code that reaches it only through `application.h` or `app.partitioner()` needs no change, and no sample includes the header directly. ColourWars includes the old path in five files, among them `game/objects/level_builder.h`, `scripts/acceptance/debug_console/cpu_level.h` and `scripts/acceptance/paint/jump_through_checks.h`; each changes its include when it takes this pin.

### 2026-11-05 - Say what Partitioner is for, and spell out its counts

**Changed: `Partitioner::partition`'s parameters are `element_count` and `partition_count`.** They were `num_elements` and `num_partitions`. Callers are unaffected because only parameter names changed. The three `std::invalid_argument` messages that name the parameters now use the new names, for example `Partitioner::partition: partition_count must be at least 1.` The class also has a comment saying what it is for.

### 2026-11-05 - Name the gamepad button bit once, beside GamepadState

**Added: `gamepad_button_bit(GamepadButton)` in `engine/input/gamepad.h`.** A `constexpr` function that returns the bit a button occupies in `GamepadState::buttons`. Both pad backends and `GamepadState::is_down` now use it, and a game that builds a `GamepadState` for its own edge tests can call it instead of writing the shift itself. No existing behaviour changes.

### 2026-11-05 - Include only what three public headers use

**Changed: `engine/assets/resource_loader.h` forward-declares the four services it borrows.** It names `AudioDevice`, `AudioResources`, `RenderResources` and `Renderer` only as pointers, so it now declares them instead of including `audio_device.h`, `audio_resources.h`, `render_resources.h` and `renderer.h`. A file that includes only `resource_loader.h` and uses those types, or the registry, font, sprite sheet, sound bank and sound group declarations they brought with them, now includes the header it uses. `application.h` still includes all four, so a game that includes `application.h` sees no difference. `application.h` no longer includes `<vector>` and `widget.h` no longer includes `camera.h`; both still arrive through other headers, and `widget.h` now includes `<utility>` for the `std::pair` it uses.

### 2026-11-05 - Answer the H3 review: name the texture in Direct3D format refusals

**Behaviour change, Direct3D only.** On Direct3D 12, a GPU wait that fails while the device is still there now throws `labrador::com_exception` with the HRESULT of the call that failed (the fence signal, `SetEventOnCompletion` or the wait itself), for example `The wait for the GPU to finish failed (HRESULT 8007000E).`. Before, it always reported `E_FAIL` (`80004005`). This applies to texture loading, `Renderer::read_back_buffer`, device resource creation and the wait before a swap-chain resize. A removed device is still reported by its removal reason. Separately, on Direct3D 11 and 12, `add_texture_asset` given a `TextureData` whose `format` is a value outside `TextureFormat` (only a cast can produce one) now throws `std::runtime_error` reading `Texture '<name>' is in a format this backend has no Direct3D 11 format for (TextureFormat <n>).` (or `Direct3D 12`), as the other backends do. Before, it threw `std::invalid_argument` without the texture's name. A game that matched `80004005` should match the real code instead, and one that caught `std::invalid_argument` there should catch `std::runtime_error`.

### 2026-11-05 - Return UiContainer::children by const reference and test the UI setters

**Retyped public name.** `UiContainer::children()` was a non-const member returning a copy of the list; it is now `const std::vector<std::pair<std::string, UiObject*>>& children() const`. A range-for or an `auto` copy compiles unchanged and a const container can now be read. Code binding the result to a non-const `std::vector<...>&`, or modifying the returned list, must take a copy first (`std::vector<std::pair<std::string, UiObject*>> list = row.children();`). The reference is invalidated by `add_child` and `remove_child`. No sample used it.

### 2026-11-05 - Remove unused render API and test what stays

**Source break.** Render members that nothing called outside tests are removed: the two static `Camera::calculate_view_rectangle(world, camera)` and `(world, camera, view)` overloads (write `camera.calculate_view_rectangle(world)`; the member in-place form stays); `ResolutionManager::set_resolution(const std::string&)`, which turned any unknown name into 720p (use the `ScreenResolution` overload); `Colour::brighten` (add to `r`, `g` and `b` yourself, or `+=` a colour); the `SpriteFrame(const Vector2F& position, const Vector2F& size, origin)` constructor (use `SpriteFrame(RectangleI(...), origin)`); `sprite_quad_bounds` (use `sprite_world_bounds`, which at zero units per pixel is the box around the untruncated quad); and the protected `SpriteSheetObject::set_sprite_sheet(const std::string&)` (pass `render_resources()->resolve_sprite_sheet(name)` to the handle form). `Colour::clamp_colours` is now private; every public constructor and operator already clamps. No sample used any of them, so there is no sample migration diff.

### 2026-11-05 - Remove unused math API and test the clamp and lerp contracts

**Source break.** Public math members that nothing called or tested are removed, with no replacement: `sq_dist_point_AABB` (ericson_math.h), `Vector2F::clamp` and `Vector2F::clamped`, the static `Vector2F::angle(const Vector2F&)` (use the member `v.angle()`), `Vector2F::to_unit_vector` and `Vector2F::unit_vector` (use `normalized()`/`normalize()`, which return zero for a zero vector instead of inventing (1, 0)), the `Vector2F::lerp(a, b, const Vector2F& t)` overload (the float-t `Vector2F::lerp` stays), and both `RectangleF::set_position_from_top_right` overloads (set `rectangle.x = right - rectangle.width; rectangle.y = top;`). `Quad::triangle_0`/`triangle_1` are now private (use `triangles()[0]`/`[1]`) and `Triangle::calculate_gradient` is protected. No sample used any of them, so there is no sample migration diff.

### 2026-11-05 - Refuse a pad backend at configure where its API does not exist

**Changed: configure refuses a pad backend on the wrong platform.** Setting `LABRADOR_INPUT_BACKEND=xinput` in a browser (Emscripten) build, or `LABRADOR_INPUT_BACKEND=web` in a native build, now stops configure with a message naming the variable and the value it must have. The render and audio backends were already refused this way. Before, the first error came later and named something else: an unnamed `find_package(directxtk)` failure, or a missing Emscripten header at compile time. The defaults are unchanged, so a project that never sets the variable sees no difference.

### 2026-11-05 - Release GL bootstrap, shader and program objects on every failure

**Behaviour change: one OpenGL start-up message.** When `SetPixelFormat` refuses the pixel format chosen for the window, the OpenGL renderer now throws `SetPixelFormat refused the OpenGL pixel format chosen for this window, with Windows error <n>. ...` instead of repeating the message for a window with no suitable format. Nothing else a game sees changes.

### 2026-11-05 - Name the failed operation at every Direct3D 12 ThrowIfFailed

**Behaviour change: Direct3D 12 failure messages.** Every Direct3D 12 failure the engine reports through `com_exception` now names the operation before the code, such as `The swap chain could not be resized (HRESULT 887A0001).`, where it read `Failure with HRESULT of 887A0001`. The exception type and the HRESULT are unchanged. A game that matched the old text should match the HRESULT digits instead.

### 2026-11-05 - Name the texture, format and operation in Direct3D 11 failures

**Behaviour change: Direct3D 11 failure messages.** When a Direct3D 11 device refuses a texture, for example an optional b4g4r4a4_unorm, `add_texture_asset` (and so `load_texture_asset`) now throws `std::runtime_error` reading `Texture '<name>' is <format> at <w>x<h>, and this device would not create its texture (HRESULT 80070057).` instead of `Failure with HRESULT of 80070057`, as the other backends already did. Every other engine-written Direct3D 11 failure now starts with the operation that failed, such as `The sprite index buffer could not be created (HRESULT 887A0005).`; the type is still `labrador::com_exception`, a `std::runtime_error`. Device creation failures from the upstream device_resources.cpp keep the old wording. A game that matched the old text should match the HRESULT digits instead.

### 2026-11-05 - Drop const from ResourceLoader's reload and load helpers

**Source break.** `ResourceLoader::reload_device_resources()` is no longer
`const`, since it rebuilds every device resource the manifest named: call it
on a non-const loader. No sample needed the change.

### 2026-11-05 - Refuse an unset viewport index, clamp NaN colour channels, skip trig unrotated

**Behaviour change.** `ViewportManager::player_viewport` throws
`std::out_of_range` for an index outside the current layout's viewports (one
for one player, two for two, four for three and four) instead of returning a
fullscreen viewport. Check the index against the layout before asking. A
colour channel that computes to NaN, such as dividing by a colour with a zero
channel, now clamps to 0.

### 2026-11-05 - State the UI module's loud failures at their declarations

**Behaviour change and source break.** `UiContainer::add_child(nullptr)`
throws `std::invalid_argument` instead of dereferencing null.
`FocusGroup::set_focused` checks the slot before the widget, so an
out-of-range slot throws `std::out_of_range` even for a widget the group does
not hold; it returned false. `FocusGroup::refresh_style()` is no longer
`const`, since it writes every held widget's colour: call it on a non-const
group. No sample needed the change.

### 2026-11-05 - Partition into a caller-owned vector so a split-screen frame allocates nothing

**Source break and contract change.** `Partitioner::partition` fills a
caller-owned vector instead of returning one: `ranges =
partitioner.partition(n, k);` becomes `partitioner.partition(n, k, ranges);`.
The vector is cleared first and its capacity reused; a rejected argument
leaves it unchanged. No sample calls it. `Scene::draw` keeps its ranges in a
buffer reused across frames and must not be entered by two threads at once on
the same scene, which its setting of the renderer's view count already
required.

### 2026-11-05 - Give the broad-phase grid defined answers for nonfinite and huge boxes

**Behaviour change.** `BroadPhase` gives defined results for bounding boxes
with NaN, infinite, inside-out or very large fields, matching the all-pairs
sweep: a NaN box forms no pair, an infinite or inside-out box is tested
against every object, and cell coordinates clamp to the 32-bit range. These
inputs were undefined behaviour. Finite, ordinary boxes form the same pairs
as before.

### 2026-11-05 - Bound what a hand-edited JSON file can ask of the loaders

**Behaviour change.** Hand-edited JSON is bounded:

- The asset manifest, sprite-sheet and sound-bank loaders refuse a repeated
  key in any fixed-schema object with `std::runtime_error` naming the file, the object
  and the key. The first value used to win.
- `JsonValue::number` throws `std::runtime_error` for a number outside
  `float`'s range instead of returning infinity.
- `read_sprite_sheet` refuses an animation strip whose `frame_count` exceeds
  `max_texture_dimension`, or is positive with a first frame of zero width or
  height. Such a count could ask for gigabytes.
- Deeply nested JSON is refused with the parse error instead of overflowing
  the stack.

### 2026-11-05 - Refuse an oversized PNG header before decoding, and test the binary readers' refusals

**Behaviour change.** `decode_png` and `read_png_file` refuse a PNG wider or
taller than `max_texture_dimension` (16384, declared in
`engine/render/texture_data.h`), or with a zero side, with
`std::runtime_error` naming the file, before decoding. Such a file used to
decode into a texture no device could take, or fail with `std::bad_alloc`.

### 2026-11-05 - Check ThreadPool's counts and read_file_bytes' failures by name

**Behaviour change and source break.** `read_file_bytes` throws
`std::runtime_error`, not `std::out_of_range`, for a path that exists but
cannot be read: a directory, a locked or unreadable file, or one too large to
address. `std::out_of_range` now means only that nothing is there.
`ThreadPool` throws `std::invalid_argument` unless `1 <= min_num_threads <=
max_num_threads`, and `std::runtime_error` if Windows cannot create the
minimum.

`ByteReader` no longer accepts a temporary buffer, which it would have read
after the buffer was destroyed. `ByteReader reader(read_file_bytes(path),
path);` becomes `const std::vector<unsigned char> bytes =
read_file_bytes(path); ByteReader reader(bytes, path);`. No sample needed the
change.

### 2026-11-05 - Keep handler exceptions inside the Win32 window, and make a closed window inert

**Behaviour change.** An exception thrown by a `WindowNotify` handler on
Windows closes the window and comes out of `pump_until_quit`, or out of the
`Window` constructor, instead of unwinding through user32, including one
thrown from a message sent during construction, `resize_client` or a window
drag. A constructor that throws leaves no window and no registered class.
Once a window has closed, every `Window` call does nothing on both platforms;
on Windows `resize_client`, the full-screen calls and the cursor calls acted
on a destroyed window before.

### 2026-11-05 - Close Application's COM apartment last, and answer calls before initialize

**Behaviour change.** Before `initialize()`, `Application::window()` answers
null and `quit()` does nothing; `set_resolution` and `set_fullscreen` record
the request in the options, and the window opens with it. Each of these
dereferenced a null window before. COM on Windows is now uninitialised after
the audio device, renderer and window are destroyed, not before.

### 2026-11-05 - Make a suspended XInput reader answer every slot disconnected

**Behaviour change.** A suspended `GamepadReader` answers every slot
disconnected on Windows, as it already did in a browser. XInput kept
reporting connected pads with live buttons while the game was in the
background. A game that read pads while suspended now sees none.

### 2026-11-05 - Make the three audio backends agree on one-shots, bad indices and bank opens

**Behaviour change.** The three audio backends now agree:

- A one-shot (`SoundBank::play_wave`) asked for while the game is suspended
  is dropped on every backend; XAudio2 queued it on the stopped engine. The
  null backend does not record it.
- XAudio2 `play_wave` and `create_voice` with a wave index the bank does not
  hold, such as a `WaveHandle` resolved from another bank, throw
  `std::out_of_range` as null and Web Audio do, instead of playing nothing.
- XAudio2 refuses a streaming wave bank (xwbtool `-s`) at load with
  `std::runtime_error` naming the file, instead of failing during play.
  Re-pack it in-memory. Web Audio still plays one.
- Opening a wave bank lets `std::bad_alloc` propagate instead of turning it
  into the error that substitutes a silent optional bank. XAudio2's `Failed to
  open wave bank` message now ends with the reader's own words.
- Null `play_voice` follows DirectXTK's Play: a paused voice resumes keeping
  its loop flag, a playing voice is unchanged, and only a stopped voice takes
  the requested loop, so `is_effect_looping` matches the other backends.

### 2026-11-05 - Refuse unknown keys in a sound bank definition

**Behaviour change.** A sound bank definition (`.json`) refuses a key other
than `waves`, `create_effect_instance_for_each_wave` and
`sound_effect_instances`, and an effect instance refuses a key other than
`name` and `wave`, with `std::runtime_error` naming the file, the object and
the key, as manifests and sprite sheets already did. A misspelled field used
to be ignored. Remove or correct the field.

### 2026-11-04 - Load textures from PNG files

**Addition, and a dependency every game now names.** A `texture` or
`sprite_sheet` asset is read from `name.png` when there is no `name.dds`, so a
picture from a paint program draws with no converter. Any PNG colour type
comes out as 8-bit RGBA with each colour channel premultiplied by its alpha,
rounded to nearest; gamma and colour-profile chunks are not applied. A name
with both files is refused with `std::runtime_error` naming both, and a name
with neither is `std::out_of_range` reading `No file at <name>.dds or
<name>.png.`, which named only the `.dds` before. `engine/render/png_file.h`
declares `read_png_file` and `decode_png`.

The engine now links `lodepng` on every platform, so a game's own `vcpkg.json`
must name it: configure fails at `find_package(lodepng)` without it. Add
`"lodepng"` to its `dependencies`, as the minimal template's change list
says. Its zlib licence asks nothing of a release, so no notice file is added.

### 2026-11-04 - Open and resize the window at any client size

**Addition.** `ApplicationOptions::client_size`, a `std::optional<Vector2I>`,
opens the window at any client size, and `Application::set_resolution(const
Vector2I&)` resizes it to one, beside the four 16:9 presets, which were all a
game could ask for. Either is refused with `std::invalid_argument` when an
extent is below `min_window_width` or `min_window_height`; `validate()` names
the field, and a refused `set_resolution` changes nothing. A size past the
monitor's comes back clamped and the layout follows it. Leaving full screen
returns to the size last asked for, and `set_resolution(ScreenResolution)`
clears it. `ResolutionManager::resolution()` keeps the preset last asked for
unless the size is one of the four. Default construction and named assignments
that set neither retain the existing behaviour.

**Source break for positional construction.** `client_size` was inserted
immediately after `resolution`. A positional `ApplicationOptions{...}` whose
fourth argument supplied `fullscreen` no longer names that member and cannot
convert its `bool` to `std::optional<Vector2I>`. Replace positional construction
with default construction and named assignments, as
[the minimal sample's migration diff](samples/minimal/README.md#constructing-application-options)
shows. Existing member names remain available; the engine does not reinterpret
the old positional spelling.

### 2026-11-04 - Let a client turn vsync off with Renderer::set_vsync

**Source break for positional construction.** Commit `843ba27` adds
`ApplicationOptions::vsync` between `target_fps` and `min_threads`. A positional
aggregate initializer that continued with thread settings can now fail a
narrowing check or initialize different members: an old min/max pair `1, 4`
can become `vsync=true, min_threads=4` with the default `max_threads`.
Default construction and named assignments retain the existing default vsync.
Replace positional `ApplicationOptions{...}` construction with the named-field
pattern in [the minimal sample's migration diff](samples/minimal/README.md#constructing-application-options).
`Renderer::set_vsync(bool)` and `vsync()` provide the new requested setting;
browser presentation remains browser-owned.

### 2026-11-04 - Collide circles in the narrow phase

**Behaviour change.** `narrow_phase` measured only the convex polygons and
threw `std::invalid_argument` for a `Circle`, so a `CollisionObject` whose
`shape()` was a circle compiled and then threw from `Scene::resolve` or
`find_contacts` at the first pair whose bounds overlapped. It now measures a
circle against a circle and against each polygon type, under the same
`Manifold` contract: a unit normal from the first shape towards the second, a
positive penetration, touching is no contact, and a nonfinite centre or
radius, or a radius that is not greater than zero, reports no contact. A game
that kept circles out of collision to avoid the throw can now give an object
a `Circle` shape; one that caught the exception sees contacts instead. A
shape whose `shape_type()` is `none` still throws.

## v0.3.0 (2026-11-03)

Of the commits in

```
git log --format=%h v0.2.0..v0.3.0 -- 'engine/*.h' 'engine/*.cpp' engine/CMakeLists.txt cmake/settings.cmake vcpkg.json
```

every one that has no entry below says `not consumer-visible` in its message
except `b7ad202`, which splits the Win32 window procedure into one handler per
message group and keeps each message's handling and result.

### 2026-10-29 - Keep a Win32 window shown through full screen

**Behaviour change, Windows only.** `Window::enter_fullscreen` and
`leave_fullscreen` replaced the window style without `WS_VISIBLE`, so a
shown window counted as hidden afterwards. Leaving full screen then skipped
its show: the window stayed on screen at the monitor's corner with a white
client, and GL drew white in full screen. Both calls now keep the window's
visibility, so `Application::set_fullscreen(false)` returns a framed window
at the requested client size that draws. Hidden windows still stay hidden.
No migration is needed.

### 2026-10-29 - Release a browser game's services after it quits

**Behaviour change, browser builds only.** After `Application::quit()`, or an
exception the web window catches from a frame or input handler and reports
through `Module.onError`, the web window calls the new
`WindowNotify::on_closed()` on a later browser task. `Application` then
destroys its states and every service except the closed window, in the order
its destructor uses. Previously a finished browser game kept its states, its
Web Audio listeners and `AudioContext`, its WebGL context and its whole module
heap for the life of the page. A page that offered another game leaked one
instance per game. The page's `onQuit` and `onError` are still called
synchronously, before the release. State destructors now run in the browser
after a quit, as they do on Windows. A game whose state destructor assumed it
never runs there should check that it only releases what it owns. Nothing may
call into the `Application` or its services after `onQuit`. A Win32 window
never calls the hook, and a `WindowNotify` that does not override it is
unaffected.

### 2026-10-29 - Refuse non-finite sprite-font file metrics

**Behaviour change.** `read_sprite_font_file` requires stored glyph
`x_offset`, `y_offset`, `x_advance` and `line_spacing` to be finite. It now
rejects NaN and either infinity with `std::runtime_error` naming the file
and field, plus the glyph index for glyph metrics. Previously these bits
were accepted and could reach layout. Replace non-finite values in affected
content with the intended finite metrics; every finite value, including
negative values and signed zero, retains its bits. Programmatically
constructed fonts and the generic byte reader retain their existing behavior.

### 2026-10-29 - Compute animation-strip origins before narrowing

**Behaviour change.** `AnimationStrip` computes the complete horizontal
frame origin in wide arithmetic, preserving representable results even
when an intermediate index-times-width product exceeds int. A cached x
outside int range throws `std::out_of_range` during construction; authored
sheet loading reports that failure with its file and strip context.
Previously the multiplication or addition could overflow before caching.
Ordinary strips, timing, zero-count behavior and representable signed
geometry are unchanged; no content migration is required.

### 2026-10-29 - Refuse unrepresentable sprite-font glyph extents

**Behaviour change.** `read_sprite_font_file` rejects glyph rectangle edge
differences outside the engine's int range with a file-named error before
signed arithmetic can overflow. Previously opposite signed endpoints could
overflow while converting the file's edges into a position and size.
Representable geometry and valid fonts are unchanged; no content migration
is required.

### 2026-10-29 - Select UTF-8 source and narrow literals under MSVC

**Compile-option change.** `labrador_settings` now passes `/utf-8` to MSVC.
Source files and ordinary narrow literals use UTF-8 instead of the machine's
ambient code page. Save game source as UTF-8; convert files saved in another
encoding before rebuilding, and review boundaries that expected legacy
narrow-literal bytes. ASCII source needs no conversion. The minimal template's
change list records this for copied projects. Font coverage and the existing
text-language limits are unchanged.

### 2026-10-29 - Preserve an effect's group after failed assignment

**Behaviour change.** If `SoundBank::set_effect_group` cannot store an effect's
first notification membership, its previous group remains unchanged and the
call can be retried. Previously playback could use the failed assignment
while later group-volume updates missed the effect. Successful assignment,
reassignment and notification order are preserved. Valid caller code needs
no migration.

### 2026-10-29 - Keep failed first sound-bank registration retryable

**Behaviour change.** If registering a new bank name through
`AudioResources::add_sound_bank` throws, the name remains absent and can be
retried. Previously a failure storing its notification name could leave the
bank readable while later group-volume changes skipped it. Existing banks
and successful first-add order are preserved, as are replacement and null
emptying through stable handles. Valid caller code needs no migration.

### 2026-10-29 - Keep large-period step fractions below one after rounding

**Behaviour change.** `step_position` now answers the nearest float below one
when a valid large-period ratio rounds to one. Its stated fraction range is
preserved across valid uint64 tick periods, including values above double's
exact-integer range. Ordinary Application periods, ratios already below one,
invalid-input zeros and step counts are unchanged. No caller migration or
timer/FPS policy change is required.

### 2026-10-29 - Name negative authored animation counts before sizing a strip

**Behaviour change.** `read_sprite_sheet` rejects a negative animation-strip
`frame_count` before construction with `std::runtime_error` naming the source,
indexed strip, name and field value. Previously the signed value became an
oversized container-capacity request whose error lacked that content context.
Use zero for an empty strip or a positive authored count. Nonnegative strips
keep their rectangles, timing and looping; the direct `AnimationStrip` API is
unchanged. Valid content and caller code need no migration.

### 2026-10-29 - Reject raw NUL bytes throughout JSON input

**Behaviour change.** `read_json_file` and `parse_json` reject a literal NUL byte
anywhere in the input with `std::runtime_error` naming the caller, source and
byte offset. Previously, a valid JSON root followed by NUL could load while
ignoring that byte and the remaining input. Valid JSON needs no migration:
escaped `\u0000` inside strings and member names is still decoded, trailing
whitespace is still accepted, and `parse_json` reads only the supplied view.
Remove raw zero bytes from malformed content, or encode intended string NULs
with the JSON `\u0000` escape.

### 2026-10-29 - Keep sound-group insertion retryable after allocation failure

**Behaviour change.** If storing a newly added sound group's volume throws,
`AudioResources::add_sound_group` now removes that group's just-inserted name.
Previously the name could remain mapped to a slot that did not exist, reject
a retry as a duplicate and later alias another group's volume. Failed additions
now leave the name absent and retryable, with existing groups and volumes
unchanged. Successful additions and mixing behavior are unchanged. No caller
migration is needed.

### 2026-10-29 - Reject unknown manifest and sprite-sheet keys

**Behaviour change.** The manifest and sprite-sheet loaders previously ignored
extra object members, including misspelt optional fields such as `optionl` and
`orgin`. They now reject unsupported keys at their fixed document, group,
frame, geometry, origin, animation-strip and first-frame objects, naming the
file, object path/index and complete unexpected key. Correct the spelling or
remove the unsupported field when moving a pin; the checked-in minimal
manifest already uses the supported schema. Game-registered kinds and resource
names remain unrestricted values. The generic JSON reader still permits
game-owned dictionaries/metadata; `JsonValue::keys()` adds copied member-name
enumeration without changing its parse or duplicate-member behavior.

### 2026-10-28 - Publish D3D12 replacement textures before their descriptors

**Behaviour change, Direct3D 12 only.** Reloading a texture now completes
wrapper allocation and registry publication before writing its reused
shader-visible descriptor. If that preparation throws, an existing texture
keeps its object and descriptor together. Upload waits and slot reuse are
unchanged, and no caller migration is needed. This adds no general rollback
guarantee for allocating a new name. A refused wrapper allocation is
regression-tested on a real D3D12 device.

### 2026-10-28 - Preserve Vulkan temporary ownership during failures

**Behaviour change, Vulkan only.** A failed texture-wrapper allocation now
releases the prepared image, memory and view. Pixel-shader creation failure
releases the already-created vertex module. Back-buffer read-back retains the
device that allocated its temporary buffer, so recovery and recovery exceptions
clean up through that original device; a lost frame still throws instead of
returning pixels. No caller migration is needed. Each failure path is
regression-tested on a real Vulkan device.

Controller vibration (`Gamepads::vibrate` and `stop_vibration`, with
`Vibration`, `VibrationResult` and `check_vibration` in `gamepad.h`) adds names
only, so it is a note rather than an entry. A request is bounded to
`max_vibration_seconds`, is stopped by the engine when its time passes, its pad
leaves or the reader is suspended or destroyed, and is never replayed on
resume. `submitted` means the pad API took the request, not that a motor
turned: no physical output has been checked on either backend.

### 2026-10-27 - Name Direct3D adapters with a portable narrow()

**Behaviour change, Direct3D 11 and 12 only.** Creating a device used to throw
when the adapter reported an empty name or one that was not valid UTF-16. It
now reports the name as it is: empty stays empty, as on OpenGL and Vulkan, and
an unpaired surrogate becomes U+FFFD. The conversion is the new
`narrow()` in `engine/render/text_encoding.h`, `widen()`'s inverse. A game that
relied on the throw to refuse such an adapter can check
`device_info().device_name` itself.

### 2026-10-27 - Remove public members that nothing calls or tests

**Source break.** These members had no caller in the engine, the samples, the
tests or the benchmark, and no test, which a public primitive needs. They are
removed:

| Type | Removed |
|---|---|
| `RectangleF` | `set_position_x`, `set_position_y`, `set_position_x_from_right`, `set_position_y_from_bottom`, both `set_position_from_bottom_left` and both `set_position_from_bottom_right` overloads, both `from_top_left_bottom_right` overloads, `rectangle_i` |
| `RectangleI` | `set_left`, `set_top`, `set_right`, `set_bottom`, `set_top_left`, `set_bottom_right`, `set_top_left_and_bottom_right` |
| `Colour` | `saturate`, `darken`, `invert`, `make_opaque`, `make_transparent` |
| `Camera` | `calculate_intermediate_camera` |
| `UiContainer` | `remove_all_children` |
| `UiTexture` | `set_texture`, `set_position_from_top_right_origin` |
| `Button` | `has_action` |

`rectanglef.h` no longer declares `RectangleI`; include
`engine/math/rectanglei.h` for it. To migrate, set the fields directly
(`rectangle.x = ...`, `colour.a = 1.0f`), or keep a copy of the removed
function in the game. No sample used any of them, so there is no sample diff.

### 2026-10-27 - Spell constants in snake_case

**Source break.** Public constants follow the CONVENTIONS rule that only a
macro is SCREAMING_SNAKE:

| Old | New |
|---|---|
| `Vector2F::ZERO`, `Vector2I::ZERO` | `Vector2F::zero`, `Vector2I::zero` |
| `RectangleF::ZERO`, `RectangleI::ZERO` | `RectangleF::zero`, `RectangleI::zero` |
| `Vector2F::ONE` | `Vector2F::one` |
| `Vector2F::DIRECTION_RIGHT` and the other seven | `Vector2F::direction_right` and so on |
| `PI`, `PI_OVER_2` | `pi`, `pi_over_2` |
| `EPSILON` | `default_epsilon` |
| `MIN_AXIS_ALIGNMENT` (`engine/collision/resolve.h`) | `min_axis_alignment` |
| `Camera::DEFAULT_CAMERA` | `Camera::default_camera` |

`EPSILON` is not plain `epsilon` because that is the name of the parameter it
defaults. To migrate, replace each old spelling with the new one. In this
repository the same edits were made across every sample, including
`samples/minimal/states/hello_state.cpp` and
`samples/minimal/tests/motion_tests.cpp`.

### 2026-10-27 - Move the math library into namespace labrador as LabradorMath

**Source break.** The math types and functions (`Vector2F`, `Vector2I`,
`RectangleF`, `RectangleI`, `Circle`, `Segment`, `Triangle`, `Quad`,
`RectangleRotated`, `Matrix3x2F`, `Shape`, `are_equal`, `clamp` and the
rest of `engine/math/`) move from `namespace mattmath` to
`namespace labrador`, and the CMake target `MattMath` becomes
`LabradorMath`. The headers stay where they were.

To migrate, replace `mattmath::` with `labrador::`, replace
`using namespace mattmath;` with `using namespace labrador;` (or delete it
where `using namespace labrador;` is already there), and link `LabradorMath`
in place of `MattMath`. In this repository the same edits were made across
every sample, including `samples/minimal/CMakeLists.txt` and
`samples/minimal/rules/motion.h`. Code inside `namespace labrador` that called
a math free function with the same name as a member of the calling class must
now qualify it, as `Vector2F::angle_between` does with `labrador::clamp`.

### 2026-10-27 - Remove engine types nothing uses

**Source break.** These public types are removed, with their headers. No
sample, tool or engine code used them:

- `MovingObject` (`engine/core/moving_object.h`)
- `RotationOrigin` (`engine/render/rotation_origin.h`)
- `SoundBankObject` (`engine/audio/sound_bank_object.h`)
- `AnimationObject` (`engine/render/animation_object.h`)
- `CameraTools` (`engine/render/camera_tools.h`)
- `TextDropShadow` (`engine/render/text_drop_shadow.h`) and the widget built
  on it, `UiTextDropShadow` (`engine/ui/widget.h`)

There is no replacement. A game that used one should copy the class from the
previous release into its own source. To play an animation strip without
`AnimationObject`, resolve it with `SpriteSheet::resolve_animation_strip`, keep
the elapsed time in the game's own `update()`, and draw
`AnimationStrip::calculate_frame(index)` through the `SpriteSheet::draw`
overloads that take a source rectangle. `engine/ui/widget.h` no longer includes
`engine/render/text_drop_shadow.h`. It now includes `engine/render/text.h`
directly. No sample changed.

### 2026-10-27 - Keep window resizing from requesting activation

**Silent behaviour change, Windows only.** `Window::resize_client`, including
the path from `Application::set_resolution`, no longer requests activation.
A hidden window stays hidden and inactive when resized; a shown window is
resized without bringing it to the foreground. Previously the size request
could activate even a hidden window. No source migration is needed. A caller
that needs to activate a native window must request that separately.

### 2026-10-27 - Stop rendering after quit and cover Vulkan instance diagnostics

**Behaviour change.** When an update calls `Application::quit()`, the tick
finishes its remaining fixed updates and skips rendering. Previously it could
draw and present after the native window was destroyed or the browser canvas
was closed. On Vulkan the minimal sample's smoke test then failed while
querying the destroyed window's surface (`VK_ERROR_SURFACE_LOST_KHR`).
`frame_timings()` retains the last completed frame. No source migration is
needed; code must not rely on a final draw after calling `quit()`.

**Behaviour change, Debug Vulkan backend.** When the Khronos validation layer
is available, the engine registers its debugger diagnostic callback for
`vkCreateInstance` and `vkDestroyInstance` as well as the calls between them.
Warnings and errors from those two instance operations can now reach
`OutputDebugStringA`. The callback borrows no renderer or texture state. No
source migration is needed; independent validation-layer stdout logging is
still configured separately.

### 2026-10-27 - Require Vulkan 1.2 headers at configure time

**Build requirement clarified.** Configuring the Vulkan backend now requires
headers at least version 1.2, matching the API types and runtime device floor
it already uses. An older SDK fails during configure with a version diagnostic
instead of reaching compilation. The separate SPIR-V-capable SDK `dxc` lookup
and runtime physical-device checks remain required; a header-version pass
does not establish either one.

### 2026-10-27 - Reuse D3D12 submission scratch storage

**Behaviour change.** D3D12 reserves its command-list pointer array with the
configured view capacity during device creation and reuses that storage for
submission. It no longer creates a temporary array allocation on each drawing
frame. The array borrows the views' command lists, closes every recording view
and submits only declared views in order as before. No source migration is
needed; the change establishes allocation reuse, not a measured speedup.

### 2026-10-26 — Identify Vulkan instance-creation failures accurately

**Behaviour change, Vulkan backend.** If instance creation fails, the
`std::runtime_error` now names the failed operation and its `VkResult` instead
of diagnosing every result as a missing Vulkan loader. No source migration is
needed; code matching the old exception text must use the new diagnostic.

### 2026-10-26 - Remove Vulkan's temporary view-prefix allocation

**Allocation behavior.** Vulkan drawing no longer constructs a temporary
per-view vertex-prefix vector on each nonempty submission. Draw order,
skipped/empty view handling and submit exception cleanup remain unchanged.
A warmed Debug CRT regression verifies removal of the observed allocation
attempts; this does not establish driver/system heap behavior or a timing gain.

### 2026-10-26 - Close Vulkan render passes when submission throws

**Behaviour change on failure.** If Vulkan submission throws while recording
a render pass, including a descriptor-allocation failure, it closes that pass
before propagating the original exception. Follow-up read-back, presentation
or abandonment no longer encounters the pass left open by that failure.
Earlier draws are not rolled back, and the failed submission is not replayed.
This adds no atomic-frame, genuine out-of-memory or device-loss recovery
guarantee.

### 2026-10-26 - Retry unavailable XAudio2 output without restarting voices

**Behaviour change.** XAudio2 retries an unavailable default output once a
second while active, including a launch with no output. Suspension defers
recovery; resuming makes the next update eligible immediately. Banks and
persistent voice handles remain valid, but one-shots are dropped and voices
stop on device loss. Games explicitly play persistent sounds again after
recovery. Missing output remains silent; other reset failures propagate.

Six deterministic retry-policy cases pass without creating an audio graph;
native XAudio2 and null audio regressions pass. Real endpoint loss,
reappearance and audible playback still need a manual session.

### 2026-10-26 - Drain submitted scene work and release failed Vulkan uploads

**Behaviour change on failure.** If submitting a scene draw task throws, the
scene waits for tasks already submitted before propagating that failure, so
their borrowed scene, renderer and overlay remain alive. Vulkan buffer
construction releases its buffer and any successful allocation or mapping if
a later step fails; upload-command begin/end failures release their command
buffer before propagating the original error. Successful drawing and uploads
keep their existing behavior.

### 2026-10-26 - Retain aggregate modifier keys until both sides are released

**Behaviour change.** On Windows and in a browser, releasing one Shift,
Control or Alt key keeps the public aggregate key held while its other side
is down. Previously the first release could produce a premature key-up.
Per-window side tracking clears on focus or suspension loss, so a missed
release cannot keep the aggregate held after returning to the application.

### 2026-10-26 - Include overhanging glyph cells in text cull bounds

**Behaviour change.** Text bounds include glyph cells that extend outside the
font's layout rectangle, including negative vertical bearings and drawable
whitespace. A scene no longer culls visible ink at a view edge merely because
the layout rectangle is outside it. `Font::measure()` and text placement keep
their existing layout semantics; a game's spatial index can receive a larger
text rectangle for a font with overhanging cells.

### 2026-10-26 - Keep failed table insertions absent and retryable

**Behaviour change.** When storing a new entry throws, `NameTable::add` and
`Registry::add` remove that entry's name before propagating the exception.
Resolving the failed name therefore throws instead of naming a missing slot
or an unrelated entry added later. A loader can retry the name after handling
the failure. The underlying vector's exception guarantees still apply to the
element or storage type supplied by the caller.

### 2026-10-26 - Expose the engine source revision to consumer builds

**Behaviour change (browser bundles).** A source archive nested in another Git
checkout now records `commit: "unknown"` and `dirty: null` in `BUILD.json`
instead of borrowing the containing repository's identity. Build from a
Labrador checkout to record its commit. Consumer CMake projects can also read
`LABRADOR_SOURCE_REVISION` after adding Labrador: its configure-time commit
and optional `-dirty` suffix, or `unknown`. Reconfigure after source changes
before writing release build information; [README.md](README.md#name-the-engine-source-in-a-release)
shows the usage.

### 2026-10-26 — Make default disabled menu rows dimmer than unfocused rows

**Behaviour change.** `FocusStyle::disabled` defaults to `Colour::dim_gray`
(RGB 105) instead of `Colour::dark_gray` (RGB 169), so disabled rows are darker
than enabled unfocused rows (`Colour::gray`, RGB 128). Games explicitly setting
`FocusStyle::disabled` keep that colour. To retain the previous default, set
`style.disabled = Colour::dark_gray` explicitly.

## v0.2.0 (2026-10-25)

Of the commits in

```
git log --format=%h v0.1.0..v0.2.0 -- 'engine/*.h' 'engine/*.cpp' engine/CMakeLists.txt cmake/settings.cmake vcpkg.json
```

every one that has no entry below says `not consumer-visible` in its message
except `0c15f34`, which changes a comment in `engine/CMakeLists.txt` and
nothing it builds.

#### Add a browser build to the Get Started project

*Add a browser build to the Get Started project* (2026-10-25). Behaviour
change at configure, in a browser build only.

- **Under Emscripten, `LABRADOR_RENDER_BACKEND` defaults to `gl`.** It
  defaulted to `d3d11` on every platform, so a browser preset that did not set
  it compiled the Direct3D 11 backend and failed far from the cause. A game's
  browser preset no longer needs to name the backend; one that names `gl`, as
  this repository's own `wasm-*` presets do, is unaffected. Windows builds
  still default to `d3d11`.
- **`d3d11`, `d3d12` and `vulkan` are refused at configure in a browser
  build**, with a message saying it must be `gl` or `null`, as `xaudio2`
  already was for audio. Each of them failed later before, so no build that
  worked stops working.
#### Keep a debug build running where there is no audio endpoint

*Keep a debug build running where there is no audio endpoint* (2026-10-25).
Silent behaviour change.

- **A debug build no longer stops at start-up on a machine with no audio
  device.** On the XAudio2 backend the engine asks for XAudio2's debug layer
  only when a debugger is attached.
  - Old: every debug build turned the layer on, and DirectXTK sets it to break
    on any error, so with no default audio endpoint - a CI runner, a headless
    session - the game ended at a break instruction (exit code `0x80000003`)
    before its first frame. A release build carried on silent.
  - New: without a debugger a debug build carries on silent too, as a release
    build does; under a debugger the layer and its breaks are as before.
  - Nothing to migrate. A game that wants XAudio2's trace output runs under a
    debugger, which is where a break was ever useful.

#### Keep a scene's collision objects in the order they were added

*Keep a scene's collision objects in the order they were added* (2026-10-24).
Silent behaviour change.

- **A retirement no longer reorders the collision objects that remain.**
  `Scene::end_tick` removes retired collision objects with a stable erase, so
  `Scene::collision_objects()` and the order a scene draws them in are the
  order they were added.
  - Old: a retired object's slot took the last collision object, so after a
    retirement one object drew earlier than before - under objects it had
    been added after - and `collision_objects()` was documented as "no
    particular order".
  - New: the survivors keep their order, and `scene.h` states the whole draw
    order: plain objects as added, then collision objects as added, then the
    overlay, with a later scene over an earlier one.
  - A game that never retires a collision object sees no change. One that
    retires some sees the order it added them in, which is the order it most
    likely meant; a game that relied on the old reshuffle has nothing to
    migrate to, because that order was never promised.

#### Re-point sprites and animations by a resolved sheet pair

*Re-point sprites and animations by a resolved sheet pair* (2026-10-22).
Silent behaviour change.

- **A name setter that throws leaves the object as it was.**
  `TextureObject::set_frame(sheet_name, frame_name)`,
  `AnimationObject::set_animation_strip_and_reset(sheet, strip)` and, through
  the first, `UiTexture::set_texture` now resolve both names before they assign
  either.
  - Old: the sheet moved first, so a frame or strip name the new sheet did not
    have threw with the object holding the new sheet and the old element's
    slot, which reads as some other frame of that sheet or throws again at the
    next draw.
  - New: the throw leaves the sheet, the element, and an animation's frame
    index and frame time as they were. A game that caught that throw and drew
    on sees the old frame rather than a mismatched one.
  - The paired forms the same commit adds, `RenderResources::SheetFrame` and
    `SheetStrip` from `resolve_sheet_frame` and `resolve_sheet_strip`, are the
    handle path for re-pointing from per-frame code; the name forms stay.

#### Name every key, so a game can save a binding and read it back

*Name every key, so a game can save a binding and read it back*
(2026-10-22). Source break, through argument-dependent lookup, and a new file
format.

`engine/input/keyboard.h` gains `std::string_view key_name(Key)` and
`std::optional<Key> key_from_name(std::string_view)`. Each key's token is its
enumerator's spelling, `Key::del` included (`"del"`).

- **Source break, for a game with its own `key_name(labrador::Key)`** called
  unqualified. Argument-dependent lookup on the `labrador::Key` argument now
  finds `labrador::key_name` beside the game's own function, both take `Key`
  by value, and the call is ambiguous, so it no longer compiles. A game whose
  function has another name, or takes another type, is not affected.
  - Old: `key_name(key)`, calling the game's own function.
  - New: qualify the call (`::my_game::key_name(key)`), or delete the game's
    function and call `labrador::key_name(key)`, whose tokens are the
    enumerators' spellings.
  - Template: the same change to the browser window test page, which had its
    own `key_name` and called it unqualified; no sample had one:

    ```
    git show $(git log --format=%h \
        --grep="^Name every key, so a game can save a binding and read it back$" \
        | tail -1) -- tests/app/web/window_page.cpp
    ```
- **The tokens are a file format from this commit on.** A game that saves a
  token reads it back with `key_from_name`. Renaming an enumerator later is a
  source break and a format break in one change, and its entry here says both.

#### Windows 10 version 1607 is the floor

*Keep the client size in a per-monitor-aware process* (2026-10-22). A new
platform requirement, on Windows only.

- Old: no floor was stated. The window's static import of `GetPointerType`
  made it Windows 8 in fact.
- New: Windows 10 version 1607. The Win32 window imports
  `AdjustWindowRectExForDpi`, `GetDpiForWindow` and `GetDpiForSystem`
  statically, so a game built on the engine does not start on an earlier
  Windows: the loader refuses it, naming a missing `user32` entry point.
  Nothing is defined to enforce it at build time, and a game's own code may
  still name anything its SDK declares.
- A game that ships to Windows 8 or 8.1, or to Windows 10 before 1607, has to
  stay on an earlier engine. A game's store page or readme now has a minimum
  to state. A browser build is unaffected.

#### Keep the client size in a per-monitor-aware process

*Keep the client size in a per-monitor-aware process* (2026-10-22). Silent
behaviour change, on Windows only, and only for a process that declares
per-monitor DPI awareness, by manifest or by API.

- Old: the frame around the client area was measured at the system DPI. On a
  monitor whose DPI was not the system's the client came out off the size
  asked for, and a DPI change - the window moved to another monitor, or the
  scale setting changed - left the outer rect alone, so under v2, where the
  system scales the frame, the client shrank or grew by the difference.
  `WM_SIZE` adopted either quietly.
- New: the frame is measured at the window's own DPI, at creation, in
  `set_resolution` and coming back from full screen, so the client is the
  size asked for on any monitor. Under per-monitor awareness v2 a DPI change
  keeps the client size and changes only the frame; a full-screen window
  keeps its size.
- A per-monitor v1 process sees no change: its frame, which the system does
  not scale, is still measured at the system DPI, and a DPI change still
  leaves the window alone, which keeps its client pixels. The rect the system
  suggests to v1 keeps logical size instead, so it is not applied.
- An unaware or system-aware process, which is every sample and the template
  as they stand, sees no change either. No name is added: a game that wants the DPI
  asks the window handle itself.

#### Let F10 and Alt alone be keys, not the system menu

*Let F10 and Alt alone be keys, not the system menu* (2026-10-22). Silent
behaviour change, on Windows only.

- Old: pressing and releasing F10, or Alt on its own, sent the window into the
  system-menu loop. The game stopped ticking until Escape or another Alt, the
  keys pressed meanwhile went to a menu the player could not see, and nothing
  told the game.
- New: both are ordinary keys, read from `Keyboard` as `Key::f10` and
  `Key::alt`, and the game keeps running. Alt+Space still opens the system
  menu and Alt+F4 still closes the window.
- A keyboard-only player who reached Move and Size with bare Alt and the
  arrows now reaches them with Alt+Space. There is no option to restore the
  old behaviour. This is narrower than GLFW 3.4's Win32 window, which by
  default drops every keyboard menu activation, Alt+Space included.
- A game that eats bare F10 itself, with a message hook over the engine's
  pump, can delete it. A browser build is unaffected.

#### Keep a hidden window hidden when it changes full screen

*Keep a hidden window hidden when it changes full screen* (2026-10-22).
Silent behaviour change, on Windows only.

- Old: `Application::set_fullscreen(true)` or `set_fullscreen(false)` on an
  `Application` initialised with `visible = false` showed its window and
  activated it, and so did `Window::enter_fullscreen` and `leave_fullscreen`
  on a `Window` created hidden.
- New: the window stays hidden and inactive, and is resized as a shown one
  would be: to the monitor going full screen, and to the requested client size
  coming back. A hidden window going full screen is restored rather than
  maximised, which nothing in the engine reads.
- A game that relied on `set_fullscreen` to reveal a hidden window has to be
  visible from construction; the engine never shows a window created hidden.
  A shown window, including one a game showed itself, goes full screen as it
  did. A browser build is unaffected.

## v0.1.0 (2026-10-13)

The first release. It carries every consumer-visible change from ColourWars'
pin, `4cefb68`, to the tag, which is the backfill below and nothing after it.
Of the commits since the backfill's end that touch its paths,

```
git log --format=%h 65116c3..v0.1.0 -- engine cmake CMakeLists.txt vcpkg.json
```

`01f9e1a`, `6a713e9` and `97be55f` change comments in public headers and no
declaration, which each message says, and `f8584da` changes
`cmake/check_doc_citations.cmake`, which runs only in a top-level build.

`6a713e9` also changes what `read_sprite_font_file` throws for a `.spritefont`
whose glyph count needs more bytes than the file has left, and that is not
consumer-visible either. A well-formed file reads as it did. On Windows the
reader threw `std::runtime_error` naming the path before, and throws it now
with the count in the message as well. Only in a browser build did the type
change: a count of 2^27 or more wrapped the 32-bit product, passed the check,
and let `std::length_error` escape from the reserve after it, without the path;
it is now the same `std::runtime_error`. Only a malformed file reaches either
throw, and a change confined to a browser build is not consumer-visible to a
game moving from `4cefb68`, for the reason the
[list at the end](#not-consumer-visible) gives.

### Backfill: from 4cefb68 to 65116c3

ColourWars, the engine's first client, is pinned at `4cefb68` (2026-09-26).
This section covers every commit in

```
git log --format=%h 4cefb68..65116c3 -- engine cmake CMakeLists.txt vcpkg.json
```

which is 29 commits. Each was read as a diff. Six have an entry; the other
twenty-three are in the [list at the end](#not-consumer-visible), each with the
reason. `65116c3` itself, and every commit in the range that the command does
not print, touches none of those paths.

#### Moving a pin from 4cefb68, in short

For a Windows game that uses `Application`, which is the shape of every sample:

1. `app.initialize(instance, show_command)` becomes `app.initialize()`.
2. `wWinMain` stops naming the two parameters it no longer uses, or `/W4 /WX`
   stops the build at C4100.
3. A file that used a Win32 name through `engine/app/application.h` includes
   `<Windows.h>` itself.
4. A caller that passed `SW_HIDE` sets `ApplicationOptions::visible = false`.
5. A caller of `Application::window()` casts the `void*` to `HWND`.
6. Code that makes a `Window` directly drops its first two constructor
   arguments, and a class that implements `WindowNotify` itself adds four
   touch overrides.
7. Code that reads a `GamepadReader` directly calls `sample()` first each
   frame.
8. Nothing in the game's own `vcpkg.json` has to change.

The minimal sample's diff in `4175640` is items 1 to 3 in one file:
`git show 4175640 -- samples/minimal/main.cpp`. Two behaviour changes have no
compile error to announce them: touch on a Windows touchscreen
([eaa9b3f](#eaa9b3f)) and a window restored without being activated
([ea90387](#ea90387)).

<a id="eaa9b3f"></a>
#### eaa9b3f: touch is a device of its own

*Feed touch to the engine as the third fed device, from WM_POINTER and pointer
events* (2026-10-11). Source break and silent behaviour change.

- **Source break, for a class that implements `WindowNotify` itself** - one
  that constructs a `Window` directly rather than through `Application`. A game
  that uses `Application` is not affected. `WindowNotify` gains four pure
  virtual functions, so such a class no longer compiles until it declares them.
  - Old: no touch calls.
  - New: `on_touch_down(uint32_t point, int x, int y) const`,
    `on_touch_move(uint32_t point, int x, int y) const`,
    `on_touch_up(uint32_t point, int x, int y) const` and
    `on_touch_cancel(uint32_t point) const`, all `= 0`.
  - Template: `git show eaa9b3f -- bench/linesweeper_frame_bench.cpp`, four
    empty overrides.
- **Behaviour, on Windows: a touch is no longer a mouse click.** The Win32
  window now handles `WM_POINTERDOWN`, `WM_POINTERUPDATE` and `WM_POINTERUP`
  for touch contacts without passing them to `DefWindowProc`, and drops any
  mouse message Windows synthesises from a touch. Before, a tap on a
  touchscreen reached the game through `Mouse` as a left button, and Windows
  could turn a press and hold into a right button; after, it reaches the game
  only through
  `Application::touch()`. A game played with the mouse on a touchscreen reads
  `touch()` as well. A pen is still the mouse.

<a id="ea90387"></a>
#### ea90387: the pads follow the player, and the reader is sampled

*Let the web pads follow the page rather than the canvas, and the fullscreen
flag follow the browser* (2026-10-11). Two silent behaviour changes.

- **`GamepadReader::read(slot)` answers from the last `sample()`.**
  - Old: `read(slot)` asked XInput for that slot when called.
  - New: `sample()` takes a snapshot of every slot and `read(slot)` answers
    from it; before the first `sample()` every slot is disconnected.
  - `Gamepads::poll()` calls `sample()` itself, so a game that reads pads
    through `Application::gamepads()` sees no difference. Code that owns a
    `GamepadReader` and calls `read` directly calls `sample()` once a frame
    before it, as `git show ea90387 -- engine/input/gamepads.cpp` does.
- **Behaviour, on Windows: a window restored without being activated does not
  take the input.** `Application::on_resuming` used to resume the pads, focus
  the keyboard and the mouse and tell the state stack it was active, whatever
  the foreground was. Now the pads, the fed devices and the stack follow two
  facts together, in the foreground and shown, so a window restored behind
  another one stays inactive until it is activated. `State::on_activated` can
  therefore arrive later than it did, at the activation rather than at the
  restore.

<a id="e6b6019"></a>
#### e6b6019: gl/ decodes block-compressed textures it cannot sample

*Decode block-compressed textures on the CPU where a WebGL2 context has no
S3TC* (2026-10-11). Silent behaviour change, `gl` backend only.

- Old: on an OpenGL context without S3TC, loading a BC1, BC2 or BC3 texture
  threw `std::runtime_error` naming the missing extension.
- New: the texture is decoded on the CPU (`engine/render/block_decode.h`) and
  uploaded as RGBA. A game that caught that throw to fall back to other content
  no longer sees it. Every desktop driver the `gl` presets have met has S3TC,
  so on Windows this changes nothing in practice; it is a browser on a phone
  that takes the new path. `vulkan/` still refuses and names the feature.

<a id="e77e9b6"></a>
#### e77e9b6: vcpkg.json gains lodepng

*Run RenderPixelTests in headless Chrome, against the same golden set*
(2026-10-11). `vcpkg.json` change.

- Old: `"doctest"` was the last dependency.
- New: `"doctest", "lodepng"`.
- **A consumer needs neither.** lodepng is found only by
  `tests/render/CMakeLists.txt`, which a consumer does not build, exactly like
  doctest. The manifest the website gives a new project
  (`website/src/components/ConsumerManifest.astro`) leaves both out, and a
  game's own `vcpkg.json` does not add it. Of the manifest's two changes since
  `4cefb68`, this one and [1b16287](#1b16287)'s platform qualifier on
  directxtk, a consumer needs neither.

<a id="4175640"></a>
#### 4175640: initialize() takes no arguments, and the window is split by platform

*Split the shell's window by platform, and run LineSweeper in a browser*
(2026-10-10). Source break, removed and retyped public names, a moved source
file, and one behaviour that is the same by design. This is the entry a game
on `4cefb68` cannot skip. The migration templates are the samples' own diffs in
this commit:

```
git show 4175640 -- samples/minimal/main.cpp            # items 1-3 below
git show 4175640 -- samples/collision/main.cpp          # item 4, SW_HIDE
git show 4175640 -- tools/linesweeper_capture/main.cpp  # item 4, hidden, no wWinMain
git show 4175640 -- bench/linesweeper_frame_bench.cpp   # item 6, Window directly
```

1. **`Application::initialize` loses its arguments.**
   - Old: `void initialize(HINSTANCE instance, int show_command);`
   - New: `void initialize();`
   - Migration: `app.initialize(instance, show_command);` becomes
     `app.initialize();`.
2. **The unused-parameter error that follows.** Once `initialize` is not handed
   them, `wWinMain`'s `instance` and `show_command` are named and unused, which
   is warning C4100 under `/W4` and an error under `/WX`, both of which
   `labrador_settings` gives the game. Drop the names:
   - Old: `int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int show_command)`
   - New: `int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int)`
3. **`engine/app/application.h` and `engine/app/window.h` no longer include
   `<Windows.h>`.** A file that used `HWND`, `MessageBoxW`, `WINAPI` or any other
   Win32 name and got it through either header now fails to compile on that
   name. Include `<Windows.h>` in that file, as each sample's `main.cpp` now
   does. (`engine/render/throw_if_failed.h` still includes it.)
4. **`SW_HIDE` becomes `ApplicationOptions::visible`.**
   - Old: `app.initialize(instance, smoke_test ? SW_HIDE : show_command);`
   - New: `options.visible = !smoke_test;` before the `Application` is
     constructed, then `app.initialize();`. `WindowOptions::visible` is the same
     field for code that makes a `Window` itself. Both default to `true`.
5. **`Application::window()` and `Window::handle()` return `void*`.**
   - Old: `HWND window() const;` and `HWND handle() const;`
   - New: `void* window() const;` and `void* handle() const;`, an `HWND` on
     Windows, which is what `Renderer::create_device` already took.
   - Migration: `static_cast<HWND>(app.window())` where a Win32 call needs one.
6. **`Window`'s constructor, for code that makes one directly.**
   - Old: `Window(HINSTANCE instance, int show_command, const WindowOptions& options, WindowNotify* notify);`
   - New: `Window(const WindowOptions& options, WindowNotify* notify);`
   - Removed: the public static
     `Window::outer_size_for_client(const Vector2I& client_size, DWORD style, DWORD ex_style)`.
     It has no replacement in the public header; it is private to
     `engine/app/win32/window.cpp`, where the window uses it.
7. **The show command, which is the same by design.** The window used to be
   shown with the `show_command` it was handed. It is now shown with
   `SW_SHOWDEFAULT`, which takes the show state from the `STARTUPINFO` of the
   process that started the game, which is where `wWinMain`'s `show_command`
   came from. Launched normally, from a shortcut set to minimised or maximised,
   or by `Start-Process -WindowStyle Hidden`, the window is shown as it was. A
   game that passed a show command other than the one it was given - forcing
   `SW_SHOWMAXIMIZED`, say - no longer can; full screen is
   `ApplicationOptions::fullscreen`, as before.
8. **`engine/app/window.cpp` moved to `engine/app/win32/window.cpp`.** No header
   moved: `engine/app/window.h` is where it was, and a game includes nothing
   else. Only something that names the source file - a build script that lists
   engine sources, a patch, a debugger breakpoint by file - has to follow it.

<a id="1b16287"></a>
#### 1b16287: settings.cmake branches by compiler, and directxtk is Windows-only

*Build the engine for the browser, and run its tests under Node* (2026-10-10).
`vcpkg.json` change and a `cmake/settings.cmake` restructure that leaves an
MSVC build as it was.

- **`vcpkg.json`: `directxtk` gains `"platform": "windows"`.** A consumer needs
  no change for it: a Windows build installs directxtk exactly as before, and
  the qualifier only keeps it out of a browser build. A game that copies the
  engine's manifest may copy the qualifier or not.
- **`cmake/settings.cmake`**: the options `/W4 /WX /permissive- /sdl
  /fp:precise` now apply under `if(MSVC)`, the definitions `UNICODE _UNICODE
  WIN32 _WINDOWS NOMINMAX WIN32_LEAN_AND_MEAN` under `if(WIN32)`, and a clang
  branch gives `-Wall -Wextra -Wpedantic -Werror -ffp-contract=off`, with
  `-fwasm-exceptions` and a 1 MiB stack under Emscripten. A game built with
  MSVC gets exactly the options and definitions it got at `4cefb68`.
  `CMAKE_CXX_EXTENSIONS` is set `OFF` in the scope of the engine's root
  `CMakeLists.txt`, which a game that adds the engine with `add_subdirectory`
  does not inherit.
- The engine finds and links DirectXTK only when `LABRADOR_AUDIO_BACKEND` is
  `xaudio2` or `LABRADOR_INPUT_BACKEND` is `xinput`, which is the default on
  Windows; a new cache variable, `LABRADOR_INPUT_BACKEND`, defaults to `xinput`
  there. A Windows game configures as before.

<a id="92966b0"></a>
#### Before the pin: 92966b0, content resolves beside the executable

*Resolve a game's content beside its executable, not beside its working
directory* (2026-09-17). Silent behaviour change. It is older than `4cefb68`,
so a game pinned there already has it; it is here because no compiler reports
it and a game pinned before it meets it on the next move.

- Old: `Application::load_manifest("./manifest.json")`, and every relative
  `directory` inside the manifest, were resolved against the process's working
  directory.
- New: a relative manifest path is resolved against the directory the
  executable was loaded from, and a relative directory inside the manifest
  against the manifest's own directory. An absolute path is taken as it is.
  `engine/app/content_root.h` holds the rule.
- What breaks: a game launched from somewhere other than its build folder used
  to find, or fail to find, its content by the working directory, and now finds
  it beside the executable. A file the game reads itself, outside the manifest
  and before it, is still resolved by the C runtime against the working
  directory; resolve it the same way with
  `resolved_under(executable_directory(), path)` from
  `engine/app/content_root.h`.
- No sample's call changed: `"./manifest.json"` now means the file beside the
  game, and the samples' diffs in `92966b0` are comments saying so.

<a id="not-consumer-visible"></a>
#### Not consumer-visible

Each of these touches a path the backfill command lists, and none changes what
a game on Windows compiles against, links or sees. A change confined to a
browser build is listed here, because a game on `4cefb68` has no browser build
to break.

- `7c4c371` *Write the merge procedure into the tree, and make the agent brief
  one file*: adds `cmake/check_agent_brief.cmake` and a target inside
  `if(PROJECT_IS_TOP_LEVEL)`, which a consumer's build never enters.
- `0977112` *Answer the components review*: a comment in the root
  `CMakeLists.txt`, inside the top-level block.
- `d169ea9` *Let a Text say what it shows*: `Text` publishes `text()` and
  `colour()`, which were protected; nothing is removed or retyped.
- `66a63f9` *Add components*: the components sample and its page test, inside
  the top-level block.
- `4bdc205` *Load and quit each sample's page in headless Chrome*: page tests,
  inside the top-level block.
- `fbe2e6d` *Run the collision sample in a browser*: sample registration,
  inside the top-level block.
- `5ec2ac6` *Drive the web window with real input in headless Chrome*: the
  browser lookup and a page test, inside the top-level block.
- `fd323be` *Put the sound board in a browser*: sample registration, inside the
  top-level block.
- `1a3058d` *Play sound in a browser through Web Audio*: adds the `webaudio`
  backend, chosen only under Emscripten, and refuses it elsewhere;
  `audio_device.h` gains comments on the browser's gesture rule and no
  declaration. `xaudio2` stays the Windows default.
- `e34f65e` *Read the XACT wave bank in the engine*: adds
  `engine/audio/xwb_file.h`; `audio/xaudio2/` keeps DirectXTK's reader, and
  `audio_device.h`'s change is a comment.
- `5af01f6` *Put LineSweeper's centred text on a whole pixel*: comments in
  `renderer.h` and `sprite_geometry.h` that tell a caller to floor a centred
  point-sampled text position. What a backend draws is unchanged; the comment
  states something that was already true.
- `2b729b1` *Tell the host page when its WebGL2 context goes*: browser only;
  the WGL context's two new hooks do nothing.
- `3c06d82` *Ask WebGL for the debug renderer info only where RENDERER is
  masked*: browser only, and an include reordered in `gl/backend.h`.
- `857991b` *Decode the pixel tests' font atlas before a device does*: counts
  in `SEAM.md` and a comment in `null/renderer.cpp`.
- `dcd222d` *Run the local multiplayer sample in a browser*: sample
  registration, inside the top-level block.
- `f608f7e` *Restore a lost WebGL2 context*: browser only. On WGL,
  `GlTexture`'s destructor now asks `glIsTexture` before deleting, which every
  name a WGL context made answers true; nothing above the render seam changed.
- `ee40b6e` *Draw with WebGL2 in gl/*: `gl/gl_functions.cpp` becomes
  `gl/wgl_context.cpp`, a backend file nothing outside `render/gl/` may name;
  the desktop GL path's drawing changed shape and the golden images stayed
  byte-identical. `renderer.h`, `resource_loader.h` and `texture_format.h`
  changed comments only.
- `37b624d` *Take Windows out of the core*: on Windows, `widen` cuts ill-formed
  UTF-8 where `MultiByteToWideChar` did, `StepTimer` reads `steady_clock`,
  which MSVC implements with `QueryPerformanceCounter` and which was measured
  against it, `ThreadPool` is the Win32 pool as before, and the content root
  joins paths with the backslash it used. `step_timer.h` no longer throws
  `std::exception` from `QueryPerformanceCounter` and no longer needs
  `<Windows.h>` included before it; its public members are unchanged.
- `51f0065` *Clear the tree for clang*: thirteen math and render types declare
  the copy assignment they already had implicitly; `Visual` and `UiTexture`
  keep `TextureObject`'s positioned `draw` overloads hidden with a private
  using-declaration, as name hiding kept them before; the JSON reader opens the
  same files through `std::ifstream`; and `ViewportManager` throws
  `std::invalid_argument` where it threw `std::exception` with the same
  message, which every handler that caught the old type still catches.
- `08c6ca2` *Add runnable collision, audio and local multiplayer guides*:
  sample registration, inside the top-level block.
- `eac9721` *Add LineSweeperCapture*: the capture tool's registration, inside
  the top-level block, and `check_doc_citations.cmake`, which runs only in a
  top-level build.
- `c9d22d5` *Take the history out of the public headers and publish all of
  them*: comments only, in 76 headers and two source files; no declaration
  changed.
- `68b392d` *Build the website's representative slice*:
  `check_doc_citations.cmake` skips `website/`; top-level builds only.
