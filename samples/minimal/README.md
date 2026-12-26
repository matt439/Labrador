# Minimal sample

The new-project template: a greeting that moves and circles, a confirm-to-quit
state, and a marker at every touch point. It is the folder a new game copies;
[Start your own project](https://labradorengine.com/docs/get-started/your-project/)
is the walkthrough, and each release's starter ZIP
([Get the starter project](https://labradorengine.com/docs/get-started/starter/))
is its result, ready-made.

## Making it your project

The walkthrough covers adding the engine as a submodule, rewriting the includes,
which name `samples/minimal/...` here because they are written from the root of
the repository they sit in, the `CMakeLists.txt` that replaces this one, and
the project's own root build files: its `CMakeLists.txt`, `vcpkg.json`,
`CMakePresets.json` and `.gitignore`. Its tests come with it: `rules/` is
the game's rules in a library of their own, `tests/` runs them with no
window, and `--smoke-test` starts the game hidden and quits, both
registered with ctest
([Test your game](https://labradorengine.com/docs/guides/testing/)).
`main_web.cpp` and `web/shell.html` are the browser build, which the
walkthrough's Windows build does not compile;
[Build for the browser](https://labradorengine.com/docs/guides/browser/)
adds the presets that do.

## A copy is yours

This folder is meant to be copied, not linked
([PHILOSOPHY.md, The public face](https://github.com/matt439/Labrador/blob/master/docs/design/PHILOSOPHY.md#the-public-face)).
Once copied it is your game's code. Nothing updates it, and like the
components, which that section says carry no compatibility promise, it carries
none: a later version of this folder can differ from yours in any line.

What changes in the engine, and what a game moving its engine pin has to do
about it, is recorded in
[CHANGES.md](https://github.com/matt439/Labrador/blob/master/CHANGES.md). The
list below is the other half, newest first: the changes to what the code here
does or how it builds, and the engine behaviour changes it depends on, that a
copy taken before them would want. Each entry gives its date and, from the
next release on, the master commit that made it; the id is added when that
release is prepared, and `git tag --contains <commit>` names the releases that
carry it.

- **2026-12-26.** `HelloState::init()` now uses the fixed `1280x720` logical
  extent (matching `refresh_view()` and `ConfirmState`) instead of physical
  client pixels for `motion_.centre` and `hint_`, `HelloState` overrides
  `on_window_size_changed()` to refresh its view while `ConfirmState` is open,
  and `SmokeTest` in `main.cpp` forwards `on_window_size_changed()` and
  `on_close_requested()`.
- **2026-12-25.** `HelloState` now refreshes a framed `1280x720` logical
  camera view in `init()`, `update()`, and `on_resume()` (mapping touch
  markers with `Camera::world_position`), and `ConfirmState` places its
  prompt in that same `1280x720` space so resizing or maximizing no longer
  freezes the viewport or clips the quit prompt.
- **2026-12-20.** `CMakeLists.txt` now installs `notices/stb.txt` and
  `notices/lodepng.txt` on Windows when their copyright files are present in
  `${vcpkg_share}`.
- **2026-12-13, `c84f3203`.** Desktop audio and gamepad input now use `SDL3` (`sdl3` in
  `vcpkg.json`) instead of `DirectXTK` and `xaudio2redist`. Replace the
  `DirectXTK.txt`, `DirectXMath.txt`, and `XAudio2Redist.txt` release-notice
  install lines in `CMakeLists.txt` with `notices/SDL3.txt` from
  `${vcpkg_share}/sdl3/copyright`, and replace `directxtk` with `sdl3` in
  `vcpkg.json`.
- **2026-12-13, `4a9fdcd0`.** `labrador_settings` no longer forces `/W4 /WX /permissive- /sdl`
  or `-Wall -Wextra -Wpedantic -Werror` onto consumer targets, and
  `check_engine_includes` runs only on top-level Labrador builds. Link
  `labrador_strict_warnings` explicitly if you want the engine's strict
  warning flags on game targets.
- **2026-12-13, `f6acea2c`.** The engine bakes TrueType fonts (and streams Ogg
  Vorbis music) using `stb`, so `vcpkg.json` names `"stb"` beside `"lodepng"`.
  A copy adds `"stb"` to its `dependencies` when moving its engine pin; without
  it, configure stops at `find_package(Stb)` with manifest advice.
- **2026-11-20, `179cbb29`.** The native `--smoke-test` requests unsynchronised
  presentation and quits on an update after at least 30 completed frames.
  Existing copies can set
  `options.vsync = !smoke_test` beside the visibility option in
  `main.cpp` to keep normal play synchronized.

- **2026-11-20, `bee6a28e`.** Ordinary Direct3D Release builds refuse known software
  adapters. Configure `-DLABRADOR_D3D_SOFTWARE_TEST=ON` to force WARP for
  software CI and installed-game checks. Diagnostics identify the selected
  software device. Standard Debug builds may fall back to WARP.

- **2026-11-20, `4aa01bca`.** The native and optional browser CI recipes use reviewed
  Action commits for the Node 24 runtime, with explicit checkout, cache and
  artifact inputs. A copied workflow can take the current recipe from
  `website/src/walkthrough/`. The selected Actions require Runner 2.327.1 or
  newer. Fresh hosted results for the new selectors are pending.

- **2026-11-17, `986c12cb`.** `GAME_ICON_FILE` optionally embeds an icon supplied by the
  game owner. Copy `game_icon.rc`, the native CMake block and main.cpp's
  `GAME_HAS_ICON_RESOURCE` block together; the latter explicitly selects
  `GAME_ICON`. An empty option preserves the ordinary default and supplies no
  branding. The icon stays inside the installed executable. Native titles can
  change through `Application::set_window_title`; browser title/favicon stay
  with the host page. [The recipe](../../docs/features/window-icons.md) gives the build
  and install commands.

- **2026-11-17, `971ab6b1`.** Development engines can load a required PCM WAV as a `wave`
  manifest asset, with one bank, wave and effect sharing the asset's name.
  [Play a sound in your game](https://labradorengine.com/docs/guides/your-sound/)
  shows copying a WAV, the build/install lines and resolving it in HelloState;
  no XWBTool is needed for that path. The default template still has no sounds,
  and the released `v0.3.0` starter uses the retained XWB bank guide.

- **2026-11-17, `bfba0010`.** Optional native smoke-process reporting is enabled by
  `-DLABRADOR_SAMPLE_PROCESS_OBSERVATIONS=ON`, off by default. Its copied
  `native_process_report.h` reports the Application's first published UTC
  endpoint and Windows memory counters before Application destruction.
  Copies may take the optional target definitions and helper; ordinary
  builds retain the same startup, output and dependencies. The
  [procedure](../../docs/performance/native-process-observations.md) defines
  the measurements and their limits.

- **2026-11-17, `20cc147b`.** The optional
  [Release-symbols recipe](https://labradorengine.com/docs/guides/release-symbols/)
  adds full native MSVC Release PDBs without changing optimization, runtime
  or IPO choices. Existing copies can opt in with the copied CMake file;
  private EXE/PDB/source retention stays outside the installed game folder.

- **2026-11-17, `9708fafa`.** The shared project CMake file selects the dependency helper
  only when the engine provides it, keeping that build file usable with
  `v0.3.0` too. A copy with an unconditional `labrador_find_package(doctest)`
  call can take the conditional block from
  `website/src/walkthrough/game-CMakeLists.txt`; ordinary `find_package`
  calls need no change.

- **2026-11-17, `f0ca2838`.** The assembled starter offers optional native `build.cmd`,
  `test.cmd` and `play.cmd`, sharing `tools/starter_commands.ps1`. A source
  copy can take these four files from `website/src/walkthrough/helpers/`
  (the PowerShell file goes under `tools/`). They find Visual Studio's x64
  tools and print the manual commands; existing projects can keep those
  commands. The default is Debug; `-Preset x64-release` selects Release.

- **2026-11-17, `817fd2c0`.** Starter assembly gives `game/README.md` project instructions
  and adapts copy-specific comments to `MyGame` targets and `game/` paths.
  This source folder keeps its original comments and change list. A manual
  copy still has this README until its owner rewrites it; assembled projects
  link to the full original at `external/labrador/samples/minimal/README.md`.
  Executable code and display-name placeholders are unchanged.

- **2026-11-17, `fc59a32a`.** A browser fullscreen refusal leaves the game playing in
  the page and reports the actual mode; Window-owned rejected requests are
  handled. Moving the engine pin takes the fix without template edits.

- **2026-11-17, `819bc599`.** The rules-test lookup uses `labrador_find_package(doctest)`
  so a missing dependency names the game's manifest obligation alongside
  CMake's discovery details. A copy can replace `find_package(doctest CONFIG REQUIRED)`
  with that line after moving its engine pin; the ordinary CMake call still works.

- **2026-11-16, `742a00de`.** Development starter ZIPs include an optional
  `labrador.vsconfig` at the project root. A copy can download the same file
  from *Install the tools* to select the Visual Studio prerequisites; the
  manual route and vcpkg's default tool downloads stay the same. The file
  installs nothing by itself and does not change the CMake project.
- **2026-11-16, `166d5b3f`.** A native game stays hidden until its first completed frame,
  including content loading and the first draw. The engine reveals a normally
  visible window itself; no platform show call is needed. Explicit hidden smoke
  startup stays hidden, including when the launcher requests a visible window.

- **2026-11-16, `b6883b17`.** Native X, Alt+F4 and system-menu Close ask the same quit
  question as Escape or B. `HelloState::on_close_requested()` opens it and
  `ConfirmState` declines repeat close requests; answering yes still calls
  final `Application::quit()`. Existing copies can retain immediate close
  or copy these overrides and the shared `ask_to_quit()` helper. The browser
  cannot veto tab closure or navigation through this hook.

- **2026-11-16, `2c23049a`.** A native MSVC Release game may explicitly select engine IPO
  with `LABRADOR_NATIVE_RELEASE_IPO`; its own target IPO properties remain the
  game's choice. [The recipe](../../docs/performance/native-release-ipo.md)
  retains Debug and browser defaults and the supported opt-out.

- **2026-11-16, `f9a5ef1e`.** The optional
  [browser CI recipe](https://labradorengine.com/docs/guides/browser-ci/)
  adds a separate `.github/workflows/browser.yml` to a game's repository.
  It builds and tests the browser game, packages its runtime and notices,
  checks the packaged page in Chrome and keeps a download artifact. Existing
  copies can opt in; their native workflow and manual publication stay as they are.
- **2026-11-15, `0c4d8e3a`.** Web Audio now owns pending resume requests during fast quit.
  A browser game moving its engine pin needs no template changes; concurrent
  activation gestures share a request, and intentional close handles only
  Firefox's known resume-cancellation error. Other audio errors remain visible.
- **2026-11-10, `64551d1`.** `web/shell.html` names its canvas for a screen reader,
  `aria-label="Minimal sample"`, and gives the status line `role="status"` so
  that a change to it is read out. A copy wants both attributes, with its own
  game's name in the label: it is a placeholder, as the `<title>` is.
- **2026-11-10, `74ced6b`.** `web/shell.html` says so when the game's files do not load.
  A `.wasm`, loader script or `.data` file that fails to download left the
  page at `Loading...`, because the engine never runs to call
  `Module.onError`. The page now replaces that line with "The game could not
  be loaded. Check your connection and reload the page." A copy wants the
  lines below the `Module` object (`loading`, `loadFailed` and the two
  listeners), `onAbort: loadFailed` in `Module`, and `loading = false;` at
  the top of `onRuntimeInitialized`. The console still shows the reason.
- **2026-11-05, `d2c36e5`.** `HelloState` sets a touch marker's text only when its
  finger changes, as `engine/render/label.h` asks of a caller that would
  otherwise re-measure every frame: `touch_marker_ids_` in `hello_state.h`
  holds the id each marker shows, zero for blank, and `update()` compares
  before it calls `set_text`. What is drawn is unchanged; a copy that kept
  the markers wants the member and the comparison. `tests/motion_tests.cpp`
  now checks the two-pad state before slot 0 is emptied, which a copy can
  take as it is.
- **2026-11-04, `843ba27`.** Copies using positional `ApplicationOptions{...}`
  construction need the [named-field migration](#constructing-application-options)
  when moving past the `vsync` insertion and `97637102`'s `client_size`
  insertion. The template already sets fields by name; copies that changed
  that pattern need the migration when moving their engine pin.
- **2026-11-04, `a6ae08f`.** The engine reads PNG textures and links `lodepng`, so the
  project's `vcpkg.json` names it beside `doctest`. A copy adds `"lodepng"` to
  its `dependencies`, with a comma after the entry before it; without it,
  configure stops at `find_package(lodepng)`. A copy can then use a `.png` in
  place of a converted `.dds`.
- **2026-11-04, `c06ccf3`.** The pad slot policy is a rule with tests. `combine_pads` in
  `rules/motion.h` takes each slot's deadzoned left stick and B edge as a
  `PadReading` and returns the summed stick and whether any slot asked to
  quit; `HelloState::update()` only reads the four slots into it, and
  `tests/motion_tests.cpp` checks a pad alone in slot 1 or 3, and slot 0
  emptied, with no pad. What the game does is unchanged, so a copy needs
  nothing; one that wants the same check copies the two structs, the
  function, the loop and the cases.
- **2026-10-31, `4bc1aa2`.** The project's `.gitignore` also ignores `.vs/`, the folder
  Visual Studio makes when it opens the project, so `git add .` does not
  record its databases. A copy adds the line `.vs/` to its own `.gitignore`;
  if `git status --short .vs` lists files already recorded, it also runs
  `git rm -r --cached -q .vs` and commits.
- **2026-10-30, `59a9612`.** `states/hello_state.cpp` said `using namespace labrador;`
  twice in a row; the second line is deleted. A copy can delete its own. It
  changes nothing the compiler does.
- **2026-10-29, `b8667a2`.** `labrador_settings` selects UTF-8 source and ordinary narrow
  literal encoding for MSVC. Keep linking that target, and save game source as
  UTF-8. Convert files saved in another encoding before rebuilding; the
  template's ASCII sources need no encoding conversion.
- **2026-10-29, `67ae697`.** The Get Started project's native `base` preset now has the
  condition `${hostSystemName}` equals `Windows`, inherited by `x64-debug`
  and `x64-release`. A copied project's presets can take that same condition
  from the walkthrough's `CMakePresets.json`. As of Phase 1 A2 (`7d27912f`),
  the walkthrough's `wasm-base` preset also requires `$env{EMSDK}` to be
  non-empty (disabling `wasm-*` presets when unset); Labrador's own root
  `wasm-base` remains unrestricted. Non-Windows wasm builds remain unverified.
  The engine's unsupported-target diagnostic names its supported platforms and
  links their scope statement.
- **2026-10-29, `e166dcc`.** Manifest and sprite-sheet objects reject unknown keys,
  including optional-field typos. Correct or remove unsupported fields when
  moving the engine pin; this template's manifest needs no change. Custom
  asset kinds and resource names remain game-owned values.
- **2026-10-28, `c39b21e`.** D3D12 replacement texture publication completes before its
  descriptor write, preserving the old pair if C++ preparation fails. No
  template migration is needed; SM-57 keeps failure/device qualification open.
- **2026-10-28, `518c596`.** Vulkan releases temporary texture/shader resources on the
  corrected failure paths and retains the creating device during read-back
  recovery cleanup. No template source migration is needed; SM-56 keeps
  the outstanding device qualification separate from the source fix.
- **2026-10-28, `5bc4045`.** Before uploading a browser release, gather its notices as
  [Build for the browser](https://labradorengine.com/docs/guides/browser/#gather-the-browser-release-and-its-notices)
  shows. The command stages the page, script, module, full licence texts and
  build record into `out/web-release`; copies use their own game's paths and
  add the notices for any libraries or content they introduce.
- **2026-10-27, `e0536cc`.** Constants are snake_case: `Vector2F::zero` where the
  sources spelt `Vector2F::ZERO`. CHANGES.md lists every renamed constant.
- **2026-10-27, `afac4a9`.** The math library is `LabradorMath` and its types live in
  `labrador::`. `CMakeLists.txt` links `LabradorMath` where it linked
  `MattMath`, and the sources spell `labrador::Vector2F` and
  `using namespace labrador;` where they spelt `mattmath::`. A copy must make
  the same edits when it moves its engine pin; CHANGES.md has the commit.
- **2026-10-27, `69c2963`.** Per-monitor DPI awareness. `dpi_aware.manifest` is new, and
  `CMakeLists.txt` lists it with the program's sources, so Windows no longer
  stretches the window and blurs its text on a scaled display. The window is
  then its requested size in physical pixels. A copy wanting the same adds the
  file and the line; the Windows release guide's *Scaled displays* section
  says what it changes.
- **2026-10-27, `42bc478`.** Windows resolution changes resize the window without
  requesting activation. A hidden smoke-test window stays hidden and inactive;
  CHANGES.md's *Keep window resizing from requesting activation* entry is the
  engine side. No template source migration is needed.
- **2026-10-27, `1b3120b`.** Quitting during update skips the tick's render after its
  remaining fixed updates. The smoke test draws its requested 30 completed
  frames and closes without another present against a destroyed Vulkan
  surface. A copy relying on a final draw after `Application::quit()` moves
  that work before quitting; `frame_timings()` keeps the last completed frame.
- **2026-10-26, `2b3b97b`.** XAudio2 retries unavailable default output while active.
  A copy adding sound keeps its bank and voice handles after recovery but
  explicitly plays persistent sounds again; lost one-shots are dropped.
- **2026-10-26, `57c6f9d`.** A single-player pad can occupy any slot. `HelloState::update()`
  reads every slot's B edge and deadzoned left stick, and `ConfirmState` reads
  every slot's A/B edges, alongside the keyboard. Several pads share control:
  directions add and the rules clamp the sum. A copy that reads slot 0 alone
  wants both loops so a remaining controller in a higher slot can move the
  greeting, open the quit dialog and answer it. This is game policy, not a new
  engine input service; the input guide quotes the sample's loop.
- **2026-10-25, `789d5df`.** A release folder. `CMakeLists.txt` now has install rules,
  so `cmake --install out/build/x64-release --prefix <folder>` stages what a
  player gets: the program, `DirectXTK.dll` and `xaudio2_9redist.dll`, the
  MSVC runtime copied from Visual Studio's redist folder, `manifest.json` and
  `fonts/`, and a `notices/` folder with the licences of what the program
  carries and the engine's `NOTICE`. Only CMake's list of the runtime's DLLs
  is copied; a copy that uses `<threads.h>` or C++/CX adds
  `vcruntime140_threads.dll` or `vccorlib140.dll` itself. Installing a debug build stops, because its runtime may not be
  redistributed. A copy wants the block below `add_dependencies`, with its
  own target name, and an `install(DIRECTORY ...)` line for each content
  folder it adds; *Ship a Windows release* on the website is the guide.
- **2026-10-25, `1bf68e9`.** No code here changed, but a copy's browser build needs less:
  under Emscripten the engine now chooses the `gl` renderer by itself and
  refuses `d3d11`, `d3d12` and `vulkan` at configure, so a project's `wasm`
  preset sets only the vcpkg toolchain, Emscripten's toolchain file chained
  after it and the `wasm32-emscripten` triplet. The walkthrough's
  `CMakePresets.json` has those presets and its `game/CMakeLists.txt` the
  `if(EMSCRIPTEN)` block that builds `main_web.cpp` and `web/shell.html`;
  *Build for the browser* on the website is the guide. CHANGES.md's *Add a
  browser build to the Get Started project* entry is the engine side.
- **2026-10-25, `cc56ddd`.** Tests, from the start. The motion arithmetic that was in
  `HelloState::update()` - the stick and the keys summed and clamped, the
  centre moved, the spin advanced and the greeting placed - is in
  `rules/motion.h` and `rules/motion.cpp` as `step_motion` and
  `greeting_position`, with the tuning constants beside them, and
  `HelloState` holds a `Motion` where it held `position_` and `spin_`.
  `CMakeLists.txt` builds the rules as `MinimalRules`, which links `LabradorMath`
  and not the engine, tests them in `MinimalTests` from
  `tests/motion_tests.cpp` with doctest, and registers
  `MinimalSample --smoke-test`, which `main.cpp` answers by running the first
  state hidden, quitting after 30 frames and writing a startup failure to the
  standard error stream rather than a message box. A copy that wants the same
  takes the three new files, the `CMakeLists.txt` lines, and from `main.cpp`
  the `asks_for_smoke_test` parse of `wWinMain`'s `command_line`,
  `options.visible = !smoke_test`, the `SmokeTest` class that wraps
  `first_state`, and the `catch` block that writes to the standard error
  stream and skips the message box under a smoke test, and `doctest` in its
  `vcpkg.json`; the walkthrough's `game/CMakeLists.txt`, root
  `CMakeLists.txt` (`enable_testing()`) and `CMakePresets.json` (test
  presets) show the project's side.
- **2026-10-25, `ac56156`.** The hint in `states/hello_state.cpp` says "B or Escape asks
  to quit" rather than "quits", and `web/shell.html`'s status line says Escape
  asks and Enter says yes, because quitting pushes `ConfirmState` first. A
  copy that kept the confirmation wants the same words.
- **2026-10-24, `dcf9854`.** No code here changed, but the engine's table now holds a
  one-texel white texture under `white_texture_name`
  (`engine/render/resource_factory.h`), so a copy can draw a solid rectangle -
  a bar, a divider, a backdrop - with `draw_sprite` over source
  `RectangleI(0, 0, 1, 1)` and a tint, and no texture in `content/`.
- **2026-10-22, `48fb236`.** No build step changed, but `CMakeLists.txt` now says what its
  content mirror does not do: `copy_directory_if_different` never removes, so a
  file deleted from `content/` goes on loading from the build folder until it
  is cleaned. A copy with content it may delete, or an optional sound bank,
  wants the list-and-remove recipe in the assets guide's *Optional content and
  stale copies*.
- **2026-10-22, `0f3b283`.** No code here changed, but what the window does did: on
  Windows, F10 and Alt pressed alone are keys and no longer stop the loop in
  the system menu. Alt+Space still opens it. CHANGES.md's *Let F10 and Alt
  alone be keys, not the system menu* entry is the engine side.
- **2026-10-13, `97be55f`.** The font is `content/fonts/jetbrains_mono_bold_16.spritefont`,
  JetBrains Mono Bold under the SIL Open Font License 1.1 with that licence as
  `OFL.txt` beside it, in place of `courier_new_bold_16.spritefont`, whose
  redistribution terms are Monotype's and were never settled here. A copy
  still carrying the Courier atlas swaps it as *Using another font* below
  says, with `jetbrains_mono_bold_16` as the new name: `content/manifest.json`,
  the `font_name` constant in both states, the browser build's path in
  `CMakeLists.txt`, and `OFL.txt` copied with the atlas. The new glyphs are
  taller, so text placed near the edge of the frame is worth looking at again.
- **2026-10-11, `eaa9b3f`.** A browser build: `main_web.cpp`, `web/shell.html`
  and the `EMSCRIPTEN` branch at the top of `CMakeLists.txt`. `HelloState`
  draws a marker at every touch point. CHANGES.md's `eaa9b3f` entry is the
  engine side.
- **2026-10-10, `4175640`.** `Application::initialize()` takes no arguments, so
  `main.cpp` no longer passes `wWinMain`'s instance and show command, and
  includes `<Windows.h>` itself. A source break; CHANGES.md's `4175640` entry
  is the migration.
- **2026-09-17, `92966b0`.** No code here changed, but what it does did: a
  relative manifest path now resolves against the executable's directory
  rather than the working directory, so the copy opens its content however it
  is started. CHANGES.md's `92966b0` entry says what a game sees.
- **2026-08-27, `94076f1`.** `CMakeLists.txt` no longer calls `find_package` for
  `xaudio2redist` and `directxtk`, and the states no longer say
  `using namespace DirectX`.
- **2026-08-26, `d3de8f6`.** Both states read the keyboard as well as the pad,
  and neither wraps its input in `pads.connected(0)`, so a copy can be moved
  and quit on a machine with no pad.
- **2026-08-15, `6b5c0bd`.** The engine's name throughout: the namespace
  `artattack` is `labrador`, the targets `ArtAttackEngine` and
  `artattack_settings` are `LabradorEngine` and `labrador_settings`, and this
  sample's target is `MinimalSample`.
- **2026-08-15, `5c2fa54`.** `main.cpp` sets `options.view_capacity = 1`. The
  default is four, and every view above what a frame draws is recording state
  created at startup and never used.

Labrador adds a line here in the commit that makes such a change.

### Constructing application options

Use the named assignments in `main.cpp` and `main_web.cpp`. They keep a field's
meaning when a member is added to `ApplicationOptions`. A positional aggregate
from `v0.3.0` can fail to compile or initialize different fields after the
November 4 `vsync` and `client_size` insertions; the leading string members do
not prevent positional construction. `CHANGES.md` records both changes.

For a copy that used the old positional spelling, this is the migration:

```diff
-ApplicationOptions options{ L"MyGameWindowClass", L"My game",
-    ScreenResolution::s_1280_720, false, true, true, false, 60, 1, 4 };
+ApplicationOptions options;
+options.window_class_name = L"MyGameWindowClass";
+options.window_title = L"My game";
+options.resolution = ScreenResolution::s_1280_720;
+options.fullscreen = false;
+options.visible = true;
+options.cursor_visible = true;
+options.cursor_confined = false;
+options.target_fps = 60;
+options.min_threads = 1;
+options.max_threads = 4;
```

This preserves the old fields' values and leaves the new members at their
defaults. Set `options.client_size` or `options.vsync` by name when the game
wants to select them. The template's source already uses this pattern and
needs no executable change.

## The font, and its licence

`content/fonts/jetbrains_mono_bold_16.spritefont` is the template's only font:
an atlas of the 95 printable ASCII characters, rendered at 16 points from
JetBrains Mono Bold. JetBrains Mono is licensed under the SIL Open Font
License 1.1, and `content/fonts/OFL.txt`, beside the atlas, is that licence
with the font's copyright line at its top. Your game may ship the atlas, sold
or not, provided `OFL.txt` goes with every copy of it and the font is not sold
by itself. The atlas stays under the OFL rather than your game's licence, and
[NOTICE](https://github.com/matt439/Labrador/blob/master/NOTICE) records it with the repository's other third-party
terms. `CMakeLists.txt` copies the whole `content/fonts` folder beside the
executable, and the browser build embeds it, so the licence travels with the
atlas with nothing more to do. The collision, components, local_multiplayer
and audio samples load the atlas from here, and LineSweeper carries a copy.

### How the atlas was built

| | |
|---|---|
| Font | JetBrains Mono 2.304, `fonts/ttf/JetBrainsMono-Bold.ttf` from `JetBrainsMono-2.304.zip` in [its release](https://github.com/JetBrains/JetBrainsMono/releases/tag/v2.304) |
| `JetBrainsMono-2.304.zip` | sha256 `6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf` |
| `JetBrainsMono-Bold.ttf` | 277,828 bytes, sha256 `5590990c82e097397517f275f430af4546e1c45cff408bde4255dad142479dcb` |
| `OFL.txt`, from the same zip | 4,399 bytes, sha256 `30f0c136e3c88e422d0791acd97238870f9054a9729bc34cf2ff0d4ed8cac4ad` |
| Settings | `MakeSpriteFont`'s, from the DirectX Tool Kit `may2026` release, below |
| The atlas | 24,584 bytes, sha256 `4eed8bab40cd7c21856e9da166a42a956a63910c57051145571f13d25e7b95b1`: 95 glyphs, a line spacing of 28.16 pixels, a 128x168 BC2 texture, and every glyph steps the pen 13 pixels |

With `JetBrainsMono-Bold.ttf` installed, from this folder:

```bat
MakeSpriteFont "JetBrains Mono" content\fonts\jetbrains_mono_bold_16.spritefont /FontSize:16 /FontStyle:Bold
```

The bytes in this folder were written by `MakeSpriteFont` built from its
`may2026` source with one line changed: the font is loaded from
`JetBrainsMono-Bold.ttf` through a GDI+ private font collection rather than
found by name among the installed fonts, so nothing was installed to build it.
The same build, given Courier New Bold both ways, by name and from its file,
writes the Courier atlas this template carried before byte for byte, so the
command above, with the font installed, writes the checksum in the table.

### Using another font

You can load a `.ttf` font directly with the `truetype_font` manifest asset
kind (no offline atlas tool required), or install a font you may redistribute
and build a `.spritefont` atlas with
[MakeSpriteFont](https://github.com/microsoft/DirectXTK/wiki/MakeSpriteFont),
from this folder:

```bat
MakeSpriteFont "Your Font" content\fonts\your_font_16.spritefont /FontSize:16
```

Then change `jetbrains_mono_bold_16` to the new name in `content/manifest.json`,
in the `font_name` constant in `states/hello_state.cpp` and
`states/confirm_state.cpp`, and in the `.spritefont`
path the browser build lists in `CMakeLists.txt`. Delete the old atlas and its
`OFL.txt`, and put the new font's licence beside its atlas if the licence asks
to travel with it. The
[sprites and text guide](https://labradorengine.com/docs/guides/sprites-and-text/#making-textures-and-fonts)
says where to get the tool and what its output holds.
