# Security policy

## Supported revisions

The latest tag and `master` are supported; a fix ships as a new tag from
`master`, never as a patch to an old tag. Nothing older than the latest tag
receives fixes.

Before reporting, check that the problem is still present on current `master`
rather than only on a revision your project pins.

Dependency vulnerability alerts are enabled for this repository. Automatic
Dependabot security updates remain disabled, and no automatic dependency-update
pull-request or merging policy is selected. The
[dependency procedure](docs/ops/dependency-updates.md) owns reviewed changes;
[the dated Action/settings audit](docs/ops/action-runtime-updates.md) records the
source and validation boundaries. Alerts do not cover every vendored or
unsupported package source and are not evidence that the project is free of
vulnerabilities.

The [website dependency triage](docs/website/dependency-triage.md) records the
current npm repair and the separate host-runtime and immutable-archive
follow-ups. Local validation does not establish that unpublished changes are
running on the public site.

## Reporting a vulnerability

Report it privately through GitHub's private vulnerability reporting: the
**Security** tab of [matt439/Labrador](https://github.com/matt439/Labrador),
then **Report a vulnerability**, which opens
<https://github.com/matt439/Labrador/security/advisories/new>. Do not open a
public issue for it.

Say which revision you tested, which file or input triggers it, and what
happens. A file that reproduces it is the most useful thing you can attach.

One person maintains this project, and no response time is promised. A
confirmed report is fixed on `master` and disclosed through a GitHub security
advisory once the fix has landed.

## What input the engine trusts

**Content files are trusted input.** The engine reads `.dds` and `.png`
textures, `.spritefont` and `.ttf`/`.otf`/`.ttc` fonts, `.xwb` wave banks,
PCM `.wav` files, Ogg Vorbis `.ogg` streams, an asset manifest
(`manifest.json`) and the sprite-sheet, sound-bank, and TrueType font JSON a
manifest names. It reads them to turn a mistake in content a developer made
into a clear error, not to defend a process against a file written to attack
it. If your game loads content from somewhere you do not control - mods, user
levels, files fetched at run time - you are relying on parsers that have not
been tested against hostile input, and you should treat that content as you
would untrusted code.

What the readers do, and what the tree has tests for:

- **A malformed file is a throw at load that names the file.** The binary
  readers (`.dds`, `.png`, `.spritefont`, `.ttf`/`.otf`/`.ttc`, `.xwb` and
  `.wav`) throw `std::out_of_range` naming the path when there is no file
  there, and every reader throws `std::runtime_error` naming the path and what
  is wrong with it otherwise, including the JSON reader for a file it cannot
  open (PHILOSOPHY T6). The tests in `tests/core/byte_reader_tests.cpp`,
  `tests/render/dds_file_tests.cpp`, `tests/render/png_file_tests.cpp`,
  `tests/render/sprite_font_file_tests.cpp`,
  `tests/render/truetype_font_file_tests.cpp`, `tests/audio/xwb_file_tests.cpp`,
  `tests/audio/wav_file_tests.cpp`, `tests/audio/ogg_vorbis_tests.cpp`,
  `tests/audio/music_stream_tests.cpp`,
  `tests/assets/json_tests.cpp` and `tests/assets/asset_manifest_loader_tests.cpp`
  feed the readers missing, truncated, mislabelled and inconsistent files and
  check that each is refused, and some of them that the message names the file
  or the entry.
- **The `.dds`, `.spritefont` and `.xwb` readers cannot read past the end of
  the file.** The `.dds` and `.spritefont` readers read through
  `engine/core/byte_reader.h`, which checks every read against the bytes that
  are left, and the `.xwb` reader checks each region its header points at
  against the file's size before reading any of it. A count read from a file
  is checked against the bytes that have to hold it before a container is
  sized from it. Image dimensions, row strides and accumulated offsets are
  checked for overflow, and a `.dds` that claims more mip levels than its
  dimensions allow is refused.
- **A `.png` is decoded by lodepng, not by engine code.** The engine hands the
  library the file's bytes and their length, and how it reads within them is
  the library's, a dependency named in `vcpkg.json`. What
  `engine/render/png_file.cpp` adds is checked on both sides of the decode: a
  header giving either side as zero or above 16384 pixels is refused before
  any pixel is decoded, text and unknown ancillary chunks are disabled,
  `max_icc_size` is capped at 256 KiB, `zlibsettings.max_output_size` is
  bounded to the inspected scanline byte budget, and the decoded picture must
  be the size its header gave.
- **TrueType/OpenType fonts and Ogg Vorbis streams use `stb_truetype` and
  `stb_vorbis`**, vendored via `vcpkg.json` (`stb`).
  `engine/render/truetype_font_file.cpp` validates SFNT/TTC headers, table
  extents, `hmtx`/`loca`/`glyf`/`cmap` bounds, `padding` (1..64),
  `max_atlas_side` (64..16384), and BMP `stand_in` before invoking
  `stb_truetype` and packing the atlas.
- **`.xwb` banks are bounds-checked per entry** - each entry's play region must
  lie inside the bank's wave data, its channel count must be 1 or 2, its loop
  inside the wave, MS-ADPCM arithmetic checks for overflow, and cumulative
  decoded PCM per bank is capped at 256 MiB. The MS-ADPCM decoder's step is
  clamped so a corrupt block cannot overflow it.
- **PCM `.wav` chunks are checked before decoding.** RIFF and chunk sizes,
  padding, format arithmetic, nonempty whole frames and the optional `smpl`
  loop are checked against the file and portable audio limits. Unsupported
  encodings and duplicate format/data/sampler chunks fail by name.
- **JSON reads are checked.** `engine/assets/json.h` wraps rapidjson so that a
  missing key or a value of the wrong type is a throw naming the file and where
  in it, rather than an assertion that a Release build has disabled.
  Identifiers and paths with an embedded NUL are refused. The parse is
  iterative, so nesting depth is bounded by memory and not by the stack: a
  test parses 100000 nested brackets, and the same number left unclosed is a
  parse error naming the file.

An opt-in native-null MSVC AddressSanitizer configuration (`x64-debug-null-asan`)
instruments the engine, tests, lodepng, and the source-built SDL3 dependency
(with header-only doctest, stb, and vendored rapidjson compiled inside
instrumented translation units). It retains the parser tests and
allocation-failure regressions; a separate probe requires actual heap and
container-overflow reports. Its scope, local qualification, hosted scheduled
run, and allocator limitations are in
[the sanitizer record](docs/verification/asan.md). A passing run checks only
the paths those tests execute; it does not establish that a reader is safe on
every input.

What the readers do not do:

- **There is no fuzzing or UndefinedBehaviorSanitizer configuration.** The
  tests above are hand-written cases, not a search for inputs nobody thought
  of. The native AddressSanitizer lane supplies neither fuzzing nor race,
  leak or undefined-behaviour coverage.
- **Format limits do not impose a memory budget.** Every reader loads the whole
  file into memory, whatever its size; the binary readers refuse only a file
  longer than the build can address, which matters to a 32-bit browser build.
  The PCM WAV reader checks RIFF/chunk extents and decoded API count limits,
  but the complete file and decoded samples coexist during loading; unsigned
  PCM8 doubles its payload bytes when expanded to signed PCM16. Backend-owned
  playback storage and caller copies add their documented costs. These are
  format/API bounds, not a per-file memory budget.
  A `.png` is refused above 16384 pixels a side, which still allows a decode of
  one gibibyte from a much smaller file. A `.dds` or a `.spritefont` cannot ask
  its reader for more than it holds, because its pixels must all be in the
  file; on a GL context without S3TC the backend then decodes block-compressed
  pixels itself, to four times their bytes for BC2 and BC3 and eight for BC1
  (`engine/render/block_decode.h`). An `.xwb`
  is decoded to 16-bit samples at load, which is about four times the file's
  size for MS-ADPCM, and nothing stops two entries naming the same wave data,
  so a small bank can describe a much larger decode. A JSON document's parsed
  form, its nesting included, is limited only by memory.
- **A manifest can name any file the process can read** that has the
  extension its kind adds. Each entry's `directory` and `name` are joined, with
  that extension, into a path that is opened as written; nothing confines it to
  a content folder, an absolute `directory` is taken as one, and `..` is not
  refused.
- **A glyph rectangle is not checked against its atlas**, nor a sprite-sheet
  frame against its texture. Either draws whatever the texture sampler returns
  for coordinates outside the image.
- **Both native (SDL3) and browser (Web Audio) backends decode `.xwb` banks
  through the engine's reader (`engine/audio/xwb_file.cpp`)**, so the checks
  above apply to every audio backend that plays `.xwb` banks. Textures are read
  by the engine's readers on every backend, a `.png` through lodepng, and then
  handed to the graphics driver, whose own handling of them is outside this
  repository.

## Scope

This policy covers the code in this repository: `engine/`, `samples/`,
`tools/`, `tests/`, `bench/` and the website source in `website/`. A
vulnerability in a dependency (see `vcpkg.json` and `external/`) is best
reported upstream; report it here as well if the way the engine uses it is
what makes it exploitable.
