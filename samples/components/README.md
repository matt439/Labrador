# Components

Small pieces a game copies into its own tree, rather than links. Each is a
header and a source file, small enough to read in one sitting, with its tests
under `tests/` and the gallery app under `gallery/`. The gallery shows menu rows, two animation previews and a desktop
name field and a keyboard binding row on one screen, plus an internal held-touch
controls page entered with F2 or its separate clickable heading. The gallery
also clips its two animation preview frames with `DrawList::set_clip_rect()`
over `DrawList::draw_rect()` backdrops and demonstrates `JsonWriter` +
`user_save_directory()` persistence with F5 (save) and F9 (load).

| Component | Files | What it is |
| --- | --- | --- |
| Option row | `option_row.h`, `option_row.cpp` | A label and a value picked from a fixed list with left and right: a difficulty, a window mode. Wraps or stops at the ends. |
| Slider | `slider.h`, `slider.cpp` | A label, a bar and a number for an integer in a range: a volume, a sensitivity. Clamps, never wraps. A pointer's x maps to a value for dragging. |
| Text field | `text_field.h`, `text_field.cpp` | A single-line UTF-8 value with an end caret, append/code-point backspace, transactional input batches and explicit confirm/cancel. The page owns focus and keys. |
| Pointer capture | `pointer_capture.h`, `pointer_capture.cpp` | One contact at a time, from the mouse or one finger, followed from press to release or cancellation (paired with `hit_pointer_target` from `engine/ui/pointer_target.h`). |
| Binding capture row | `binding_row.h`, `binding_row.cpp` | A label/value row that emits one physical-key candidate from page-supplied snapshots, waits for held keys to release and cancels on lost keyboard focus. |
| Binding label policy | `binding_label.h`, `binding_label.cpp` | Page-owned UTF-8 conversion, font/width checks and stable-token fallback for an optional platform label. |
| Held touch button | `touch_button.h`, `touch_button.cpp` | One page-supplied contact holds a rectangle, keeps ownership outside it and returns to neutral on end/cancel. |
| Virtual stick | `touch_stick.h`, `touch_stick.cpp` | One page-supplied contact produces a radially bounded vector around a fixed region centre, including while outside it. |
| Nine-slice | `nine_slice.h`, `nine_slice.cpp` | One small image drawn at any size with its corners kept: a panel, a button background, a speech bubble. Nine `draw_sprite` calls and no engine change. |
| Animation preview | `animation_preview.h`, `animation_preview.cpp` | Game-owned elapsed time, looping, one-shot completion and restart over a named animation strip. Drawing reads the current frame without advancing it. |
| Shape outline | `shape_outline.h`, `shape_outline.cpp` | Collision boundaries drawn as ordinary white-texture sprite quads. The collision sample chooses when and which shapes to show. |

## Taking one

1. Copy the component's `.h` and `.cpp` into your game.
2. Change the namespace and the include paths to your game's, and list the
   `.cpp` in your `CMakeLists.txt`.
3. Change anything you like. The copy is yours: nothing here promises to stay
   compatible with it, and nothing in the engine knows it exists.

The tests (`tests/*_tests.cpp`, with their in-memory content helpers and
`tests/test_main.cpp`) come too if you want them, in a test target of the game's that
links the engine, because the components use its widgets and drawing types. The
website's *Copy the components into your game* guide does this for the option
row and the slider as an optional last step, with a `MyGameComponentTests`
target. Widget and timing cases need no window, device or files. The
two touch values also have independent portable tests; [Held touch controls](TOUCH.md)
gives their copy commands, test target, coordinate conversion and routing policy.
They read no device, draw nothing and choose no action binding. The
animation reader case reads the delivered DDS/JSON pair; the build stages it
beside the native test executable or embeds it in the Node module. Native-null
cases also record what the nine-slice, the bar, the slider, the previews and outlines
draw, and load the actual manifest's sprite-sheet entry, without creating a
window or graphics/audio API device.
When both native render and audio backends are null, gallery integration
cases use a hidden window and synthetic input for the real overlay,
shortcuts, pointer rules, text editing and rebinding. They run no Application
loop or API device.
The text field's portable cases use a small in-memory font with ASCII, a
two-byte accent and a three-byte punctuation glyph. Native-null recording
checks the caret after trailing spaces in repeated views. A separate hidden
gallery case checks editing, cancellation, font refusal and queued pointer
release versus Enter/Escape.

## Why these are copied and not linked

PHILOSOPHY's UI section has the rule. A compound widget that every game uses
unchanged is mechanism and belongs in `engine/ui/`; one that every game edits
is policy and belongs to the game (T1). Nobody knows which a new compound is
until a few games have used it. So it starts here, where taking it costs a
copy and changing it costs nothing, and moves into the engine only once every
client is shown to have copied it unchanged.

The option row is the first evidence of that kind. ColourWars wrote its own,
for its settings and debug menus, and this one is the same shape with the
game's styling taken out.

## How a page uses them

A component does not poll input. Which keys mean left is a binding, and
bindings belong to the page. For menu rows, a page:

- adds each row to a `FocusGroup`, which treats it as one target because an
  option row or slider is a `UiContainer`;
- moves the cursor with up and down through the page's row order, using
  `FocusGroup::set_focused`; the bottom Binding and Name rows share a vertical
  band in separate columns, so this gallery chooses reading order explicitly;
- sends left and right to whichever component is focused, through its
  `adjust()`. The gallery finds that component by comparing pointers
  (`GalleryState::adjust_focused`), because the page built every row and
  already holds each one;
- reacts to a change in the callback it handed the constructor.

For a mouse or a touchscreen, the gallery's `update_pointer` adds the rest,
and all of it is page policy rather than a component's:

- `PointerCapture` follows one contact: the first finger down, or the mouse's
  left button when no finger is near. A second finger is ignored, a mouse
  press in the tick a finger lifts or the tick after is ignored, and a
  contact that goes away without being let go - the window lost focus, the
  platform cancelled it - ends cancelled, so nothing completes.
  A mouse click completed between polls becomes a press followed by a release
  next tick at the sampled position, as a short tap does. The page, focus loss
  or capture cancellation can still cancel that pending completion.
- Each row is a band as tall as the row spacing, from just left of the label
  to past the slider's number, and the engine's `hit_pointer_target` finds the first enabled one
  under the point, through the camera the page draws with
  (`Camera::world_position`). A disabled band is passed over.
- A press focuses the row under it, as LineSweeper's pause menu does. On a
  slider's track, or within 20 units of either end, it also starts a drag:
  the slider takes `value_at(x)` through `drag_to`, follows the contact past
  either end of the track and clamps there, and keeps the value it reached
  when the contact ends, however it ends.
- A release completes a click or a tap only over the row that was pressed.
  On an option row's value, the left half steps left and the right half
  right; on its label it only focused. Quit runs its action.
- A tick in which the keys or the pad moved the cursor, changed a row or
  chose one cancels the contact, so the two never both act in one tick.

The page also owns the system/CSS cursor cues: `update_cursor` chooses hand
over an enabled row, text over Name, move while a slider is captured and arrow
otherwise, including when the mouse has no focus. It uses the same camera and
targets as clicking, and changes shape only when its choice changes. This
does not hide the pointer, confine it, focus the canvas or change a component's
input rules. The window restores its borrowed canvas cursor style on closing;
native cursor images follow the system's theme. The browser pointer driver
checks these transitions and release of the style, while hidden-window tests
check requested state and system handle mappings. Neither is a visual or
physical-cursor inspection.

`adjust()` returns whether the value moved, which is the signal a cursor sound
hangs on. Focus colours the label, and the slider's fill as well. The value
keeps a colour of its own, so the player can tell what is selected from what
the cursor is on.

## Desktop text entry

`TextField` keeps a committed UTF-8 `value()` and a UTF-8 `draft()`.
`begin_edit()` starts an edit without changing the committed value. `append()`
accepts an entire valid batch or refuses it without keeping a fitting prefix;
`backspace()` removes one code point at the end. `confirm()` commits and ends
editing; `cancel()` restores the prior value and ends editing. Input commands
on an inactive field do nothing. Repeated begin does not reset a draft.

Limits count code points, not bytes. Width is in unscaled font texels and
reserves the drawn ASCII `|` end caret even while inactive, so opening editing
does not overflow the field. A trailing space advances that caret; measuring
the text alone is not a reliable caret position. The font must contain the
label, value and a caret cell with positive width/height. Conversion through
`widen`, validation and measurement happen on edits/state changes; drawing
only reads the cached wide string and appends nothing.

The field refuses malformed UTF-8, controls/line separators, non-BMP characters,
missing glyphs and length/width overflow. It checks the font's real glyphs,
independently of its stand-in: it never silently accepts a value as question
marks. Matching glyphs still have `Font`'s existing language/layout limits;
there is no shaping, combining-mark placement or bidi support. Backspace is
code-point editing, not grapheme editing, and there is no middle caret,
selection, clipboard, IME-composition API or mobile soft-keyboard promise.

The gallery's field is below the animation previews on the right. It uses the
actual delivered ASCII font, a 12-code-point limit and a 180-texel width budget.
Enter/Space/A or a completed click/tap on Name opens editing; that opening
snapshot is ignored. While editing, R and ordinary letters are text and the
menu's navigation/restart/quit bindings do not run. Escape/B cancels first;
Backspace deletes once per new press and takes precedence over the typed bucket
of that poll. Otherwise command control bytes are removed, the remaining typed
batch is admitted, and Enter/A confirms only if admission succeeds. These
separate keyboard buckets do not claim chronological editing of simultaneous
commands. Holding Backspace does not add repetition.

State deactivation, keyboard focus loss observed by the next update, or a press
outside Name cancels the draft. A pending release cannot reopen an edit ended
by a keyboard command in the same poll. The page owns that policy in
`gallery/gallery_text.cpp`; the component reads no device or focus group. The desktop
browser test feeds real canvas keydown/focus events; it is not an IME or phone
test.

To copy the field, take `text_field.h`, `text_field.cpp` and optionally
`tests/text_field_tests.cpp`. Rewrite their `samples/components/text_field.h` include
to your new path, and add each copied `.cpp` to its game/test target. The tests'
font fixture is inside that test file; no delivered font, window or device is
needed. Gallery integration and null-recorder cases belong to this sample and
are not required for a copied field's portable tests.

The nine-slice is not a row: it has no value and takes no focus, and a page
adds it to a scene before whatever it frames, because a scene draws in the
order things were added.

The animation preview is a value rather than a widget. The gallery owns two
values, steps them once in `update()` and draws them through the scene's const
view overlay, which already has the fitted camera and viewport. They take no
focus and do not change the settings row order.

## Capturing a keyboard binding

The gallery owns two keyboard actions in `gallery/gallery_bindings.h/.cpp`:
restart the animation previews (default token `r`) and reset the example
difficulty (default `d`). It accepts letters and number-row positions only;
menu navigation, confirmation, cancellation, reset and every other key stay
protected. A duplicate is refused without moving either binding. The gamepad
X restart and ordinary menu/quit controls keep their fixed meanings.

`BindingRow` receives current/previous `KeyboardState` values from the page.
It does not poll a keyboard or choose any action, allowed-key set, duplicate
policy or saved-file format. `begin_capture()` waits for an entirely released
snapshot before accepting an edge, so the opener and keys already held cannot
become the new binding. Several new edges in one snapshot are ambiguous and
produce no candidate; every candidate or refusal waits for release again.
The row stays in capture until the page accepts or cancels it, and loses
capture when the supplied keyboard snapshot loses focus.

The page validates candidates through `GalleryBindings::try_bind`, updates
the displayed value only after acceptance, and gives each refusal a status
message. Escape or pad B cancels instead of quitting while capture owns input;
clicking another row cancels before choosing it. A capture-exit tick drops
pending pointer completion and action dispatch, so the key that commits a
binding does not also run it or reopen capture. Name editing owns its input
separately and suppresses the rebound actions while text is being edited.

`tokens()` and `load_tokens()` use the existing exact `key_name`/
`key_from_name` identities. Loading validates the complete pair before
changing anything; a valid pair may swap its two distinct keys. These tokens
are the displayed fallback here, not a claim about the active keyboard
layout. The example saves nothing. A game copies the row and edits the
two-action table and protected-key policy to suit its own screen; none of
these are an engine action map or a controller-rebinding framework.

## Drawing collision-shape outlines

`ShapeOutline` draws `RectangleF`, `RectangleRotated`, `Triangle`, `Quad` and
`Circle` boundaries using a resolved 1x1 white texture. The collision sample
resolves `white_texture_name` once and toggles its overlay with O. Which
objects to show, their colour, thickness and circle quality stay with the game.
Nothing in the engine starts an overlay or changes the collision state.

Copy `shape_outline.h`, `shape_outline.cpp` and `tests/shape_outline_tests.cpp`,
along with `tests/test_main.cpp` if the game's engine-linked test target has no
doctest main. Repoint the `samples/components/` includes and namespace, and
list the sources in the game's CMake files. `tests/shape_outline_null_tests.cpp`
also comes over when that test target selects the null render backend; it
records actual quads with an in-memory white texel, without a device or files.
The game does not link this folder's `ComponentsExample` target.

The `outline_edges` helper writes into caller-owned storage and retains the
shape's finite boundary order. A circle uses the caller's explicit 3..1024
straight chords; its zero radius has no edges. Finite collinear or coincident
polygon points are useful debugging input, so no interior is invented for
them. Drawing skips zero-length edges and checks all derived stroke geometry
before the first draw. A bad tag, nonfinite geometry, invalid radius/count or
nonpositive/nonfinite thickness fails explicitly.

Thickness is in world units. Strokes use butt ends and can overlap at corners;
they inherit the sprite path's whole-pixel destination quantization before
rotation. A camera can make a thin or short stroke disappear. There is no
anti-aliasing, special line join, filled-shape renderer or constant-screen-width
promise. Null recording checks geometry, not rasterization or visual quality.

## Playing an animation strip

Resolve a paired sheet/strip handle with
`RenderResources::resolve_sheet_strip("animation_preview", "pulse_loop")`, then
construct an `AnimationPreview` with that pair and the resources it belongs to.
The resource table must outlive the preview, and the sheet/strip definition
must stay unchanged. Texture reloads preserve the pair; the preview resolves
the sheet again when it draws, without holding a device texture pointer.

`pulse_loop` and `pulse_once` use the same four 16x16 frames at 0.25 seconds per
frame. The loop wraps every second; the one-shot finishes after the last
frame's full duration and holds it. `restart()` returns either to frame zero.
Negative or nonfinite time steps throw before changing the state, even after
completion; zero changes nothing. A step crossing many frames takes bounded
work. Repeated draws, including draws into two views, read the same frame.

The checked-in `content/textures/animation_preview.dds` and adjacent
`animation_preview.json` are one sprite-sheet asset with the same basename.
The manifest lists it once as `sprite_sheet`: the loader reads both the
texture and strip definitions. The original geometric artwork and generator
are MIT-licensed; keep `animation_preview.LICENSE.txt` when copying them.
[The source record](source/README.md) describes the pixels and regeneration
command. No image tool or Python is required to build the checked-in content.

To author only the JSON for a uniform grid, use
[`tools/dev/grid_sheet.py`](../../tools/dev/grid_sheet.py), with explicit image/grid
dimensions, named cells and horizontal strips. The
[grid-sheet instructions](../../docs/features/grid-sheets.md) reproduce this sample's
two strips without regenerating its artwork or changing the runtime schema.

The [Sprites and text guide](https://labradorengine.com/docs/guides/sprites-and-text/#sprites-from-a-sheet)
quotes the named resolution, sample clock and public `frame_rect` draw path.
Timing tests use in-memory sheets, reader tests inspect the checked-in pair,
and native-null cases record frame UVs through the real named loader
route and a texture release/reload. Those checks produce no pixels and do not
establish real device-loss recovery or how the previews look.
The hidden-window native-null case additionally drives GalleryState's clock,
overlay, point filter and R press/hold behavior with the delivered manifest.
A second hidden-window case feeds the gallery synthetic mouse, touch and key
events and checks its pointer rules from the status lines: a click on a label
only chooses, each half of a value steps its way, a release off the pressed
row does nothing, a slider is grabbed on or just before its track and clamps
past its end, a key drops a drag, and a tap on Quit closes the window.

## The gallery

The binding display queries `Keyboard::label` and refreshes its owned wide
text on `label_revision()` or a binding change. It keeps stable tokens in
`GalleryBindings`. The separate Label/token line shows whether the selected
text came from a layout fact or an unavailable/font/width fallback. The
delivered font is ASCII only; an available accented label uses its stable
token. Copy `binding_label.h/.cpp` if taking that page policy, and supply a
font and width that can always show the token.

Native labels are best-effort neutral-state queries of the current thread's
input layout, refreshed on layout change/activation. Browser labels are only
last-observed single Unicode scalars from unmodified canvas key events.
Unseen positions are unavailable. The shell requests neither a layout map
nor Keyboard Lock. Canvas blur, page hiding, a changed observation or an
optional layout notification discard the earlier observations.
Current Chromium has no such notification, so changes may remain undetected
until refocus or a differing observation. This never changes a binding.
The [public label section](https://labradorengine.com/docs/guides/rebinding/#show-best-effort-layout-labels)
states view lifetimes, native dead-key/IME limits and the rendering boundary.

From the repository root in the x64 Native Tools Command Prompt. In a starter
project the repository root is `external\labrador`, and
[Run the samples](https://labradorengine.com/docs/guides/samples/) has every
step with its time, output and failures:

```bat
cmake --preset x64-debug
cmake --build --preset x64-debug --target ComponentsGallery ComponentsTests
.\out\build\x64-debug\samples\components\ComponentsGallery.exe
ctest --preset x64-debug -R "^ComponentsTests$"
```

| Control | Action |
| --- | --- |
| Up, Down, D-pad or left stick | Choose a row |
| Left, Right, D-pad or left stick | Change it |
| Click or tap a row | Choose it; on a value, the left half steps back and the right half on |
| Drag a slider's track | Set it, clamped at either end |
| Enter, Space or gamepad A on Quit | Quit |
| Enter, Space, gamepad A or click/tap on Name | Start desktop text editing |
| Typed text / new Backspace press while editing | Append / remove one end code point |
| Enter/A while editing | Save the accepted draft |
| Escape/B while editing | Cancel and retain the committed value |
| Left/Right on Rebind key | Choose Restart or Reset difficulty |
| Enter, Space, gamepad A or click/tap on Rebind key | Capture a new keyboard position after all held keys release |
| Escape/B during capture | Cancel without changing the binding table |
| Backspace on the idle Rebind key row | Restore R/D defaults |
| Assigned Restart key (default R) or gamepad X outside editing/capture | Restart both animation previews |
| F2 or click/tap Touch controls outside editing/capture | Open the separate held-touch controls page |
| Assigned Reset difficulty key (default D) outside editing/capture | Set the difficulty example to Normal |
| Escape or gamepad B outside editing/capture | Quit |

The Window row offers **Windowed** and **Full screen**, the two modes
Application can request. On Windows, full screen is already borderless; it is
not a third mode. Its callback calls `Application::set_fullscreen`, and both
initialization and every update use `fullscreen()` and `set_index()` to follow
the current report without firing the callback again. A browser can defer or
refuse the request, or leave full screen externally, so the status line says
which mode was requested rather than claiming it has been entered.

Difficulty and the two volume sliders demonstrate callbacks. The gallery
loads no sound bank and their status text does not change playback. The
[Settings and saves guide](https://labradorengine.com/docs/guides/settings-and-saves/#apply-settings-to-the-running-game)
shows the compiling window callback and how a game's copied slider scales a
percentage into the existing sound groups, with wave/effect assignments on its
SoundBank. No settings are saved by this gallery.

`ComponentsTests` includes a real two-choice row following external fullscreen
snapshots without calling its callback. It tests that synchronization recipe,
not GalleryState's polling or a platform fullscreen transition.

It draws its bars from the engine's own white texture, `white_texture_name`,
its panel from `content/textures/panel.dds`, a 16-texel premultiplied frame
with 6-texel corners, its previews from the animation atlas, and its text from
the minimal sample's font, which the
build copies beside it from `../minimal/content/fonts/`. That folder and,
on Windows, the template's DPI awareness declaration
`../minimal/dpi_aware.manifest` are the two paths outside this one the
gallery uses, and the components themselves use none. A copy of the gallery
puts the `.spritefont` in its own `content/fonts/` and points the three lines
of `CMakeLists.txt` that reach into it there, and takes the manifest into its
own folder and repoints its one path, or removes that path from its
`add_executable` call and lets Windows stretch the window on a scaled
display. Under a `wasm-*` preset it is a page, `ComponentsGallery.html`, with
the same content packed into the module.
`ComponentsPageTests` is configured to load the browser build, move a slider
and an option row, restart the previews with R, and quit. Its window-row
adjustment requests full screen. The sequence sends Escape twice because the
browser can consume the first press to leave full screen before the gallery
receives its quit key. The key sequence alone does not establish fullscreen
or animation acceptance; the animated frames, the restart and the window row
are looked at on screen, natively and in a browser.
`ComponentsPointerPageTests` drives the same page with a real mouse and
Chromium's touch emulation through the canvas's CSS box
(`web/pointer_input.mjs`): it drags the music slider from the track's middle
past its end, lets go of a press on another row, taps the left half of the
difficulty's value and checks it stepped once, and taps Quit. It reads each
change from the console line `gallery/main_web.cpp` writes for every status. It also
opens the internal touch page and checks simultaneous emulated contacts,
stable ownership, outside movement, individual cancel, focus loss, resize,
mouse preview and return navigation (`web/touch_controls_input.mjs`). Native-null
fixtures drive the corresponding Application feeds, modal entry guards and
const drawing. [Held touch controls](TOUCH.md) defines the exact release and
cancellation policies and the separate real-hardware acceptance. Emulated
touch is not a touchscreen: a real phone's tap is an open check.

`ComponentsTextPageTests` separately checks desktop Name editing through real
canvas key/focus events, including save/cancel, missing-glyph and length refusal,
outside presses and focus loss. The 2026-11-17 desktop record (`docs/verification/desktop-text-field/2026-11-17/README.md`, *archived at tag `archive/evidence-2026`*)
retains native/browser appearance images, commands and font/input limits.

`ComponentsRebindingPageTests` checks capture through real canvas keyboard and
pointer events: held opener, duplicate/protected refusal, valid rebinding,
cancel/reset, actual canvas blur, and Name's ownership of letters. The native
null gallery cases use synthetic keys and a hidden real window, with no device
or Application loop. Neither route claims a physical keyboard-layout check,
gamepad capture, touchscreen acceptance or saved settings.
It also injects explicit code/character label facts to check display versus
identity, font refusal, modified/composing/dead/unknown input and focus
invalidation. Those are browser-window fixtures, not evidence from a physical
non-US layout. A second qualification run enables the optional layout-event
fixture with `--query layout-events=1`; the normal route leaves Chromium's
unsupported notification explicit.

## What a component is not

It is not an engine API. It is not versioned, and it does not depend on
another component. Once it would need to depend on one, it has grown into a
framework, and it should be split or argued into the engine instead.

A gameplay piece such as a character controller, or a camera that follows,
can only be a component, never engine code. Its rules belong to a genre, and
the engine already supplies the collision, input and views it is built from.
