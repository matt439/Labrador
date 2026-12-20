# LineSweeperCapture

Exact, repeatable PNG images of the LineSweeper sample, made for the website.
It replays a checked-in script through the sample's own rules and draws the
frames the script names with the sample's own presentation on a real device.
It then reads each frame back with `Renderer::read_back_buffer`. Nothing in it
reads a clock, a key or a pad, so the same script, build and device give the
same bytes.

## Why it works this way

The tool does not drive the running sample by posting key messages. That was
tried, and the input stopped registering partway through a run
(`docs/website/inventory.md`, *Media*). It is also
the wrong dependency: what a posted key does depends on which frames the window
had the keyboard. The sample's rules are a library that links nothing
(`samples/linesweeper/README.md`, *The rules are a static library that links
nothing*), so a match is the bytes handed to `tick()`. The presentation only
reads the match.

So the tool owns the `World` and assembles the scene `PlayState::init` builds.
That means the board, the particle field, the top-out banner and the two hint
labels, registered in the same order, the way `bench/linesweeper_frame_bench.cpp`
already does. `PlayState` adds its touch controls last, and the tool leaves them
out on purpose: they draw nothing until a finger is seen, and these are desktop
frames. The hint labels' text and places come from
`samples/linesweeper/presentation/hints.h`, which `PlayState` draws from too,
and the asset names from `assets.h` beside it. The pause screen is
the sample's own `PauseState`, built once and drawn over the frame. It needs
only the shell's services, so the tool constructs an `Application`, initialises
it on a hidden window, loads the sample's manifest and never calls `run()`.

Every tick, the scene is updated once with a fixed `dt` of 1/60 s, exactly as
`PlayState::update` does at the sample's pinned 60 ticks a second. The particle
field draws from its own counter-based random stream, which starts at zero, so
the sparks repeat as exactly as the match does.

## Building and running

The tool needs a device, so it is not a ctest entry. It is built in every
Windows preset with a rasterising backend. The `-null` presets do not build it
at all, because the null backend refuses `read_back_buffer`, and neither do the
`wasm-*` presets, because the root `CMakeLists.txt` adds it on Windows only.
Use the D3D11 Release build for the website's images:

```
cmake --preset x64-release
cmake --build --preset x64-release --target LineSweeperCapture
out\build\x64-release\tools\linesweeper_capture\LineSweeperCapture.exe website\src\assets\captures
```

```
LineSweeperCapture <output-directory> [<script>] [--sequence] [--palette <name>]
```

The output directory is created if it is missing. The script defaults to
[website.txt](website.txt) in this folder, read from the source tree rather
than from a copy. An edit to it takes effect on the next run with no rebuild.
The tool prints the device it drew on and the palette, then one line per
capture: the tick, the score, lines, level and the number of live particles. It
exits non-zero with a message naming the script line when anything is not as
the script says.

`--palette` draws the pieces, the sparks and the pause menu's COLOURS row in
`standard` (the default), `protan`, `deutan` or `tritan`
([palette.h](../../samples/linesweeper/presentation/palette.h)). The match is
the same in every palette, so the printed tick, score and lines are too. Either
flag may come anywhere on the command line. Captures in
the three colour-vision palettes are for review and for the flash check, not for
the website.

The images are 1280x720, the size the sample asks for on desktop and in the
browser. The tool refuses to run if the back buffer is any other size.

### Footage

`--sequence` also writes one PNG after every presentation update to
`<output-directory>/frames/000000.png`, `000001.png`, and so on. Numbering
counts presentation updates rather than the match's tick counter, which stops
at top-out while the particles keep moving. The named `capture` commands still
write their images but add no frames to the sequence; a paused capture is a
still image only.

Use [footage.txt](footage.txt) for the website's complete demonstration:

```powershell
out\build\x64-release\tools\linesweeper_capture\LineSweeperCapture.exe out\website-footage tools\linesweeper_capture\footage.txt --sequence
if ($LASTEXITCODE -eq 0) {
    node website/scripts/encode-footage.mjs out/website-footage/frames
} else {
    throw 'Capture failed; do not encode its partial frames.'
}
```

It follows the placements in `website.txt`, with fourteen ticks between steering
and dropping each piece so the viewer can follow it, and two seconds of
presentation after top-out: 2,095 frames, or 34.917 seconds. The rules still
receive every input and every wait: there is no skipped simulation, edited
board or wall-clock pacing. The website's encoder uses a **60 fps input rate**
to preserve the sample's timing, checks the output frame count and writes its
MP4 to `website/src/assets/footage/`. It needs Node and FFmpeg (`ffmpeg` and
`ffprobe`) on `PATH`; [website/README.md](../../website/README.md) records the
encoding settings and review procedure. These tools are only needed to
regenerate footage, not to build the engine or the website.

The tool refuses an existing nonempty `frames` directory before creating a
device. Use a fresh output directory for each run so that an interrupted or
shorter sequence cannot leave stale frames at its end. The source PNGs are
scratch output; only the encoded video belongs in the website.

### The flash check

[flash.txt](flash.txt) is the website's match with nothing waiting between
pieces, so its bursts come as close together as a script can put them, and
five seconds after the top-out so that burst is read to the end. Its
`--sequence` frames are what
[`tools/flash_check/flash_check.mjs`](../flash_check/flash_check.mjs) reads,
and `samples/linesweeper/README.md`, *The bursts against WCAG 2.3.1*, records
the method and the result. The script ends with one `capture`, because the
tool refuses a script that captures nothing.

## The script

One command a line. `#` starts a comment.

| Command | What it does |
|---|---|
| `place <piece> <turns> <column>` | `steer`, then `drop` |
| `steer <piece> <turns> <column>` | Turn the falling piece clockwise `<turns>` times (0-3) from its spawn orientation, then slide it until its leftmost cell is in `<column>` (0-9) |
| `drop` | Hard drop the falling piece |
| `hold <piece>` | Put the falling piece in the hold slot |
| `wait <ticks>` | Let ticks pass with nothing held |
| `capture <file> [paused]` | Draw the current frame and write it to `<output-directory>/<file>`. `paused` draws the pause menu over it |

Pieces are `i j l o s t z`. Every command becomes the bytes `tick()` takes,
one byte a tick. A press is one tick with the button down and the next tick
with it up, which is what a key held for one frame produces. So every turn,
slide step, drop and hold is two ticks, and the sparks move on each of them. Three turns are made as one anticlockwise press. A piece is dealt, when
none is falling, by one tick with nothing held.

`place`, `steer` and `hold` name the piece they expect to be falling, and the
tool checks it. A script that has drifted from the deal fails on the line that
drifted. Otherwise it would quietly draw a different game. The tool also
refuses a slide the well blocks, a piece that locks before it is steered,
a hold of a piece that has just come out of the hold slot, steering, dropping or
holding after the match is over, and
`capture ... paused` over a finished match. The sample never opens its menu
there. `wait` and an ordinary `capture` remain valid after top-out, so its burst
can finish.

### Changing it

Edit [website.txt](website.txt) and run the tool. Its section comments say what
each part of the match is for. To move a capture earlier or later, change the
`wait` before it. A burst's particles are integrated on the tick that threw
them, so `drop` followed by `wait 6` reads back the eighth frame of that
burst. Changing a placement changes the rest of the match, and the tool says
on which line the script stops matching it.

The deal is fixed by the rules' seed (`World::rng`, zero from `World{}`). For
that seed it begins `s i o t z l j, j i s l t z o, l j i z o s t, j l o t i s
z`. Holding a piece changes which piece is falling, not what is dealt.

The current script was found by running the rules with no device: a
throwaway greedy planner placed each piece, and every candidate was checked by
replaying the script through `ScriptedMatch`. `ScriptedMatch` and the script
reader need only the rules library, not the engine, so a short console program
can do the same again.

## Repeatability

The output is meant to be byte-for-byte repeatable on one machine and one
backend. That has been checked on an NVIDIA GeForce RTX 5080. Repeated runs of
the x64-release D3D11 build wrote four files with identical SHA-256 hashes, and
the x64-debug build wrote the same four files. The checked-in images are from
x64-release on D3D11.

The other active native raster backends (GL and Vulkan) were run on the same
machine and write the same bytes as D3D11 for all four images (the retired D3D12
backend also matched historically before its removal in v0.5.0). Two text rows are why that
needed a change to the sample rather than to a backend: the pause menu's
RESTART and the top-out banner are centred by halving a measured width that is
odd, which put them exactly half a pixel off a whole one. At half a pixel every
pixel centre is a texel edge, and which texel the point filter picks there is
the rasteriser's rounding, not anything the engine decides
(`engine/render/renderer.h`, `draw_text`). GL drew those rows differently from
the other two active backends (and the three then-active peer backends historically),
by up to 240 in a channel, and none of them drew them
cleanly: each tore some glyphs along the diagonal between a quad's two
triangles. Both positions are now rounded down to a whole pixel, and
`RenderPixelTests` pins what fractional text that is not half way does draw.

It is not a claim across machines. A regeneration on other hardware may change
some bytes. Look at every image a regeneration changes before committing it.

The PNGs are RGB with no alpha channel. The back buffer's alpha is whatever
the blend left there, and a screenshot is what the display shows.
