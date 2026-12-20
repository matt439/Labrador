# Beginner guides: the audit of 2026-10-30 and its work list

This document owns TODO.md's `GUIDE#` rows. It records an audit of every
procedure the website publishes, read as the reader the owner set on
2026-10-30 ([BACKLOG.md, Decisions only the owner can make](../product/BACKLOG.md#decisions-only-the-owner-can-make);
[PERSONAS.md](../product/PERSONAS.md)): someone with very little programming
experience who wants to play around with Labrador. Terminal commands and
manual setup are acceptable, but every procedure has an exhaustive guide:
every command in a copyable block, what the reader will see, how long it
takes, what each failure means and how to recover. Experienced readers skip
the guides. Get Started, after OCA-78's starter ZIP, is the bar.

**Method.** Five readers each took a group of pages (Get Started, content and
assets, gameplay guides, shipping and the web, the front door and samples)
and listed every gap against that bar. A separate reader tried to refute each
blocker and major gap against the page, the components it renders and any
page it links; 86 survived and one was refuted. A completeness pass looked
for procedures nobody covered. Minor gaps were not individually checked.
Nothing was built or run for the audit; what it could not verify is listed
below.

**Verdict.** Only Get Started meets the bar, and its edit, build and run loop
still has holes. Elsewhere the guides read as reference for someone who
already edits C++ and CMake: fragments, "add a line beside the fonts one",
commands run "from the repository root", rarely what the reader will see or
what a failure means. Several assume a Git checkout that the starter ZIP
route does not give. Most of what a beginner would do to play around has no
guide at all.

## Work list

In order of impact on a beginner who wants to play around. Each unit is one
`GUIDE#` row in TODO.md; the findings below give its pages and lines.

1. **`GUIDE#1` Configure inside a starter's `external\labrador`.** Done:
   every desktop sample and the browser build work there without Git; see
   [the engine inside a starter project](#the-engine-inside-a-starter-project).
2. **`GUIDE#2` The edit, build and run loop in Get Started.** Done on
   2026-10-30: Make a first change keeps a copy of `game` first, chains build,
   tests and game with `&&`, shows a real failure and how to read it, and
   puts files back from the copy or the starter ZIP; LNK1168 has a
   Troubleshooting entry; the starter page makes `C:\dev`, links
   Troubleshooting from its build step and says to quit before rebuilding.
   Restoring with a plain `copy` keeps the copy's older time and the build
   does not compile the file again, so the restore boxes give the file the
   current time; Make a first change's *What was checked* records the runs.
3. **`GUIDE#3` Reading a build error.** Done on 2026-10-30: Get Started's
   *Read a build error* annotates a Ninja and cl failure, cascades, a missing
   brace whose cause comes last, an error that starts in the standard
   library, warnings as errors, the linker and clang's form; Troubleshooting's
   *Errors in your own code* has C2001, C2143, C2065/C3861, C2039,
   C2664/C2665, C2660, C1083, C1075, C3668/C2511, C2220 with C4189, C4100,
   C4305 and C4244, LNK2019 and wasm-ld's `undefined symbol`. Every message
   was made on purpose in a starter project with both presets, and C3646
   with C4430 for an unqualified type in a header. Make a first change, the guides
   index and every guide that has the reader change code link it.
4. **`GUIDE#4` Running the samples from a starter project.** Done on
   2026-10-30: the guide *Run the samples* gives the engine's folder for each
   route, the configure, build and test steps with their times, output and
   disk, every sample's path and how to quit it, a one-sample target and the
   test targets' names, LineSweeper's match replays under the null preset, a
   backup and one-file restore before editing a sample, deleting the build
   folder, the wrong-folder and unconfigured-build failures, and a pointer to
   the browser pages, whose serving stays `GUIDE#10`'s. The guides'
   `--smoke-test` lines use `start /wait` and print the exit code, since a
   `WIN32` program does not hold the prompt. Examples, the guides index, collision, audio, local
   multiplayer, run-minimal and five sample READMEs link it; the three guides'
   command boxes start with the starter's `cd`, and LineSweeper's README has a
   build-and-play block. Its *What was checked* records the run.
5. **`GUIDE#5` Content tools and a picture on screen.** Done on 2026-10-30:
   the guides *Install the content tools*, *Put a picture in your game*,
   *Animate a sprite sheet* and *Fonts and text in your game* download the
   three tools to `C:\dev\tools` and run them by full path; convert a PNG,
   with a one-line PowerShell drawing for a reader with none; list it in a
   whole manifest; add the copy, install and `LINK_DEPENDS` lines; draw it
   with a complete header-only `Picture` class and two `HelloState` edits;
   play a strip with a header-only `AnimatedSprite` and draw a still frame
   with the engine's `Visual`; install JetBrains Mono, make a 32-point title
   atlas and one with `é` by `/CharacterRegion`, and read a string table.
   Each page quotes the start-up test's `startup failure:` line and the
   `Sample - startup failure` box, and gives every texconv, MakeSpriteFont,
   manifest, sheet and font message made on purpose; Troubleshooting's
   Content section lists them too. The texconv command in Sprites and text
   gained `--ignore-srgb`: without it texconv linearizes a PNG's sRGB colours
   into the `UNORM` texture and the engine draws them darker. Each page's
   *What was checked* records the runs.
6. **`GUIDE#6` Adding a source file, screen, level or menu.** Done on
   2026-10-30: seven guides take the starter project further. *Add a screen
   to your game* writes a title state, starts the game on it in both entry
   points and goes back to it from the quit question; *Make a title menu*
   turns it into Start and Quit rows with a focus group and direction repeat,
   and a click; *Add a second level* adds a goal box and reads every level's
   goal from a `levels.json` the reader edits without compiling; *Add a rule
   and a test* keeps the greeting in the window with a rule, a doctest file,
   a passing and a failing run and the rules wall's error; *Copy the
   components into your game* copies the option row and slider; *Put
   collision in your game* adds a wall that stops a box; *Save settings in
   your game* writes and reads `%LOCALAPPDATA%\MyGame\settings.json`. Every
   page that adds a game source says it is listed in both of
   `game\CMakeLists.txt`'s lists and quotes the `LNK2019` and wasm-ld
   `undefined symbol` of leaving out each; rules and tests are listed once.
   Each page's steps, output and failures were run in a fresh starter, then
   followed as worded by a second agent in another, and corrected; each
   *What was checked* records the runs. Found on the way: the template's
   `--smoke-test` wraps the first state, so a first state that replaces
   itself without input leaves the wrapper and the test times out (*Add a
   second level* documents the timeout); the starter's error box keeps the
   title `Sample - startup failure`; a game file that keeps a
   `samples/components/` include still builds against the engine's copy,
   because `LabradorEngine` puts the engine root on the include path.
7. **`GUIDE#7` Playing a sound in your own game.** Done on 2026-10-30: the
   guide *Play a sound in your game* copies the audio sample's `tones` bank
   into a starter project with no tools, lists it in the whole manifest or
   as a group added to a longer one, adds the copy, install and
   `LINK_DEPENDS` lines, and plays `ping` on **P** from `HelloState`; starts
   and stops the `drone_loop` effect on **M** and pauses it while the quit
   question is up; then makes a WAV with a one-line PowerShell tone or the
   reader's own, packs it with `xwbtool -f -nc -y`, writes its definition
   and plays it on **Y**. FFmpeg's `winget` install and a conversion cover
   sounds xwbtool refuses. Every `startup failure:` message, including
   `has no wave named`, `Failed to open wave bank`, `is not in this sound
   bank` and `was never loaded` for a bank and an effect, every xwbtool and
   FFmpeg message, and the browser build's compact-entries refusal were made
   on purpose; Troubleshooting gains them and a *No sound, and no error*
   entry. Audio gains the `-y` and its refusal, FFmpeg's install, and
   adpcmencode3's folder and a padding command that keeps the sample rate;
   the audio sample's README gains Python's Store stub, the tools' install
   and the verifier's output; Assets, Ship a Windows release and Settings
   and saves give the exact `LINK_DEPENDS` and install lines and the volume
   slider's prerequisites; placing that slider's lines in a whole state, the
   rest of that minor finding, stays with `GUIDE#12`. The steps, output and failures were run in a
   fresh starter, then followed as worded by a second agent in another and
   corrected, and each corrected step run again in a third. Found on the
   way: the picture, font and animation guides replace the whole manifest,
   so one done after this page drops its `sound_bank` group and the game
   stops with `SoundBank 'tones' was never loaded.`; each of those pages now
   says to add the group back. A review in a fourth starter repeated the
   page's main steps and corrected one quoted JSON offset. The page's *What
   was checked* records the runs: nobody listened, and the output's peak
   level was read instead.
8. **`GUIDE#8` Sharing the game.** Done on 2026-10-31: three guides take the
   starter project to other people. *Send your game to a friend* builds and
   tests `x64-release`, empties and installs `C:\dev\mygame-release` with its
   21 `-- Installing:` lines, checks it with `--smoke-test` and `type
   "%TEMP%\startup.txt"`, zips it with Windows' `tar -a -c -f`, warns that
   Gmail refuses `.exe` and `.dll` even inside a ZIP, and gives the friend's
   steps: **Extract All...**, not running from inside the ZIP, which copies
   out only the program and stops on `DirectXTK.dll was not found`, and
   SmartScreen's *Windows protected your PC* with **More info** and **Run
   anyway**; Smart App Control and antivirus false positives are covered from
   Microsoft's documentation; its second-program section gives the whole
   `CMakePresets.json` with the `x64-release-gl` configure, build and test
   presets, the commands to `MyGame-gl.exe`, and CMake's preset-file errors.
   *Put your project on GitHub* commits a starter project with the engine as
   plain files, renames the branch `main`, makes the account and an empty
   repository, adds the remote, pushes through Git Credential Manager's
   **Connect to GitHub** window, sends later changes, and reads a run on the
   Actions tab, a failed run by step, re-running and build minutes; it quotes
   `src refspec main does not match any`, `remote origin already exists`,
   `Authentication failed`, `Repository not found`, the `(fetch first)`
   rejection and its `--force` recovery for a new repository, a misspelt
   remote and host. *Put your game on the web* links `NOTICE.txt` from
   `shell.html`, saves a `web-release.bat` that builds, tests and bundles
   `wasm-release` with the page named `index.html` and copies it with
   `.nojekyll` to `C:\dev\mygame-web`, checks it served from `C:\dev` at
   `/mygame-web/` as Pages serves it, pushes it to a public `mygame-web`
   repository, turns on Pages from `main` and `/ (root)`, checks the `.wasm`
   type in DevTools and updates it, with GitHub Pages' 404 pages and
   ten-minute caching. GitHub Pages is the one host because the same account
   serves the push and CI steps, it sends `application/wasm`, and a separate
   public repository lets the game's own stay private. Build the release
   folder in *Ship a Windows release* gains the empty, test, zip and `type`
   steps, with `startup.txt` in `%TEMP%`, and the startup box's line in
   `main.cpp`; *Put your game on a web host* shows the notices line and the
   script tag to change; *Check your game in CI* says a plain-files project
   runs it, adds where a run appears and a 40-character name limit, and the
   workflow's checkout comment, which the starter ZIP copies, no longer says
   the engine is a submodule; *Put your project in Git*, *Build for the
   browser*, Make a first change, the guides index and Troubleshooting's new
   *Sharing the game* section link the pages. The steps, output and failures
   were run in a fresh starter made from this tree, then followed as worded by
   a second agent in another starter, who pressed no SmartScreen button; that
   run corrected the install's count to 21 lines, the 0-byte ZIP a misspelt
   `tar -C` folder leaves, the presets file's second error, a `startup.txt`
   that `git add .` recorded, the CI test log's run, a first `wasm-release`
   configure of about five minutes, the sign-in window on the web page's push
   and the two files its script leaves for the game's repository. Each page's
   *What was checked* records the runs and names the account-bound steps
   written from documentation. Found on the way: renaming the page to
   `index.html` is safe, as the bundler's `--file index.html=...` does it and
   the script loads the module from its own folder; a starter committed as
   plain files builds from a clone at a runner's depth; and after scripted
   SmartScreen clicks, Microsoft Defender flagged that build of `MyGame.exe`
   as `Behavior:Win32/DefenseEvasion.A!ml` and blocked it.
9. **`GUIDE#9` Editing and debugging in Visual Studio.** Done on 2026-10-31:
   Get Started's *Debug your game* became *Edit and debug in Visual Studio*,
   at the same address. It starts Visual Studio with `devenv .`, which gives
   the prompt back at once, gives the first-launch sign-in and theme from
   Microsoft's page, closes what the page does not use, quotes the CMake
   output to `CMake generation finished.`, and has the reader choose
   **x64-debug** and **MyGame.exe (game\MyGame.exe)** on the toolbar. It
   opens a file from Solution Explorer or Ctrl+T, where the engine's copy of
   `hello_state.cpp` is listed first and shows `Miscellaneous Files`; builds
   with Ctrl+Shift+B, which saves first; runs with Ctrl+F5; reads a failed
   build in the Output and the Error List, double-clicks a row to the line
   and filters IntelliSense's guesses with **Build Only**; sets a breakpoint
   with F9, says that F5 builds first and that the dot moves to the line the
   statement's code is on, reads Locals with Alt+4, steps with F10, F11 and
   Shift+F11, reads Call Stack, and stops with Shift+F5. *When the game shows
   an error* gives the `Sample - startup failure` box, its title's source
   and the `Exception thrown` line, then ticks C++ Exceptions to stop at the
   throw, finds `HelloState::init() Line 86` in Call Stack and restores the
   default; *When the game closes with no message* makes a null-pointer crash
   and finds it under F5, with exit code `-1073741819` on its own. The page
   ends with the keys and their menus and a failure section. Troubleshooting
   gains *The game closes with no message* and links the page from
   *Running*, `LNK1168` and the `/upstream/emscripten` entry; the guides
   index, Make a first change and Read a build error link it. Every step and
   failure was run in a fresh starter by an agent driving Visual Studio
   Community 2026 18.9.2, then followed as worded by a second agent in
   another starter; that run corrected the **CMake Overview Pages** tab and
   the remote-development strip on a first open, the `Find and Replace` box
   that **Enter** opens in the search box, **Build Only** before reading the
   Error List's first row, the Call Stack's `.dll` and `[External Code]`
   rows and its scrolling, **Restore Defaults**' hover text, a `.vs` folder
   that is not hidden, an empty Output on reopening, the startup item after
   the `wasm-debug` failure, and the exit-code commands, which the page now
   gives in a box. The corrections were checked again in a third starter,
   which found that a crashed game's window and `start /wait` can take from
   seconds to over two minutes while Windows Error Reporting runs. The page's
   *What was checked* says how and what was not seen. Found on the way: Visual Studio's configuration box lists the
   presets alphabetically and shows `wasm-debug` on a project's first open
   while configuring `x64-debug`, saves `wasm-debug`, and on the next open
   configures the browser build and fails, or configures nothing until
   **Project > Configure Cache**, so the page has the reader choose
   **x64-debug** once; a `condition` on the starter's `wasm-*` presets could
   hide them from Visual Studio, at the cost of changing the browser build's
   error without Emscripten, which is `GUIDE#10`'s to weigh. Visual Studio
   2026 supplies its own `VCPKG_ROOT`, so started without vcvars it
   configures the project. The line numbers that Make a first change, Read a
   build error and Troubleshooting quote for `hello_state.cpp` are one higher
   than the template's since `GUIDE#5` removed a line from it: deleting the
   greeting's closing quotation mark now reports line 87, not 88. `OCA-18`,
   a person following the page, stays open.
10. **`GUIDE#10` The browser build for a beginner.** Done on 2026-10-31:
    *Build for the browser* checks `python --version` for 3.10 or later, the
    oldest emsdk accepts, and installs the Python install manager from the Store or `winget` when it is missing; downloads
    emsdk's tag ZIP, 212,350 bytes, with Windows' `curl.exe` and `tar`, so the
    browser build needs no Git, with `git clone` as an aside; quotes `emsdk
    install`'s three downloads, 767,768,043 bytes in about a minute here,
    leaving 2.12 GB, `emsdk activate`'s whole output with a warning against
    `--permanent`, `emsdk_env.bat`'s screenful and its three lines in a
    prompt that has already run it or activate, and `emcc --version`. It
    configures, builds and tests `wasm-debug` and `wasm-release` with their
    output, times, steps and file sizes, warns that a first configure can sit
    for a quarter of an hour at vcpkg's registry fetch or compiler hash, and reads a
    clang failure through *Read a build error*. It serves the build folder
    with Emscripten's own Python by `start "MyGame server" "%EMSDK_PYTHON%"`
    and quotes what the window prints, `200`, `304`, the favicon `404`, the
    directory listing and a harmless `ConnectionResetError`; gives the
    second-prompt alternative; and has the reader reload with Ctrl+F5 after a
    rebuild, because Chrome 156 and Edge 156 kept the old `.js` and `.wasm`
    through F5, a second F5 and opening the address again when the build was
    a day old, re-fetching only `MyGame.html`. *When you add a file* names
    both source lists and `LINK_DEPENDS`. The page runner gains Edge's path, a
    `dir` check and its pass and failure output; the deliberate failure is
    undone by deleting the page and building, since a build with no change
    leaves it. Gathering the release copies the engine's Microsoft licence
    first, with `curl` for an older pin, and quotes the bundler's output and
    its two `ENOENT` failures. *If something fails* has 20 entries, among
    them a port held by another program, which gives `PermissionError:
    [WinError 10013]`, not the `WinError 10048` the finding expected; a second
    Python server on the same port, which starts with no error while the
    first goes on answering; a `start` window that closes at once; and
    `'"%EMSDK_PYTHON%"' is not recognized` or its `start` dialog in a prompt
    without `emsdk_env.bat`. *Run the samples* gains *In a browser*: the
    engine's `wasm-debug` build in `external\labrador`, 296 steps and 32
    tests in about two minutes and 381 MB, served from the samples folder with
    a table of the six addresses and a warning that a **MyGame server** still
    on port 8000 answers instead. Troubleshooting gains five *Browser builds*
    entries; the guides index moves the page among the step-by-step guides;
    Install the tools says the browser build needs no Git; Examples links
    *In a browser*; the collision, local-multiplayer and audio READMEs give
    the serve command, the address and Ctrl+F5. The steps, output and
    failures were run in a fresh starter with Git hidden from `PATH`, then
    followed as worded by a second agent in another starter, and corrected:
    a backspace byte in the collision README's command, the deliberate
    failure's recovery, the samples server's port, the missing `%EMSDK_PYTHON%`
    entry, activate's middle lines, `emsdk_env.bat` after activate, the first
    configure's 297 seconds, `304`, `--accept-source-agreements` on the
    `winget` line, the runner's timeout title and the samples' times; each
    corrected step ran again in a third starter. The pages' *What was
    checked* sections record the runs. `GUIDE#9`'s question was weighed and
    declined: a `condition` on the starter's `wasm-*` presets that hides them
    when `EMSDK` is empty makes `cmake --preset wasm-debug` fail with `Could
    not use disabled preset "wasm-debug"` instead of naming Emscripten,
    hides them from `--list-presets`, still lets build and test presets run
    against an existing folder, and would change the release guide's whole
    presets file, the Visual Studio guide and two Troubleshooting entries,
    while that it stops Visual Studio offering `wasm-debug` was not seen; the
    presets are unchanged. Found on the way: two fresh configures of the
    engine's `wasm-debug` build in the first starter sat idle at `Detecting
    compiler hash for triplet x64-windows` until they were stopped, while
    the same build in the second starter configured in 9 seconds; the cause
    was not found. A review in a fourth starter then reran the ZIP install
    with Git hidden, both builds, the bundler, the page runner, the held port
    and the second server, found that emsdk refuses Python older than 3.10
    where the page had said 3.8, and saw a first configure take 860 seconds
    at `Fetching registry information` before finishing on its own; the
    page, *Run the samples* and Troubleshooting's `EMSDK` entry, which had
    said to delete the half-made folder, were corrected.
11. **`GUIDE#11` Git and engine versions.** Done on 2026-10-31: *Put your
    project in Git* moves the ZIP's engine to `..\labrador-from-zip` with a
    guarded line instead of deleting it, downloads the submodule (19 MB, 3
    seconds here), checks out the release with the standard wording and
    `pathspec`, checks `.gitignore` for `.vs/`, builds and tests before the
    first commit, and deletes the old engine last; one guarded line puts the
    project back as the ZIP made it after a failed download, a wrong release
    or in a project first committed as plain files, whose `already exists in
    the index` it answers with `git rm --cached`. *Save and undo changes with
    Git* is the everyday loop: `git status`, a `git diff` read line by line,
    `git add .` and `git commit -m`, `git log --oneline`, `git restore` of one
    file, of all and of an added file, `git revert --no-edit` with its
    refusal, its `CONFLICT` and `--abort`, `git restore --source`, `git show`
    to a file, the pager and leaving Vim. *Move your engine pin* shows each
    command's real output from `v0.1.0` to `v0.2.0`, avoids the pager with
    `--no-pager` or a file in `%TEMP%`, gives the manifest's merge rules,
    takes one template file with `git show` and `fc`, quotes the checkout and
    its `would be overwritten` refusal, and gains going back before and after
    the commit and a teammate's `git submodule update --init --recursive`.
    *Move a starter project to a newer Labrador* compares the ZIP's version,
    explains `fc`'s blocks on real output, merges a library into the new
    `vcpkg.json`, and sends step 7 and step 9's failures to the new *Update
    your code for a newer Labrador*, whose one-line PowerShell rename, removed
    names finder and `dpi_aware.manifest` copy take a `v0.2.0` game to the
    next release. The template's `.gitignore` lists `.vs/`, held by a test of
    `git check-ignore`, and the template README's list says so. The steps,
    output and failures were run in fresh starters and a `v0.1.0` project,
    then followed as worded by a second agent in its own projects, and
    corrected: Putting it back after step 9's commit, which left
    `.gitmodules` deleted and stopped a second try at step 5, now ends by
    deleting `.git` or by committing the engine as plain files again, and
    step 5 lists that error; step 9 quotes the commit of a project first
    committed as plain files (887 files, 884 deletions); an empty
    `..\labrador-from-zip`; the example commit name left in `git restore
    --source` and `git show`, which leaves an empty file; the engine's
    `(untracked content)`; `migrate`'s wrong-folder `Cannot find path`
    block, its second CMake error and the doubled `using namespace
    labrador;`; move-pin's game run and quit, `git add`'s CRLF warning,
    `git revert`'s `Date:` line and `git pull`'s `From` lines; and
    starter-update's step 2 with no release ZIP, which had sent the reader
    to start again on the Git route, and the `mygame-new` *Going back*
    leaves. Each corrected step ran again in a third set of projects; each
    page's *What was checked* records the runs. Found on the way: four
    configures sat at `Detecting compiler hash`, as `GUIDE#10`'s did, while
    another project on the machine was also configuring with Visual Studio's
    vcpkg: one finished by itself after 19 minutes, and three were stopped
    after 10 to 30 minutes, one of them with the `vcvarsall` that vcpkg
    starts to identify the compiler idle at no CPU, and another while a later
    configure of the other project got past the same line. The same
    configures run again afterwards finished in seconds. The cause was not
    found; Troubleshooting has the symptom. A review then saw the pager and
    Vim on screen, ran *Put your project in Git* and the everyday loop again
    in a fresh `v0.2.0` starter, and added the `###` entry headings of
    releases after `v0.2.0` to move-pin's `findstr` and `ci.yml` to its
    template table.
12. **`GUIDE#12` Small fixes.** Done on 2026-10-31: *Input* gains *Change a
    control in your game*, which moves the greeting with IJKL, makes Q ask to
    quit in `HelloState` and answer no in `ConfirmState`, changes both screens'
    lines and `shell.html`'s, and quotes `Key::Q`'s `C2838` and clang's `no
    member named 'Q'`; the page check needs `--quit-keys KeyQ,Enter`, and times
    out with the old keys. *Test your game* gives the whole `CMakePresets.json`
    with `x64-debug-null`, its build (94 steps in an unchanged starter, 120 to
    150 MB), the missing-comma
    and duplicate-preset errors, the draw test's file and the line its CMake
    block follows, `ctest`'s passing and failing output, and `hold_key.ps1` run
    from `external\labrador` with its picture folder, its seven keys and four
    failures. The script now taps Alt before taking the foreground: run by a
    process whose window was not in front it stopped with `The game is not the
    foreground window`, and with the tap it brought the game forward each time;
    it also takes `-Key Escape`. *Embed the LineSweeper bundle* builds the
    bundle from a clone or a starter's `external\labrador`, copies it to
    `C:\dev\ls-host` because each build empties the build folder, serves
    `host.html` there, and gives `--verify`'s pass, `git rev-parse HEAD` and
    each refusal. `bundle.mjs --verify` checks the commit before `dirty`, so a
    starter's bundle, which records both as unknown, is refused with `commit
    must be a full Git revision` rather than `dirty must be false`; a test
    holds the order, and the port record says so. *Install the tools* gives
    Microsoft's 20 to 50 GB, this desktop's 9.4 GB of Visual Studio, 2.1 GB of
    SDK and 4.2 GB of package cache with five workloads, the finished
    installer, its failures from Microsoft's pages, and Start's **All** list;
    Troubleshooting gains `Could not read presets` for the wrong folder and the
    exact copy block for a content folder. The `hello_state.cpp` line numbers
    in Make a first change, Read a build error and Troubleshooting were made
    again: one lower, the `C1075` case's two and the clang note's included.
    *Settings and saves* puts the volume slider in a whole `init()` after the
    sound and components guides, with its errors and the output's peak level
    at 100, 50 and 0, and gives the starter's IDBFS link options. The minor
    gaps: Get the starter project quotes a failed test and lists every file in
    `game`; Make a first change says to save as UTF-8 and what a failed test
    means; Input has a vibration example and calls a binding table optional;
    Audio gives the starter's `--preload-file` line and the missing `.data`
    file's 404; Sprites and text says point filtering is the default and shows
    linear in `Picture::draw`; Collision says its sample reads pad slot 0;
    Menus links the starter's mouse code; Edit and debug in Visual Studio gives
    Graphics Tools' steps and the warning without them, and marks the symbols
    section skippable; Tick shows `reset_elapsed_time` from a state; Reading
    the C++ in minimal says the guides need none of it; Drawing gives
    Win+Shift+S; Why Labrador and the documentation index match the owner's
    reader and the guides; Examples sends the match replays to Run the samples;
    the README points beginners to Get Started and gives each preset's test
    count. The other minor gaps were closed by `GUIDE#4` to `GUIDE#11`, and
    renaming, window size, background, two players, asking for help and
    matching a page to a version are `GUIDE#13`'s. Left open: saving through
    IDBFS from the starter, the page button and exported function, is not
    walked through, and the null draw test still tests a texture rather than
    the starter's own label. On 2026-11-13 `OCA-76`'s caller-free slice
    walked the first half in a fresh starter's `wasm-debug` page in headless
    Chrome 157: *Save settings in your game*'s steps and *Settings and
    saves*' `persist.js` copy and link options worked as written, but a
    **Space** save was gone after a reload until `Module.flushSave()` ran
    after it, and with `{ autoPersist: true }` on the mount it survived with
    no call; both pages now say so in *What was checked*. The page button
    and exported function are still not walked through. A second agent then followed every new or changed
    procedure as worded in another fresh starter, and the pages were corrected
    for what it found: the pasted `add_sound_group` line is a `C2374` build
    error, and only a second call gives `already added`; the label of a row left
    out of the focus group stays white; the old page check times out after the
    `60 s` its command gives; `GamepadButton::b` sits inside the pads' loop; the
    null build's step count and size; the shorter quit question, now re-centred
    with `286.0f`, measured from screenshots; `hold_key.ps1`'s Escape after the
    quit key changes; and the lines that make and open `host.html`. Each page's
    *What was checked* records the runs. A review in a third fresh starter
    repeated the control change with its screenshots and `Key::Q` error, the
    null presets with the missing-comma error and the draw test,
    `hold_key.ps1` and its three failures, and the starter's `wasm-release`
    bundle; it added the bundle configure's warning, last lines and the error
    without `emsdk_env.bat`, and ctest's last line to two outputs.
13. **`GUIDE#13` Procedures with no guide.** Done on 2026-10-31: six guides
    on the reader's own starter, with no engine API added. *Colours, the
    window and the background* changes the greeting's colour in `init()` and
    `on_resume`, lists the 148 named colours from `colour.h` and a colour from
    three numbers, doubles the text, moves the start point, gives the four
    window sizes, starts full screen and leaves it with Escape and Enter,
    Alt+F4 or Alt+Tab, switches on F11 with `Camera::frame` keeping 16:9 at
    any size, and draws a colour or a picture first because the engine
    clears to black and has no clear colour. *A camera that follows the
    player* adds signposts across a world 4000 pixels wide, a camera in
    `update()` on the point the greeting circles, the hint drawn after the
    world with `Camera::default_camera`, and a stop at the world's edge with
    `std::clamp`; it links `IDEA#4`, which stays an owner decision, as a
    possible future. *Two players in your game* splits the keys into WASD and
    the arrows, gives pad 0 and pad 1 a player each, and then splits the
    window between two cameras. *Rename your game* renames `MyGame` in both
    `CMakeLists.txt` files and `vcpkg.json` with one guarded PowerShell line
    (27 places in a fresh starter), then the window title, the error box and
    the web page by hand, deletes `out`, rebuilds, and lists every `MyGame`
    on other pages; renaming the project's folder gives both `CMakeCache.txt`
    messages and a guarded line for the empty old folder a stale build makes.
    *Which Labrador you have* reads `README.txt`'s `Labrador version:` and
    `Labrador commit:` lines, or `git describe --tags` in a Git project,
    compares the commit with each page's footer, and searches the project's
    own headers with `findstr`. *Ask for help* finds the message first, saves
    the whole output with `> build-log.txt 2>&1`, gives `ver` and the
    compiler's version, and fills the repository's real bug and question
    forms box by box, with `SECURITY.md` for anything harmful; the bug form's
    revision help names the starter's `Labrador commit:` line. The guides
    index, Make a first change, Get Started, Get the starter project,
    Troubleshooting, the API reference index, Drawing, Sprites and text,
    Local multiplayer and Windows release link the pages. Each page's steps,
    output and failures were run in a fresh starter, desktop and `wasm-debug`,
    the rename also on `x64-release`, then followed as worded by a second
    agent in another, and corrected, and the corrected steps were run again
    in a third; each page's *What was checked* records the runs. Found on the
    way: the template's `ConfirmState` lays the quit question out at the
    window's size when it opens and draws into view 0, so a game scaled up to
    full screen draws it off the screen and a split screen clips it to the
    top half; the window and two-players pages fix both in the reader's game.
    A `cmake --build` run in a renamed project folder with the old `out`
    recreates the old folder, empty. The review found that the split screen
    on top of the camera page's world's edge leaves `world_min` and
    `world_max` unused, which builds on Windows and stops the browser build,
    and that the hint's end is spelt with one `)` after the camera page; the
    two-players page now deletes the limits and says so. Make a first change
    links *Which Labrador you have*, as the finding asked.

## The engine inside a starter project

Checked on 2026-10-30 at commit `0690ffc` on the owner's desktop, for
`GUIDE#1`. `starter_zip.py` made `labrador-starter-dev.zip`, Windows' `tar`
extracted it to `C:\dev\g1\mygame`, and every command below ran in
`mygame\external\labrador`, which has no `.git`, from vcvars' environment
with every Git folder removed from `PATH`:

```bat
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --preset x64-debug
```

- The configure finished in 12 seconds. `source_revision.cmake` finds no
  `.git` marker and leaves the engine's revision `unknown` without asking Git.
  vcpkg restored every package from this machine's binary cache; on a machine
  whose cache holds only the starter's own packages, it also builds
  `lodepng`, which the engine's tests need and the starter's manifest does not
  list.
- The build of 326 steps took 26 seconds and all 20 tests passed in 30, the
  Direct3D pixel tests among them. `out\build\x64-debug` takes 1.0 GB.
- All six samples are under `out\build\x64-debug\samples\<sample>\`, with
  their content beside each `.exe`. Started from another folder, the minimal,
  collision, audio and local-multiplayer samples each passed `--smoke-test`
  with exit code 0; LineSweeper and the components gallery, which have no
  smoke test, opened their windows and stayed up until closed.
- Afterwards the starter game's own configure, build and tests in `mygame`
  were unchanged: `ctest -N` listed only `MyGameTests` and
  `MyGameSmokeTests`, and both passed. The engine's `out\` folder inside
  `external\labrador` is not part of the game's build.
- From the same prompt with Emscripten's `emsdk_env.bat` also run, the
  `wasm-debug` preset configured, built and passed all 32 tests in 137
  seconds, the six sample page tests among them; its pages are
  `out\build\wasm-debug\samples\<sample>\<Sample>.html` and the folder takes
  378 MB. Its configure prints three warnings from Emscripten that CMake
  4.3.1 does not support Emscripten shared libraries; the engine builds none.

These are times on a fast desktop, not on the low tier, and Git was hidden
rather than uninstalled. `GUIDE#4` and `GUIDE#7` can rely on this route.

## Not verified by the audit

- The exact text of the CMake messages the units quote, and of compiler and
  linker messages beyond those below. `GUIDE#2` captured C2001 (`newline in string literal` in compiler 19.51,
  not the `newline in constant` the findings guess), C2143, C2059 and LNK1168,
  and that ctest reports a pass on the old program after a failed build.
  `GUIDE#3` captured the compiler and linker errors its pages quote, under
  MSVC 19.51 and Emscripten 6.0.12's clang: leaving out a string's `L` gives
  C2665 starting in `<memory>`, not C2664, when it is a `make_unique`
  argument, and a missing `}` gives C1075 at the outermost unmatched `{`.
  LNK2001 was not produced. Notepad's Ctrl+G opens **Go to line** on
  Windows 11.
  Single-file `tar -xf` from the ZIP works with forward slashes under
  `mygame/` and says `Not found in archive` with backslashes.
  `GUIDE#13` captured CMake's two `CMakeCache.txt` messages in a renamed
  project folder, one from `cmake --preset` and another from `cmake
  --build`, and vcpkg's refusal of a package name with capitals.
- GitHub's issue pages and the rest of `GUIDE#13`'s gaps. *Ask for help*
  follows the repository's own issue forms; the **Get started** and **Submit
  new issue** buttons, attaching a file and its limits, and the notification
  are from GitHub's documentation, and no issue was opened. Copying a
  message box with Ctrl+C, F11 inside a browser, touch and a pad were not
  tried, and `git describe` ran in a clone, not in a starter put in Git.
- The Visual Studio installer. `GUIDE#12` measured an installed Visual Studio
  Community 2026 with five workloads on the owner's desktop and did not run
  the installer, so install time, the finished window and its failures are
  from Microsoft's pages; a second agent measured the same sizes, and
  neither clicked through Start's **All** list. `GUIDE#12` also felt no pad
  vibrate, listened to no effects volume (it read Windows' output peak
  level), played no LineSweeper from `host.html`, and saved nothing across
  a browser reload in the starter. `hold_key.ps1`'s Alt tap brought the
  game forward in all but one of its runs from a window that was not in
  front; that one stopped with the foreground message and passed when run
  again.
- Visual Studio's first-launch dialogs. `GUIDE#9` ran `devenv .` and found
  that a caught exception does not stop the debugger unless C++ Exceptions
  is ticked in Exception Settings, while an access violation does; its
  Visual Studio profiles skipped the sign-in and theme windows, so those
  are still written from Microsoft's documentation, as are the Start
  menu's **Open a local folder**, **File > Exit** and **Update now**,
  none of which was used. `GUIDE#11` opened a starter in Visual Studio
  2026 and found its `.vs` folder at 60 MB, and that with `.vs/` not
  ignored, `git add .` while it is open stops with `Permission denied`.
- Git's pager keys and GitHub's side of a push. `GUIDE#11`'s review saw
  the pager and Vim in a console window: a long `git log` stopped at `:`
  and **q** gave the prompt back; `git commit` without `-m` opened Vim, and
  **Esc**, `:q!`, **Enter** gave `Aborting commit due to empty commit
  message.` The pager's **Space**, **b** and arrow keys were not pressed
  and are from `less`'s manual. Its pushes and a teammate's `git pull`
  went to and from local bare repositories, so GitHub's `From` line in
  move-pin is written from Git's format, not seen.
- `GUIDE#7` found that xwbtool refuses to replace a bank without `-y`,
  with `ERROR: Output file ... already exists, use -y to overwrite!`, and
  that FFmpeg 8.1.2 from `winget` takes about 700 MB; `winget install` itself
  was not run. `GUIDE#5` found that
  MakeSpriteFont stops with `Can't find font` for a family that is not
  installed, finds fonts installed for the user only, and ran with the .NET
  Framework that Windows 11 includes; that all three tools carry Microsoft's
  signature and run from the prompt with a Mark of the Web; and that a
  `/CharacterRegion` for a letter the font lacks still reports it captured,
  storing the font's missing-letter box. Explorer's **Install** menu entry
  was read from the shell's verb list, not clicked.
- Installing Python. `GUIDE#10` found that emsdk's tag ZIP installs and
  activates 6.0.12 with no Git on `PATH`, measured Chrome's and Edge's
  caching of a served page, and that a held port gives `WinError 10013`;
  the machine already had Python, so the install manager's Store and
  `winget` installs, the Store shortcut's `Python was not found` message and
  **Manage app execution aliases** are written from Python's documentation.
  Firefox, Safari, a machine with no connection and the release licence's
  `curl` fallback were not tried, and Ctrl+C in the server's window was not
  pressed.
- Private-repository CI minutes beyond GitHub's billing page. `GUIDE#8`
  found renaming the page to `index.html` safe. OCA-79's
  [first hosted starter run](https://github.com/matt439/labrador-starter-proof/actions/runs/43874327329)
  on 2026-11-16 passed both tests from the unchanged `v0.3.0` release ZIP,
  with the engine committed as plain files. Its first push, public Actions
  summary and job logs replace the earlier stand-in evidence in the guides.
  The repository was created through GitHub CLI with the existing owner
  account; sign-up, the browser repository form, Git Credential Manager's
  sign-in window (its labels read from its source), `Repository not found`,
  the interactive Actions controls, re-running a run, billing, turning on Pages,
  the *pages build and deployment* run, the **Visit site** button, the
  visibility setting, and the game served from GitHub Pages remain unverified.
  The original audit's pushes went to a local stand-in repository; what
  GitHub Pages sends was read from a public Pages site with `curl`.
  SmartScreen and the ZIP dialogs were seen on the
  owner's desktop with a set `Zone.Identifier`, not a real download, and not
  on a clean machine or with Smart App Control on; their buttons were pressed
  by script, not by hand, and the second agent pressed none. Explorer's
  **Send to > Compressed (zipped) folder** was not clicked, and no email was
  sent.
- Every download size and time other than emsdk's, which `GUIDE#10`
  measured on one fast connection, and the engine's submodule, which
  `GUIDE#11` measured at 19 MB in about 3 seconds on the same one.

## Findings

### Blockers and major gaps

Each survived a separate reader's attempt to refute it; severity is the one that reader assigned. Line numbers are as of the audit and drift as pages change.

#### `(no page)`

- **no guide, no line: Draw your own picture in the starter game (change or add a sprite), end to end.** sprites-and-text.mdx and assets.mdx give the texconv command and manifest/CMake rules as reference fragments. There is no single guided walkthrough for the starter project: download texconv.exe and where to put it (PATH or game folder), make game\content\textures, convert hero.png, add a textures group to manifest.json, add the copy_directory_if_different line (and the browser embed list), resolve the texture and draw it in hello_state.cpp, rebuild, see it, plus the errors ('... was never loaded', DX10 header refused, 'texconv is not recognized'). *Fix:* Write 'Put a picture in your game' at the Get Started bar, continuing from Make a first change.
- **no guide, no line: Add a sound to the starter game.** The audio guide explains banks against samples/audio and the sample README regenerates its own bank. No guide takes a beginner from 'I have a .wav' to hearing it in MyGame: getting xwbtool, the exact xwbtool flags (-f -nc required), manifest group, CMake copy line, resolve and play code, the XAudio2 endpoint requirement, and the browser first-gesture rule. *Fix:* Write 'Play a sound in your game' against the starter project with every command and edit, what you hear, and the failures by message.
- **no guide, no line: Add a new screen/state or a second level (new .cpp/.h files).** Nothing tells a beginner how to add a source file to the starter game. MyGame's sources are listed twice in game\CMakeLists.txt (EMSCRIPTEN block and Windows block), rules files go in MyGameRules, includes are written 'game/...', and forgetting the listing gives a linker error (LNK2019) that the troubleshooting page does not cover. concepts/states.mdx explains push/pop but is not a procedure. *Fix:* Write 'Add a screen to your game': create game\states\title_state.h/.cpp from a given template, list it in both blocks, push it from main.cpp, rebuild, and the errors. Add LNK2019 'unresolved external symbol' to troubleshooting.
- **no guide, no line: Add a moving or colliding object of your own to the scene.** Collision and local multiplayer guides explain samples; no guide adds a GameObject (e.g. a box the player bumps into) to the starter's HelloState, nor how to copy a focused sample into the starter project (the READMEs' 'What it borrows from outside this folder' is for experienced readers). *Fix:* A guided 'Add something to bump into' recipe in the starter, reusing collision sample code with exact files and edits.
- **no guide, no line: Read a build error you caused.** first-change.mdx:104 gives one sentence ('a typing slip'). troubleshooting.mdx lists environment errors by message but nothing on reading MSVC output: finding the first 'error C####' line with file(line), that later errors cascade, warnings-as-errors C2220, common beginner errors (C2065 undeclared identifier, C2143 missing ';', C1083, LNK2019/LNK2001, LNK1168 exe still running). Experienced users skip, beginners are stuck. *Fix:* Add a 'Reading a build error' page or troubleshooting section with an annotated real example and a table of the five or six common codes, each with cause and fix.
- **no guide, no line: Undo a change that broke the game (starter route, no Git).** Starter readers have no version control. Nothing tells them to copy the project before experimenting, or how to get one file back (re-extract it from the ZIP with tar to a scratch folder, or make a second project per starter.mdx 'A second project'). starter-to-git is optional and not offered as the undo answer. *Fix:* Add 'Keeping a working copy' to Get Started: an xcopy/robocopy backup box before experiments (excluding out\), and a box that restores one file from the ZIP. Point to Put your project in Git as the longer-term answer.

#### `docs/concepts/states.mdx`

- **no guide, line 114: Add a second screen or level (a new State) and switch to it.** Explains push/pop/transition_to and 'a level is a state that owns a scene' but nowhere shows how to write a new State class from scratch in the starter. Missing: the .h/.cpp templates, the constructor taking Application*, init/update/draw overrides, the scene and end_tick line, the CMake listing, and calling `this->context()->transition_to(std::make_unique<LevelTwoState>(this->app_))` on some condition. This is the most likely 'play around' request. *Fix:* Add a guide, 'Add a second screen or level', with complete level_two_state.h/.cpp, CMake edits for both builds, the trigger in HelloState::update (e.g. press N), rebuild/test/run, what you should see, and the common errors (forgot override const on draw, file not listed -> LNK2019, include path).

#### `docs/get-started/debug-your-game.mdx`

- **no guide, line 136: Editing and building in Visual Studio (Error List, jumping to an error).** The page treats Visual Studio only as a debugger. A beginner who opens the project there will edit and build there (Build > Build All, Ctrl+Shift+B), but no page says where build errors appear (Error List or Output), that double-clicking an error opens the line, or that IntelliSense squiggles are not build errors and can be wrong until configure finishes. *Fix:* Add a short 'Edit and build in Visual Studio' section, or a page, covering: build (menu and key), where the Output and Error List windows are, double-clicking an error to reach the line, running without debugging (Ctrl+F5), and the warning about squiggles.
- **major, line 143: Opening Visual Studio for the first time and opening the folder.** The page never mentions the first launch: the sign-in prompt, which can be skipped with 'Skip this for now', the choice of development settings and theme, or the start window's 'Open a local folder'. `devenv .` was not run when the pages were checked (index.mdx L100-101). The page does not say whether the prompt is free afterwards; devenv.com may keep it attached, which was not verified. *Fix:* Add a numbered first-launch step: what each dialog asks and which answer to give, what the window looks like when the folder is open (Solution Explorer showing CMakeLists.txt, external, game), and whether the command prompt can still be used. Run `devenv .` and record what it does.
- **major, line 149: Selecting the x64-debug preset and the MyGame startup item in Visual Studio.** 'Use Visual Studio's CMake preset support and select x64-debug ... choose MyGame as the startup program. The preset and startup selectors can look different between Visual Studio versions' leaves the beginner to find two toolbar drop-downs they have never seen: the configuration box and the 'Select Startup Item' box beside the green play button. This page has none of the help the Get Started pages give: no description of the UI, no screenshot, and no sign that configuration has finished (Output window, 'Show output from: CMake', 'CMake generation finished'). *Fix:* Describe exactly where each selector is on the toolbar in VS 2022 and VS 2026, ideally with a screenshot. Say what the Output pane prints while CMake configures and when it has finished, and roughly how long it takes on first open. Say what to do if MyGame is missing from the list: read the CMake output, then see Troubleshooting.
- **major, line 174: Setting a breakpoint, stopping at it, inspecting variables and stopping the debugger.** The page assumes knowledge of the IDE. 'Open game\states\hello_state.cpp' does not say how (Solution Explorer's folder view, or Ctrl+T or Ctrl+, to go to a file). It does not say what a breakpoint looks like (a red dot in the margin), what stopping looks like (VS comes to the front, a yellow arrow, the game window freezes or shows 'Not Responding'), where Locals and Watch are (Debug > Windows > Locals, Alt+4), how to step into (F11, which L211 implies but never names) or how to stop debugging (Shift+F5). It also does not say whether F5 builds first, and L155 says to build in the prompt before starting the debugger, which is confusing. *Fix:* Spell out each action with menu path and key: open the file, set the breakpoint, what you see, F10, F11, Shift+F5. Settle the build question: F5 builds MyGame first, so the prompt build is optional, and building in the prompt while debugging fails with LNK1168.
- **major, line 193: Reading a start-up or run-time error (the message box, and an exception under the debugger).** 'read the startup error before investigating the state' never says where it appears. main.cpp catches every std::exception, including those thrown during app.run(), so during play too, and shows a MessageBox titled 'Sample - startup failure' even in the reader's own game. Under the debugger, Visual Studio may instead break with an 'Exception thrown' or 'Exception Unhandled' dialog. The page does not explain the Call Stack window or 'Continue'. This is the debugging a beginner meets most often, for example a misspelt asset name giving '... was never loaded'. *Fix:* Add a section 'When the game shows an error'. It should cover: the message box and its title, which comes from main.cpp's catch and is wrongly 'Sample'; reading its text; finding the text in Troubleshooting; and in Visual Studio, letting the exception break, opening Call Stack, and double-clicking the first frame in game\ to see the line that caused it. Also cover a crash with no message (access violation): run under F5 to see where it happened.

#### `docs/get-started/first-change.mdx`

- **no guide, line 21: Experimenting safely: backing up and undoing a broken edit (starter project, no Git).** The floor reader is told to 'play around', but no page says how to get a file back after breaking it. Starter users have no Git. external\labrador\samples\minimal holds the originals, but their includes say samples/minimal/ where the game's say game/, so copying one back gives an include error. The ZIP is the only clean source, and nothing shows how to extract one file from it. *Fix:* Before step 1, add a box that makes a backup (`xcopy game game-backup /E /I`), with what it prints. Add a 'Getting a file back' section with two boxes: copy one file back from game-backup, and extract one original from the starter ZIP into a scratch folder (`mkdir C:\dev\orig` and `tar -xf C:\dev\labrador-starter-*.zip -C C:\dev\orig mygame/game/states/hello_state.cpp`, then copy it over), with the output of each.
- **major, line 91: Step 4: rebuild, test and run (one box of three lines).** The three lines are pasted together and cmd runs each one even when the one before failed. If the edit broke the build, the error scrolls past, ctest runs, and the old MyGame.exe from Get the starter project starts showing the old greeting. A beginner concludes the edit 'did not work' and never sees the compiler error. The recovery text at L104 assumes they noticed that the build stopped. *Fix:* Put the build in a box of its own and say 'read the last lines before going on: no FAILED and no error'. Or chain the lines with && so that ctest and the game run only after a good build. Add: 'If the game looks unchanged, scroll up: the build failed and you are running the previous program.'
- **major, line 93: Rebuilding while the game from the previous page is still open.** Get the starter project step 8 (starter.mdx L264-265) says the prompt is ready while the game window is open, so many readers leave MyGame running. Relinking then fails with 'LINK : fatal error LNK1168: cannot open ...\MyGame.exe for writing', and the page never says to quit the game first. Neither this page nor Troubleshooting mentions LNK1168 (grep of website/src/content and docs found none). The exact linker wording was taken from MSVC's documented message, not reproduced here. *Fix:* Begin step 4 with: 'Quit the game first (Escape, then Enter), and also stop it in Visual Studio if it is running there.' Add a Troubleshooting entry for LNK1168 that quotes the message, gives the cause (the game or a debugger still has the exe open), and covers recovery: close the window, or run `taskkill /im MyGame.exe`, then build again.
- **major, line 104: Reading and fixing a compiler error after an edit.** The only guidance is one sentence: 'If the build stops with error and a file name and line number'. A beginner has never seen Ninja's failure output: a 'FAILED: game/CMakeFiles/...obj' line, a cl.exe command line several hundred characters long, then 'C:\dev\mygame\game\states\hello_state.cpp(81): error C2001: newline in constant', then 'ninja: build stopped: subcommand failed.' The page does not say which line matters (the first error C/LNK line), how to read file(line), how to go to a line in Notepad (Ctrl+G, Ln in the status bar), or that one slip produces a cascade of later errors to ignore. It shows no example of what its own likely slips produce (a missing quote gives C2001, a missing semicolon gives C2143, a missing L gives a conversion error). Error codes were not reproduced in a build here. *Fix:* Add a 'When the build fails' subsection with a real captured failure from deleting the closing quote. Annotate it: skip the long command line, find the first 'error C' line, read the file and line, open the file with notepad, press Ctrl+G and type the line number, fix it, rebuild. List the three or four errors the page's own edits can cause, with the message for each. Link a full Troubleshooting section on build errors.
- **no guide, line 110: Next things to play with: change the colour, position or size of the text, the window size, add a key, add a picture or a sound.** After three edits, the page sends the reader to C++ concepts and to reference-style guides (sprites-and-text, assets, audio and input are organised by topic, not as steps on the starter project). No page walks the floor reader through the next small changes. These are changing Colour::white to another named colour (no list of names is linked), moving the greeting, choosing another ScreenResolution, adding a key to keyboard_direction, and putting a first picture or sound into the starter game, which also needs new copy lines in game\CMakeLists.txt because game_content copies only manifest.json and fonts. *Fix:* Add a 'More first changes' page in the same format as this one, with one numbered step per change, each giving the exact file, the text to find, the replacement, the rebuild and what you see. Include one end-to-end 'add a picture' walkthrough on the starter project that covers texconv, the manifest entry, the CMake copy line and the draw code.
- **no guide, line 110: Adding a second screen or level (a new .cpp and .h).** No page walks a beginner through adding a new state file. That means creating the .h and .cpp, writing the include from the project root ('game/states/...'), adding the .cpp to add_executable in game\CMakeLists.txt (sources are listed explicitly; leaving it out gives LNK2019), and pushing or switching to the state from HelloState. concepts/states.mdx explains states but has no step-by-step on the starter project. *Fix:* Add a guide 'Add a second screen' that copies confirm_state.h/.cpp to a new name with a find-and-replace box, shows the CMake line to add, the reconfigure and build, and the line in HelloState that opens it, with the LNK2019 symptom if the CMake line is missing.

#### `docs/get-started/prerequisites.mdx`

- **minor, line 48: Step 1: install Visual Studio.** 'it downloads several gigabytes' gives no disk space needed, no expected time, no description of what the installer shows when it has finished, and no failure modes: not enough disk, an install pending a restart, installer errors. This is the most time-consuming step in the whole path and the only one with no 'what you will see'. The workload's size was not measured here. *Fix:* State the free disk needed and a measured download and install time. Describe the finished state (the installer shows 'Installed' and a Launch button; you do not need to launch). Give recovery for the common installer failures: free space and retry, restart and click Modify.

#### `docs/get-started/run-minimal.mdx`

- **minor, line 58: Running LineSweeper locally.** The only page that tells a reader how to run LineSweeperSample.exe is on the Git route ('From the same Labrador folder'). Examples.mdx sends starter readers to read LineSweeper but they cannot run it locally; the LineSweeper README has no desktop build/run section at all (only rules-test commands under x64-debug-null). *Fix:* Cover LineSweeper in the starter-route sample section above (build, exe path, controls table, how to quit through the pause menu) and add a short 'Build and play' section near the top of samples/linesweeper/README.md.

#### `docs/get-started/starter.mdx`

- **minor, line 140: Step 1: cd /d C:\dev when C:\dev was never made.** C:\dev is made only in Install the tools' 'Choose a short folder', which sits after the Steps and after a section the reader is told to skip ('Skip this section if echo %VCPKG_ROOT% printed a folder'). A reader who skips onward misses it. `cd /d C:\dev` then prints 'The system cannot find the path specified.', the prompt stays in its start folder, and the page has no recovery for that message. *Fix:* Make 'Choose a short folder' a numbered step inside the Steps in prerequisites.mdx. Also put `mkdir C:\dev` (harmless if it exists) in starter step 1's box, or add the message and its fix under step 1.
- **major, line 239: Step 6: build, when it fails.** The step defines success ('no line saying FAILED') but gives nothing for failure. Step 5 links Troubleshooting for configure errors, but step 6 does not say what to do if FAILED appears, for example C1083 from a deep folder or an error after a 32-bit prompt. *Fix:* Add: 'If a line says FAILED, find the first line below it with error ... and look it up in Troubleshooting' and link the C1083 and 32-bit prompt entries, as step 5 does.
- **major, line 261: Step 8: playing the game, then going on to the next page.** 'The prompt is ready for the next command as soon as the window opens' invites the reader to leave the game running into Make a first change, where the rebuild then fails with LNK1168 (see first-change). The page does not say to quit before rebuilding. *Fix:* Add: 'Quit the game (Escape, then Enter) before you build again. A running game cannot be overwritten, and the build stops with LNK1168.'
- **no guide, line 274: Running LineSweeper and the other samples from a starter project.** The starter's root CMakeLists builds only the engine library: samples are excluded because Labrador is not the top-level project. Examples > Running them says the samples exist only 'After building Labrador', and that link goes to the Git route. A starter user who wants to play with LineSweeper or the collision, audio or multiplayer samples has no route. Building external\labrador on its own from the ZIP was not verified here; cmake/source_revision.cmake finds Git QUIET, so it may work without Git. *Fix:* Add a guide 'Run the engine's samples from a starter project' with these steps: `cd /d C:\dev\mygame\external\labrador`, `cmake --preset x64-debug`, build, then the six exe paths. Include the time and disk cost (about 1.3 GB). Verify it on a ZIP with Git absent, or state that it needs the Git route.

#### `docs/guides/assets.mdx`

- **major, line 17: Add a texture to the game (manifest, copy, release).** Step 1 says 'your content folder' without giving its path in the starter (game\content). Step 2 shows LineSweeper's manifest rather than the edit to make to the starter's one-group manifest. A beginner adding a second group will miss or double a comma, and a JSON syntax error has no troubleshooting entry. Step 3 / line 44 shows the minimal sample's CMakeLists (sample_content, MinimalSample), but the starter's file uses game_content and MyGame. The exact line to paste is never given, and neither is where it goes or that saving CMakeLists.txt reconfigures on the next build. *Fix:* Show the starter's whole manifest.json after the edit (font group plus `{ "kind": "texture", "directory": "./textures/", "names": ["hero"] }`) for a Ctrl+A/Ctrl+V replace, as your-project does. Show the exact add_custom_command block with game_content, `${CMAKE_CURRENT_SOURCE_DIR}/content/textures` and `$<TARGET_FILE_DIR:MyGame>/textures`, and where in game\CMakeLists.txt to paste it. Then give the build command, the expected output and how to check that out\build\x64-debug\game\textures\hero.dds exists. Add a troubleshooting entry for a manifest JSON parse error.
- **no guide, line 25: Draw an added texture on screen ('refer to it by that name ... Sprites and text covers the drawing').** No page shows how to draw a plain `texture`-kind image in the starter game. TextureObject takes a sprite *sheet* and frame (texture_object.h:38), not a texture. The only draw_sprite examples are fragments: pause_state's draw override and collision's resolve_texture(white_texture_name). Drawing in HelloState::draw goes through scene_->draw(renderer). A beginner would therefore need to write a GameObject subclass with draw(DrawList&) const and bounds(), call resources->resolve_texture("hero") in init(), add the object to the scene, and pass all eight draw_sprite arguments, and nothing shows them how. This is the core 'put my own picture in' procedure. *Fix:* Write a guide 'Put a picture on screen' for the starter. Give a complete game\states\picture.h/.cpp with a Picture : GameObject class holding a TextureHandle and a RectangleF, a draw that calls draw_sprite(texture, RectangleI(0,0,w,h), destination, Colour::white, 0, Vector2F::zero, SpriteFlip::none, 0), and bounds(). Show the line to add it to minimal_sources-equivalent in game/CMakeLists.txt, the lines to add in HelloState::init(), and then build, run and what you will see. Show how to move it from update(). Add a variant that replaces the image: re-run texconv with the same name and rebuild, and copy_directory_if_different updates it.
- **no guide, line 125: Make levels with a custom asset kind (a 'second level').** register_levels is given, but the page does not show where the Registry<Level> lives in the starter's main.cpp, how a state receives it, or the folder, CMake copy and install lines for levels/. It also does not show switching from one level to another. A beginner who wants 'a second level' cannot finish this. *Fix:* Write a complete walkthrough against the starter covering the files to create, the edits to main.cpp and the state constructor, the manifest, the CMake copy and install lines, using a level's width and height in the game, and moving from forest to caves. Then build, run and what you will see.

#### `docs/guides/audio.mdx`

- **blocker, line 14: Build and run the audio sample.** 'From the repository root' assumes a Labrador clone. A starter-ZIP reader has the sample only at C:\dev\mygame\external\labrador\samples\audio, and the starter's own build does not add samples (root CMakeLists: Labrador is not top level). The page does not say to `cd /d C:\dev\mygame\external\labrador` first, that this configures and builds the whole engine plus every sample and test (how long, and how much disk), or that it creates a second out\ folder there. Nor does it say what the window shows, or what happens with no audio output device. *Fix:* Add a starter-route box: `cd /d C:\dev\mygame\external\labrador`, then the three commands. Give the time and output to expect, say what the window shows, and give the path to return to afterwards. Alternatively point to Build Labrador for the Git route. Add a troubleshooting row for 'no sound' (no output device, muted, a -null preset).
- **no guide, line 48: Add a sound to your own game and play it on a key.** The guide never walks this through for the starter, which has no audio at all. A reader must work out these steps alone: make game\content\sounds; write a definition JSON whose waves equal the WAV stems; pack it with xwbtool; add a sound_bank group to the manifest; add a CMake copy line for sounds to game_content; add install(DIRECTORY content/sounds); add LINK_DEPENDS for the browser build; get the bank with app_->audio_resources()->sound_bank(...) in init(); resolve a wave handle; call play_wave when keyboard.pressed(Key::...) in update(). The code is shown only as snippets of the sample's SoundBoard class. The page also does not mention that the starter ZIP already contains a ready bank (external\labrador\samples\audio\content\sounds\tones.xwb and tones.json) that a beginner can copy without any tools. *Fix:* Write a guide 'Play a sound in your game'. Part 1 uses no tools: `mkdir game\content\sounds` and `copy external\labrador\samples\audio\content\sounds\tones.* game\content\sounds`. Give the full manifest after the edit, the exact CMake copy, install and LINK_DEPENDS lines, and complete HelloState code (members, init and update) that plays 'ping' on a key. Then build, run and what you will hear. Part 2 replaces it with your own WAVs through ffmpeg and xwbtool, with the JSON matching the file names.
- **major, line 162: Pack WAVs into a .xwb with XWBTool.** The page gives no tool install (see the content-tools gap) and no folder to run from. The command omits -y, which the README (line 123) uses, so a second run against an existing tones.xwb is likely to fail. Not verified: XWBTool's exact refusal message. The page does not say the output must go into game\content\sounds next to a JSON with the same stem, and gives no expected 'reading ...' output and no error meanings. It does not say what a missing -f produces at load ('Wave bank ... has no wave named ...'). *Fix:* Give the full sequence from C:\dev\mygame with -y and the output in game\content\sounds, and show the expected output. Say the JSON 'waves' entries must be the WAV file names without .wav. List each failure and its message.

#### `docs/guides/collision.mdx`

- **blocker, line 20: Run the collision sample (cmake --preset x64-debug ... CollisionSample.exe).** Says 'From the repository root'. A starter-ZIP reader has no Labrador repository root: their C:\dev\mygame root's presets build only MyGame, so `--target CollisionSample` fails with an unknown-target error. The engine copy is at C:\dev\mygame\external\labrador (assemble.py copies the whole tree including samples/ and CMakePresets.json), but the page never says so. Nothing says that configuring there builds all of Labrador (six samples, tests, benchmarks; build-labrador.mdx gives ~2 min configure, ~1.3 GB out folder), what the output looks like, or how long it takes. No expected output for the build or for the window. I could not verify that a top-level configure inside the starter's external\labrador succeeds (source_revision.cmake tolerates no .git, but I did not run it). *Fix:* Add a 'Where to run this' step: starter users `cd /d C:\dev\mygame\external\labrador`, Git users `cd /d C:\dev\Labrador`. Say this configures the whole engine (time, disk, that it is separate from their game's out folder). Show the expected 'Build files have been written to' and the Ninja '[n/n]' ending, the ctest '100% tests passed' line, and the window. Link troubleshooting for configure failures. Verify the starter route end to end and record the time.
- **major, line 119: Adapt collision into your own game (Verify and adapt it).** The section titled 'adapt' only verifies. There is no procedure for adding a wall and a moving body to the starter: which files to copy (body.h/.cpp, arena.h/.cpp from external\labrador\samples\collision), the include path rewrite from `samples/collision/...` to `game/...`, the namespace, the add_library/add_executable edits, that shapes draw from the engine's white_texture_name, or how to wire step() into HelloState::update. *Fix:* Add 'Put collision in your game' Steps: copy commands for the files, the include edits, before/after CMake lists, the HelloState changes in full, rebuild and run, and what you should see. Or make a smaller one-wall example written for the starter.

#### `docs/guides/index.mdx`

- **major, line 11: Following any guide that runs a sample (collision, audio, local multiplayer, components, testing).** The index says each guide 'shows how a sample in the repository does it', and the guides' run blocks (collision.mdx:20, audio.mdx:14, local-multiplayer.mdx:19) say 'From the repository root'. A starter user has no repository and does not know that external\labrador is the equivalent, or that the code shown is in samples\... rather than their game folder. *Fix:* Add a short 'Before you start' block on the index: where the samples are for each route (C:\dev\Labrador vs C:\dev\mygame\external\labrador), one copyable cd line for each, and that quoted code is in samples\<name> while your own game is in game\. Link it from every guide's Run it section.

#### `docs/guides/input.mdx`

- **major, line 33: Change the game's controls (rebind a key or button).** The page explains held/pressed and quotes keyboard_direction and the quit read from hello_state.cpp, but never walks a change. It does not say to open game\states\hello_state.cpp, find `keyboard_direction`, swap Key::w for Key::i (full before/after), and rebuild and run. It does not link the full list of Key and GamepadButton names (/docs/reference/input/keyboard/ and gamepad), so a beginner cannot know the spelling `Key::space` or `GamepadButton::start`. It does not say the controls line drawn at the bottom of the window must be edited to match, or that confirm_state.cpp has its own B/Escape reads. *Fix:* Add a 'Change a control in your game' Steps section in the first-change.mdx style: notepad command, Ctrl+F target, before/after lines, a second example (quit on Q instead of Escape, which touches both the hello_state quit read and the confirm_state answer), the controls-text line to edit, then the rebuild/test/run block and the typo-error recovery. Link the Key and GamepadButton reference pages.

#### `docs/guides/local-multiplayer.mdx`

- **blocker, line 19: Build, test and run the local multiplayer sample.** Has the same 'from the repository root' assumption as the collision guide. A starter-ZIP reader has no repository root, and no expected output is given for the build, the ctest run or the join screen. The command block also lists `ctest` before the exe without saying what a pass looks like. *Fix:* Use the same 'Where to run this' block as the collision guide (external\labrador for the starter, C:\dev\Labrador for Git), with time, expected output ('100% tests passed ... out of 1') and a capture of the join screen.

#### `docs/guides/menus.mdx`

- **no guide, line 13: Build a menu (e.g. a title screen with Start and Quit) in your own game.** The whole guide reads LineSweeper's pause menu in excerpts. There is no end-to-end example a beginner can type into the starter: a new state class (.h and .cpp in full), its FocusGroup, a DirectionRepeat, UiText rows positioned by hand, adding the files to CMake, and changing main.cpp's first state or pushing it from HelloState. Excerpts using `this->` members of a class the reader cannot see are not followable. *Fix:* Add a 'Make a title menu' guide or section with complete files (title_state.h/.cpp), the CMake edits for both builds, the main.cpp first_state change (and the smoke-test wrapper still working), rebuild/test/run and what you should see, plus common compile errors (missing include, forgot override, not listed in CMake).
- **major, line 41: Copy the option row and slider components into your game.** Says to 'copy into your game and edit' with no steps. Missing: which files (option_row.h/.cpp, slider.h/.cpp, perhaps nine_slice), where they live in the starter (external\labrador\samples\components), the copy commands, editing `#include "samples/components/slider.h"` to a game path, adding the .cpp files to MyGame in game\CMakeLists.txt (both the Windows and EMSCRIPTEN add_executable lists), and the build-and-see step. *Fix:* Add a Steps procedure with `copy` commands from external\labrador\samples\components to game\components, the include line before/after, both CMake list edits shown in full, a minimal construct-and-add snippet in a state, and rebuild/run with a capture.

#### `docs/guides/settings-and-saves.mdx`

- **major, line 123: Save settings to a per-user folder from your game.** Says 'Call write_settings(settings_directory(), 80) when the player applies a setting' but never says to create files in the game (e.g. game\settings.h/.cpp), what goes in the header, where the call goes (which state, which callback), or to add the .cpp to both MyGame add_executable lists. The 'complete example' it links, tools/save_check/settings.cpp, defines `int main()` under __EMSCRIPTEN__ (line 83), so a beginner who copies the whole file gets a duplicate-main link error in the browser build alongside main_web.cpp. The shell32/ole32 CMake line has no before/after showing which branch. *Fix:* Add Steps: create game\settings.h (full declarations) and game\settings.cpp (only settings_directory and write_settings, with a warning not to copy save_check's main/EM_JS parts), add to CMake (before/after of both lists and the target_link_libraries placement in the non-EMSCRIPTEN half), call it from a key press in HelloState with try/catch, then rebuild, run, and open `%LOCALAPPDATA%\MyGame\settings.json` in Notepad to see the result.
- **major, line 128: Load saved settings back at startup.** The read half is prose only. It names engine read_json_file/parse_json (they exist in engine/assets/json.h) but gives no code to read settings.json, check version/volume, and fall back to defaults when the file is missing. The guide also says 'parse with the reader your game chooses', which a beginner cannot act on. A save they cannot load is half a procedure. *Fix:* Add a complete read_settings function using parse_json/JsonValue accessors, with missing-file -> defaults and malformed -> reported error. Show where to call it (before app.run or in init) and how to test it by editing the JSON file by hand.

#### `docs/guides/sprites-and-text.mdx`

- **no guide, line 30: Install texconv / MakeSpriteFont (and XWBTool, audio.mdx:159).** The page links each project's releases page and names the .exe, but gives no download command, no folder to put it in, and nothing about PATH. Every later command is a bare `texconv` / `MakeSpriteFont` / `xwbtool`, so a beginner who saves texconv.exe to Downloads gets `'texconv' is not recognized as an internal or external command` and has no recovery (troubleshooting has no entry). None of the three tools is on PATH even on the owner's machine. Verified: the may2026 releases ship texconv.exe (DirectXTex), MakeSpriteFont.exe and XWBTool.exe (DirectXTK), plus _arm64 variants that a beginner might pick by mistake. Not verified: whether MakeSpriteFont.exe needs a .NET Framework version beyond what Windows 10/11 includes, or whether SmartScreen or Mark-of-the-Web blocks a downloaded exe run from cmd. *Fix:* Add an 'Install the content tools' guide or section with one copyable box: `mkdir C:\dev\tools` and then `curl -L -o C:\dev\tools\texconv.exe https://github.com/microsoft/DirectXTex/releases/download/may2026/texconv.exe` (and the same for MakeSpriteFont.exe and XWBTool.exe from DirectXTK). Add a check (`C:\dev\tools\texconv.exe` with no arguments prints its version banner) and the expected output. Either use full paths in every later command or give `set PATH=C:\dev\tools;%PATH%`, saying it lasts only for this prompt. Say to take the x64 file and not the _arm64 one, and how long the download takes. Add troubleshooting entries for 'is not recognized', for curl 404, and for an exe that is blocked.
- **major, line 39: Convert a PNG to a DDS texture with texconv.** 'Run from your game's folder ... -o content\textures' is ambiguous for the starter project. First-change has the reader in C:\dev\mygame, where the content is game\content. Run from there, the -o folder does not exist and texconv fails. The page says 'the folder must already exist' but gives no mkdir. It does not say where hero.png must be, what texconv prints on success (a 'reading ... writing ...' line), how long it takes, or what its failures mean: a missing input file, a missing output folder, or an existing file without -y. The page uses the name hero only for the texconv step and never shows how to use it afterwards. *Fix:* Give the exact sequence for the starter: `cd /d C:\dev\mygame`, `mkdir game\content\textures`, copy the PNG to C:\dev\mygame\hero.png, then `C:\dev\tools\texconv.exe -f R8G8B8A8_UNORM -m 1 -pmalpha -y -o game\content\textures hero.png`. Show the expected output, then `dir game\content\textures` to confirm hero.dds. List each texconv error with its recovery.
- **major, line 51: Make a font atlas with MakeSpriteFont / switch fonts.** The page does not say how to install a font (right-click the .ttf and choose Install, or Install for all users), how to find its family name (Settings > Fonts), or where to get JetBrains Mono 2.304. The output path content\fonts is wrong when run from C:\dev\mygame, where the folder is game\content\fonts. There is no expected output, no time estimate, and nothing about what happens when the family name is not found. Not verified: whether the tool errors or silently substitutes a default font, and whether it sees fonts installed per user. The switch-fonts steps at lines 79-83 list four edits (manifest, two font_name constants, the LINK_DEPENDS path) with no file paths in starter terms (game\states\hello_state.cpp) and no before/after lines. *Fix:* Give a step list: download and install the font (with a link), find its family name, then `cd /d C:\dev\mygame` and `C:\dev\tools\MakeSpriteFont.exe "Font Name" game\content\fonts\myfont_16.spritefont /FontSize:16`, with the expected output. Then cover each edit as first-change does: notepad, Ctrl+F for the exact text, and the before/after line. After that, build, test, run and what you will see. Add troubleshooting for a font that is not found or a substitute font.
- **major, line 145: Make an atlas with extra characters (/CharacterRegion) for a string table.** The page says to 'use MakeSpriteFont's /CharacterRegion option' but gives no command. A beginner cannot work out the syntax, for example `/CharacterRegion:0x20-0x7e /CharacterRegion:0xe9`, or that the regions must be ASCII plus U+00E9. Not verified against the tool: the exact syntax and the default-character behaviour. *Fix:* Give the full copyable command with both regions, the output name menu_bold_16, and the expected output. Say how to confirm the glyph made it in (can_render, or seeing it on screen).
- **major, line 152: Load text from a string table and draw it.** The guide gives no exact CMake for copying content/strings/ beside the exe, for the install line or for the LINK_DEPENDS line. load_menu_title is quoted from a test file, and the page does not say which game file to paste it into or that the file must be added to the sources list. The `title_` member declaration in hello_state.h is not shown. The draw step says 'in the existing draw code, with the current view's DrawList', but the starter's HelloState::draw has no DrawList (it calls scene_->draw(renderer)), so the reader cannot place it. The page does not say that the font from line 152 must be added to the manifest. *Fix:* Turn it into a numbered walkthrough against the starter. Make the folder and the file with exact contents, saved as UTF-8 (Notepad's Save As > Encoding). Give the exact CMake copy, install and LINK_DEPENDS lines. Paste the helper into hello_state.cpp at a named spot and declare `labrador::Text title_;` in hello_state.h. Show how to draw it, for example as a Label in the scene or through the second argument to scene_->draw, with complete code. Then build, run and what you will see.
- **no guide, line 272: Make a sprite sheet and draw a frame / animate it.** The page gives no tool or method for making the sheet image or measuring frame rectangles. It shows no manifest entry for kind sprite_sheet (components/content/manifest.json has one) and never says that the .dds and .json go in the same directory under the same stem. There is no code to construct and draw a TextureObject in the starter. 'Copyable AnimationPreview' has no copy steps: the files to copy, the edits to its includes from samples/components to game/, the additions to the CMake source list, and how to hook it into a state. *Fix:* Add a walkthrough. Make a sheet in any image editor (frames side by side) and read pixel coordinates from it. Convert it with texconv. Write the JSON with a worked example and show the manifest group. Give a complete GameObject that inherits TextureObject. Copy AnimationPreview with xcopy commands and the include-rewrite command from your-project step 4, then make the CMake edits. Then build, run and what you will see.

#### `docs/guides/starter-to-git.mdx`

- **no guide, line 202: Day-to-day Git: saving a change, seeing what changed, going back.** The page sells Git for 'a history of your changes to go back to', but no page shows the loop after the first commit: git status, git diff, git add and commit for each change, git log --oneline, and git restore <file> to undo a broken edit. Undoing a broken edit is the main reason a floor reader would want Git. *Fix:* Add a 'Using Git day to day' guide with copyable boxes and expected output for: commit after a change, see what changed, undo changes to one file, and look at history. Link it from the end of this page and from first-change.
- **major, line 244: Step 4: delete the engine folder and add it as a submodule.** The box deletes external\labrador before the download. If git submodule add fails (no network, proxy, GitHub down), or if rmdir partly fails because Visual Studio holds a file, the project is left with no engine and no recovery is given. The page also does not give the download size or time: the repository's .git is about 81 MB locally. *Fix:* Rename the folder instead of deleting it (`ren external\labrador labrador-zip`, then `move` it out of the project) and delete it only after step 7 passes. Say the clone downloads about 80 MB and how long that takes. Add recovery: if the clone fails, run `rmdir /s /q external\labrador`, move the old copy back, and `git rm --cached external/labrador` if needed. Tell the reader to close Visual Studio first.
- **major, line 270: Step 6: git add . and first commit after Visual Studio has opened the folder.** The project's .gitignore holds only 'out/' (website/src/walkthrough/gitignore.txt). Opening the folder in Visual Studio, as debug-your-game asks, creates a .vs\ folder of IntelliSense databases, so 'git add .' commits large binary files, or fails on locked files while VS is open. The .vs behaviour is standard Visual Studio Open Folder behaviour and was not reproduced here. *Fix:* Add .vs/ to the template's gitignore.txt and the starter ZIP's .gitignore. Until then, tell the reader to close Visual Studio and add a line `echo .vs/>> .gitignore` before git add. Do the same in your-project.mdx step 8.
- **major, line 293: Putting the repository on GitHub.** 'create an empty repository there and follow the commands GitHub shows under push an existing repository from the command line' leaves everything to infer: making a GitHub account, the new-repository form (not adding a README, licence or .gitignore, which would make the push fail), the commands themselves, the Git Credential Manager browser sign-in window on the first push, and what success and the usual failures (rejected, non-fast-forward; authentication failed) look like. *Fix:* Write it as numbered steps: the account, the form fields and which boxes to leave unticked, the boxes with `git remote add origin https://github.com/<you>/mygame.git` (the line to change held alone) and `git push -u origin HEAD`, the sign-in window, the expected output, and recovery for the two common failures.

#### `docs/guides/starter-update.mdx`

- **major, line 88: Step 6: compare project files with fc and merge differences.** The page never explains fc's output: which '***** file' block is which, how the lines are grouped, and what one line of context around a change looks like. 'open both with Notepad and make your change again in the new one' and 'make the changes the fourth comparison above shows' require hand-merging CMake or JSON from a diff, which this reader has never done. *Fix:* Show a real fc output for a small difference, annotated: the first block is your file, the second is the new one, and these are the changed lines. Walk through one merge example, such as re-adding a vcpkg dependency to the new vcpkg.json. Say that if the reader is unsure, keeping the new file and re-applying only additions they remember is safe.
- **major, line 127: Step 7: make the changes step 4 asked for.** The step is one sentence. The entries the reader is sent to are written for engine developers. Real examples from samples/minimal/README.md: 'Constants are snake_case: Vector2F::zero where the sources spelt Vector2F::ZERO', and 'the sources spell labrador::Vector2F and using namespace labrador; where they spelt mattmath::'. Each needs edits across many files with no commands given. The floor reader cannot do this, and when such an entry exists the update cannot be completed. Entries are also full of internal IDs (SM-56, SM-57), which a beginner cannot tell apart from actions. *Fix:* For every release that has a source-breaking change, publish copyable migration steps for a starter project: a PowerShell find-and-replace box like your-project's include rewrite, with what it prints. Link those from this step. Also tell the reader plainly: 'If an entry needs a change you cannot follow, stay on your release (Going back) and ask in the issue tracker.'
- **major, line 157: Step 9: the new project fails to build.** 'Fix your code there, guided by CHANGES.md, and build again' gives the beginner no route. It does not link a compiler-error guide or point to Going back as the safe exit. *Fix:* Add: 'If the build fails and the message does not match a CHANGES.md entry you understand, go back (the Going back box below) and report it.' Link the build-error section of Troubleshooting.

#### `docs/guides/testing.mdx`

- **major, line 41: Understand the rules wall failure.** Says a call from game\rules into the engine 'fails to link' but never shows the error a beginner will see (LNK2019 / unresolved external symbol naming a labrador:: function in MyGameTests) or what to do about it: move the call into the state and pass the value in. *Fix:* Quote the real linker error text from one deliberate violation and give the recovery: move the engine call into game\states\hello_state.cpp and pass its result as a parameter. Add the same entry to troubleshooting.mdx under Building.
- **blocker, line 60: Add a new rule and a new test file (Adding tests).** The bullets say a new rule 'is listed in MyGameRules' and a new test file 'is listed in MyGameTests'. There is no worked example: no file to create, no full contents of a new rules .cpp/.h, no doctest TEST_CASE skeleton with includes, no exact before/after of the add_library/add_executable lists in game\CMakeLists.txt, no rebuild command, and no sample of passing output (`[doctest] test cases: N | N passed`) or failing output (what a failed CHECK prints and how to find the file:line). A beginner cannot complete this without guessing. AGENTS.md notes an unlisted .cpp is silently absent, which leads to a confusing LNK2019 that the page does not show. *Fix:* Add a Steps walkthrough: create game\rules\score.h/.cpp with full text, add `rules/score.cpp` to MyGameRules (before/after block), create game\tests\score_tests.cpp with full text, add it to MyGameTests (before/after), then `cmake --build --preset x64-debug` and `ctest --preset x64-debug --output-on-failure` with real passing output. Deliberately break a CHECK and show the failure output. Show the LNK2019 'unresolved external symbol' you get when a .cpp is not listed and say how to fix it.
- **major, line 89: Add an x64-debug-null preset to CMakePresets.json.** Gives three JSON fragments to 'add' to configurePresets, buildPresets and testPresets but no full before/after. A beginner editing JSON will miss the comma between objects or paste into the wrong array. CMake's JSON parse error is not described and has no recovery. No time is given for the second configure, which builds all dependencies again in a new tree. *Fix:* Show the complete CMakePresets.json after the edit (it is short), or give each insertion with its surrounding lines and the comma marked. Add what `cmake --preset x64-debug-null` prints on success, the parse-error message for a missing comma and how to fix it, and the expected configure time.
- **major, line 130: Write and run a null-renderer draw test.** The example is complete but tests a synthetic texture, not the reader's game. 'In your game, call your view's draw with these DrawLists' and 'List the view sources under test in this target too, or link your presentation library' are left to infer. The starter has no presentation library, and HelloState draws through its Scene, so a beginner cannot work out which sources to list or how to construct their state headlessly. The CMake block also has no expected output. The example's own correctness is evidenced only by an out/loop-2026-10-28 run copy, which I did not re-run. *Fix:* Either mark this section 'advanced, skip if new' or add a second example that draws the starter's own greeting Label into a null DrawList: which sources to add to MyGameDrawTests (the exact list), the full test file, expected ctest output, and what a failure prints.
- **major, line 302: Drive the game with injected keys (hold_key.ps1).** The command uses `tools\input_drive\hold_key.ps1` and `out\build\x64-release\samples\minimal\MinimalSample.exe` relative to a Labrador checkout. A starter reader in C:\dev\mygame has neither path: the script is at external\labrador\tools\input_drive\hold_key.ps1, the exe at out\build\x64-debug\game\MyGame.exe, and they have never built x64-release. The page does not say what the script prints, that it writes screenshots to out\input-drive, that -Key accepts only Left/Right/Up/Down/Enter/Space (ValidateSet; -Key Escape errors), or what the 'cannot bring window forward' refusal means. 'For a title screen that waits for Enter' refers to a screen the starter does not have. *Fix:* Give the starter-relative command `powershell -ExecutionPolicy Bypass -File external\labrador\tools\input_drive\hold_key.ps1 -Exe out\build\x64-debug\game\MyGame.exe -Key Right`. Say where the before/after PNGs land and how to open them, list the allowed -Key values, and describe each failure (foreground refusal, a ValidateSet error, exe not found).

#### `docs/troubleshooting.mdx`

- **minor, line 191: Running a build command in the wrong folder.** The most common slip after 'Coming back later' is a new prompt that is still in C:\dev or the user folder. cmake --preset then fails because there is no CMakePresets.json there, and the error is something like 'Could not read presets from C:/dev: File not found'. The exact wording was not verified, because cmake is not on PATH in this environment. No entry covers it. *Fix:* Add an entry that quotes the exact message, captured in a prompt, and says: you are not in the project folder; run `cd /d C:\dev\mygame` and check that the prompt ends mygame>.
- **no guide, line 241: Reading compiler and linker errors (no section exists).** The Building section has only path-length, 32-bit, labrador_settings and include-root entries. It has nothing for the errors a beginner's edits produce: C2001 newline in constant, C2143 missing ';', C2065 or C3861 undeclared identifier (a misspelt name), C2664 argument conversion (a missing L), LNK1168 (the game still running), and LNK2019 unresolved external, which is what a new .cpp gives when it is not added to game\CMakeLists.txt (sources are listed explicitly). It also does not explain how to read a Ninja 'FAILED:' block. *Fix:* Add 'Reading a build error' (anatomy of a Ninja failure: find the first error, read file(line), Ctrl+G in Notepad), then one entry per message above with its cause and fix. The LNK2019 entry should show adding a file to add_executable in game\CMakeLists.txt and reconfiguring.
- **no guide, line 241: Read a compiler or linker error after editing game code.** Every code-changing guide in this set ends without error recovery. Troubleshooting's Building section covers warnings, C1083, duplicate labrador_settings and include-not-found, but not the errors a beginner editing hello_state.cpp or adding files will hit: C2065 undeclared identifier (wrong Key name), C2039 not a member, C3668 'override' mismatch, LNK2019/LNK1120 (file not listed in CMakeLists or rules calling the engine), C4100 unused parameter as an error under /WX. *Fix:* Add a 'Reading a build error' guide: how to find the first `error` line in Ninja output, how to read file(line): error CXXXX, and a table of the five or six common codes with cause and fix in Labrador terms. Link it from every guide that asks for a code change.
- **major, line 243: A warning stops the build.** The entry says 'fix the warning rather than turning the setting off' but not how. With /W4 /WX, the experimenting beginner hits a few warnings again and again: C4189 'local variable is initialized but not referenced' after commenting out a line, C4100 'unreferenced parameter', C4244 or C4305 conversions (double literal to float, int to float), and C4456 to C4459 shadowing. Each needs a one-line fix the reader cannot infer. The exact codes for the template's edits were not reproduced here. *Fix:* Turn the entry into a table: warning code, quoted message, what it means in plain words, and the fix (delete the variable or comment out its use too, add f to the number, use static_cast<float>, rename). Say that C2220 'the following warning is treated as an error' always comes with the real warning on the next line.
- **major, line 271: Errors shown while the game runs.** The Running entries quote messages such as '... was never loaded' but never say where they appear. In a starter project they appear in a MessageBox titled 'Sample - startup failure' (main.cpp's catch covers app.run(), so this includes errors in the middle of play). That title confuses a beginner, who did not run a 'Sample', and the problem was not at 'startup'. There is also no entry for the game vanishing with no message, which is a crash. *Fix:* Open the Running section by saying that errors appear in a box titled 'Sample - startup failure', whose title comes from main.cpp and can be changed, and that the text inside is what to look up below. Add 'The game closes with no message': run it under the debugger (link debug-your-game) to see the line.
- **major, line 390: Read a content load error.** The engine's DDS errors have no troubleshooting entries. These are: 'uses the DX10 extended header' (the result of omitting -f); 'is a 32-bit image with channel masks ... neither RGBA nor BGRA'; 'is in fourCC format'; 'is a cube map'. Also missing are 'Asset ... is of kind ..., which nothing registered' (a misspelt kind), 'Wave bank ... has no wave named ...' (xwbtool run without -f, or a json/WAV name mismatch), 'Failed to open wave bank' and 'This font has no glyph for'. The box that shows them is titled 'Sample - startup failure' even in the user's game (main.cpp:153), and no page explains that this message box is where content errors appear. *Fix:* Add a Content troubleshooting entry for each of these messages, giving its cause and the exact command that fixes it (re-run texconv with -f R8G8B8A8_UNORM; repack with xwbtool -f -nc; regenerate the font with /CharacterRegion). In the assets guide, say that load errors appear in a 'startup failure' message box naming the file.

#### `examples.mdx`

- **no guide, line 129: Copying a component (option row, slider, nine-slice, animation preview) into your game.** The page says 'which you copy into your game and change as you like'; components/README.md:16-20 'Taking one' says only 'Change the namespace and the include paths to your game's, and list the .cpp in your CMakeLists.txt'. A beginner does not know which CMakeLists (game\CMakeLists.txt), that MyGame's sources are listed twice (the EMSCRIPTEN block and the Windows block, per website/src/walkthrough/game-CMakeLists.txt), how to rewrite '#include "samples/components/option_row.h"' to 'game/...', whether to keep namespace components, that the nine-slice needs panel.dds plus a manifest entry and a textures copy line, or how to wire it into HelloState. *Fix:* Write a step-by-step guide 'Add a slider to your game' against the starter project: copy commands for the two files, the exact include edits, both CMakeLists lines, the code to add to hello_state.cpp, rebuild commands, what you see, and the typical errors (C1083 include not found, LNK2019 unresolved external when the .cpp is not listed).
- **blocker, line 180: Running the six samples (Running them).** Says 'After building Labrador' (links the Git route) and lists out\build\x64-debug\samples\...exe paths. A reader who took the recommended starter-ZIP route has no such folder: the starter's root CMakeLists adds Labrador as a subdirectory, so samples are behind PROJECT_IS_TOP_LEVEL and are never built. The samples' source IS in the ZIP (starter_zip.py copies every tracked engine file into mygame\external\labrador), but nothing says so or how to build them. Also no build command at all on this page: it gives exe paths only. *Fix:* Add a 'From the starter project' subsection: cd /d C:\dev\mygame\external\labrador, cmake --preset x64-debug, cmake --build --preset x64-debug (expected output, time: a second vcpkg install including lodepng, first configure minutes), then each exe path relative to that folder, with what each window shows and how to quit. State that this build folder is deleted when Move a starter project to a newer Labrador replaces external\labrador. Unverified: I did not run a top-level configure inside an extracted starter ZIP (no .git there; LABRADOR_SOURCE_REVISION should become 'unknown', and the top-level lint checks run), so this route needs a real run before it is published.

#### `guides/browser.mdx`

- **no guide, line 13: Share the game with a friend (browser or Windows) end to end.** No page takes a beginner from 'it runs on my machine' to 'a friend plays it'. browser.mdx, web-host.mdx and windows-release.mdx each cover a piece, and none covers the upload, the link or what the friend sees. *Fix:* Add a short 'Share your game' guide with two tracks: zip and send the Windows release, including the SmartScreen step for the friend, or host the web build on one named free host. Each track should be exhaustive and reuse the boxes above.
- **major, line 36: Install Python for emsdk's first run.** The page gives a python.org link or a winget id, but it does not walk through the python.org installer. That installer's 'Add python.exe to PATH' box is unticked by default (from memory, not checked here, and newer python.org downloads may now be the Python Install Manager). A beginner who clicks through still gets the Store stub. The page also does not show what success looks like. Line 337 admits that this path has never been followed. *Fix:* Make winget the primary command, in a copyable box, with its expected output and how long it takes. For the python.org installer, give each screen and the PATH checkbox. Say that `python --version` must be run in a NEW Native Tools prompt, and show the stub's exact symptom (it prints nothing, or opens the Microsoft Store). Follow the path once on a clean account and record it.
- **major, line 43: Install Emscripten (git clone of emsdk).** The install starts with `git clone https://github.com/emscripten-core/emsdk.git`. Line 28 says emsdk 'needs Git', but the starter-ZIP route tells readers they never need Git (starter.mdx:11, prerequisites.mdx:10-12). A ZIP user gets `'git' is not recognized` and nothing tells them how to recover. Assumes Git; the page gives the ZIP user no equivalent. *Fix:* Add a no-Git path. Download https://github.com/emscripten-core/emsdk/archive/refs/heads/main.zip with curl.exe, extract it with `tar -xf` into C:\dev, and rename emsdk-main to emsdk, all in copyable boxes. Alternatively, point the reader to prerequisites step 2 (install Git, then open a new prompt). Add a 'git is not recognized' recovery line that links troubleshooting#git-is-not-recognized.
- **major, line 50: emsdk install / activate.** The page gives no time, download size or expected output for `emsdk install`, which downloads LLVM, Node and Python (hundreds of MB). It does not show what `emsdk activate` prints, which is a long note about environment variables and `--permanent`. It covers no failure: a network or antivirus failure, or C:\dev\emsdk already existing from an earlier attempt so the clone fails with 'already exists'. The plain `cd C:\dev` also has no `/d`, unlike the bar pages. *Fix:* Add measured time and size, the last success lines (`Done installing tool ...`, `The changes made to environment variables only apply to the currently running shell`), and a warning not to add `--permanent`. Add a recovery for a partial or existing folder: `rmdir /s /q C:\dev\emsdk` and start again. Use `cd /d C:\dev`.
- **major, line 112: Keep the browser build in step when you add code or content.** The EMSCRIPTEN block has its own `add_executable` source list and a `LINK_DEPENDS` list that names manifest.json and the one font file. A beginner who adds a state .cpp (for example, following Menus) adds it to the Windows list only, so the browser build fails with undefined symbols. A beginner who adds or changes a sprite or sound gets no relink, so the page keeps serving the old content. The page says 'Nothing in your game's code changes' and does not warn about either. Sprites-and-text mentions LINK_DEPENDS; this page does not. *Fix:* Add a section, 'When you add a .cpp file or a content file'. Show the two lists to update, with a before/after snippet. Show the wasm-ld `undefined symbol` error and the stale-content symptom, and say that deleting out\build\wasm-debug forces a fresh link.
- **major, line 133: Configure, build and test wasm-debug.** The page gives no time for the first wasm configure or build. The engine compiles from scratch under em++. It does not show success lines for build or configure (the bar pages do), and it gives no first-error lookup apart from the EMSDK one. It does not say that a clang warning-as-error from the user's own code looks different from the MSVC ones the reader has learned. *Fix:* Add measured times, the expected last lines for each of the three commands, and 'if it ends with FAILED, find the first `error:` line'. Link the Browser builds section of troubleshooting. Give one example of a clang -Werror message on user code and how to read it.
- **major, line 242: Serve the page and open it.** The serve section does not say to run from the project root, though the path is relative. It does not show what the server prints. It does not say that the server ties up the prompt, so rebuilding needs a second prompt with vcvars and emsdk_env.bat again. It does not cover port 8000 being in use (WinError 10048). It does not describe the edit-rebuild-refresh loop, or that a browser can keep an old MyGame.wasm, which calls for Ctrl+F5 (cache behaviour not verified). *Fix:* Add `cd /d C:\dev\mygame` first, show the expected 'Serving HTTP on 127.0.0.1 port 8000' line, and give a second-prompt recipe for rebuilding while serving. Add the port-in-use recovery (use 8001) and a 'changed the code? rebuild, then Ctrl+F5' step.

#### `guides/ci.mdx`

- **no guide, line 15: Get the project onto GitHub so Actions runs.** The page assumes Git and GitHub. For a ZIP user it links starter-to-git, which ends with 'create an empty repository there and follow the commands GitHub shows' (starter-to-git.mdx:103). Neither page covers creating a GitHub account, creating the repository (which settings, a short name, no README so the push is not rejected), `git remote add` and `git push -u origin`, or the browser sign-in Git Credential Manager opens on first push. The page also does not say whether a ZIP project with the engine committed as plain files, without a submodule, would also run the workflow. I did not verify this; the checkout would contain the files. *Fix:* Write a 'Put your project on GitHub' guide. Cover the account, New repository with exact choices, copyable `git remote add origin ...`, `git branch -M main` and `git push -u origin main` boxes, the sign-in window, the expected push output and the common failures: rejected because the remote has a README, authentication failed, wrong remote URL.
- **major, line 61: Watch and read a CI run.** The page never tells the reader where the run appears (the Actions tab, the commit's yellow dot, green tick or red cross). It does not say how long the first run takes as an expectation for the reader (the figures are buried in the checked record), how to open a failed step's log and find the first error, how to re-run, or what each likely failure means: empty submodule, path too long, vcvars not found, a test failing on the runner but not locally. The free-minutes limit for private repositories, where Windows runners count at a multiplier, is also missing (not verified here). *Fix:* Add 'See it run' with a screenshot or description of the Actions tab and the expected 2.5 to 4 minutes per run. Show how to expand Configure, Build and Test logs. Add a failure table mapping each message to its cause and fix, and the Re-run jobs button. Note the usage limits with a link to GitHub's billing page.

#### `guides/linesweeper-bundle.mdx`

- **major, line 113: Build the LineSweeper bundle.** 'Build Labrador with wasm-release' comes with no commands, no prompt setup, no time and no expected output. It assumes a Git clone of Labrador (Build Labrador, the Git route). A ZIP user could configure external\labrador on its own, but BUILD.json then records commit `unknown`, because there is no .git. The --verify step at line 261 rejects 'unknown' (bundle.mjs:134-138), so a ZIP user cannot produce a verifiable bundle, and the page does not say so. *Fix:* Give the full box: vcvars prompt, emsdk_env.bat, `cd /d C:\dev\Labrador`, configure, build and an optional ctest for wasm-release, with time and the output folder. State that it needs a Git clone of Labrador and that a starter-ZIP copy cannot pass --verify. Either give ZIP users the clone command or say that verification is for Git checkouts only.
- **major, line 149: Save host.html beside the bundle and serve it.** 'Save this as host.html beside the bundle's files' sends the reader into out\build\wasm-release\web-dist\linesweeper. The bundler empties that folder on every build (bundle.mjs:200, linesweeper_web_dist is an ALL target), so host.html silently disappears. While it is there, `--verify` fails with `unrecorded bundle entry: host.html` (bundle.mjs:177). *Fix:* Tell the reader to copy the six bundle files into a folder of their own (an exact xcopy or robocopy box, e.g. to C:\dev\ls-host), save host.html there, and serve that folder. Give the serve command inline with the path, not just a link. Run --verify on the build folder before copying.

#### `guides/move-pin.mdx`

- **major, line 103: Move the engine pin (Git route).** Every step assumes Git with a submodule. Line 91 correctly sends ZIP users to starter-update, so the ZIP equivalent exists. Within the Git steps: no output is shown for `describe` or `tag --list`. `git show v0.2.0:CHANGES.md` and the diffs in steps 3-4 open a pager, and a beginner is stuck in `less` without knowing to press q. No time is given. *Fix:* Show the example output for each command. Add `--no-pager`, e.g. `git --no-pager -C external/labrador show ...`, or `> changes.txt` followed by `notepad changes.txt`, and tell the reader 'press q to leave the pager'.
- **major, line 131: Copy vcpkg.json changes and template changes across.** 'copy it across' and 'Take the entries you want and leave the rest' leave a beginner unable to act. The page shows no exact JSON edit and no way to apply one template entry: which file, a before/after, or a copy command. Starter-update's fc and copy recipes are the bar here and this page falls short of them. *Fix:* Show a worked example: the diff output, the line to change in the user's vcpkg.json, and a check (configure succeeds). For template entries, give fc/copy recipes like starter-update.mdx:92-123, using `git show TAG:path > file`.
- **major, line 165: Build after moving, and go back if it breaks.** 'fix the code' after a new-header warning or a breaking change gives no help in reading the error. There is no rollback: `git -C external/labrador checkout v0.1.0`, then reconfigure. The page does not show what the checkout in step 5 prints (detached HEAD) or what happens if the submodule has local changes. *Fix:* Add a 'Go back to your old pin' box. Show the expected checkout output, and the 'would be overwritten' refusal with its fix. Link a compiler-error reading guide and the CHANGES.md migration entry format.

#### `guides/web-host.mdx`

- **no guide, line 26: Put the game on a real web host.** The page lists what a server must send but takes the reader through no host at all. It has no account sign-up, no upload steps, no URL to open afterwards, and no check that .wasm arrives as application/wasm (for example, DevTools Network). For a beginner who wants to share the game, 'any web server that serves static files' is not something they can act on. *Fix:* Add one complete walkthrough for a free static host, such as GitHub Pages, Netlify drop, Cloudflare Pages or itch.io HTML5. Cover the account, upload or drag-drop of out\web-release, naming (itch.io wants index.html, so say whether renaming MyGame.html is safe, which I have not verified), the resulting URL, how to check the MIME type and console in DevTools, and the usual failures.

#### `guides/windows-release.mdx`

- **major, line 14: Give the release to a player.** The page does not cover what a friend sees when they download and run an unsigned EXE from a ZIP. That is the Windows SmartScreen 'Windows protected your PC' prompt and the More info > Run anyway step (from general knowledge, not verified here). It also does not tell the reader to extract the ZIP first, rather than run the game from inside it. Content does not load from inside a ZIP. *Fix:* Add a 'What the player does' section with the extract step, the SmartScreen prompt and how to get past it, and a note on why signing would remove it. Verify the prompt on a clean machine, for example Windows Sandbox.
- **major, line 37: Build and install the release folder.** The page gives no time for the first x64-release configure and build, and no expected output for `cmake --install`. It says to 'Install into an empty folder' but gives no command to empty or remove an old one. After the smoke test there is no `type startup.txt` step, so on exit code 1 the reader is not told to read the reason. 'Zip the folder' has no command or Explorer steps. *Fix:* Add `if exist C:\dev\mygame-release rmdir /s /q C:\dev\mygame-release` with a warning to check the path. Add timings and the `-- Installing:` lines, `type startup.txt` with the common causes, and a zip box: `tar -a -c -f C:\dev\mygame-release.zip -C C:\dev mygame-release`, plus Explorer's Send to > Compressed folder. Optionally run `ctest --preset x64-release` first.
- **minor, line 72: Add install rules when content grows.** 'add an `install(DIRECTORY ...)` line for it' gives no example line. The template installs only manifest.json and content/fonts, so a beginner who added textures or sounds ships a broken release. The smoke test catches this only if the release test loads those files. *Fix:* Show the exact line to add, e.g. `install(DIRECTORY content/textures DESTINATION .)` and `install(DIRECTORY content/audio DESTINATION .)`, where it goes in game\CMakeLists.txt, and the error a missing folder produces at start-up. Cross-link from the sprites and audio guides.
- **major, line 182: Ship a second (OpenGL) program.** The page shows the configure-preset JSON but says only 'with a build preset to match'. It does not show the build preset, where in the file each goes, or the comma rules, and it gives no install-to-second-folder or copy-and-rename commands. A beginner editing JSON by hand is likely to break CMakePresets.json. *Fix:* Give the whole CMakePresets.json after the edit, or both fragments with their surroundings. Give the boxes `cmake --preset x64-release-gl`, the build, `cmake --install out\build\x64-release-gl --prefix C:\dev\mygame-release-gl`, and `copy C:\dev\mygame-release-gl\MyGame.exe C:\dev\mygame-release\MyGame-gl.exe`. Show CMake's JSON parse error and how to fix it.
- **no guide, line 196: Rename the game (MyGame.exe, window title, page title).** No guide covers changing the project, executable or window name. The browser and release pages hard-code MyGame in every command, and windows-release asks the reader to change the title without saying how. *Fix:* Add a 'Name your game' guide covering what to change in game\CMakeLists.txt (both add_executable lists, install, tests), the presets, main.cpp's title, web\shell.html's title, and then every command on these pages. Include delete out\build and reconfigure, and the errors from a partial rename.

#### `samples/collision/README.md`

- **minor, line 8: Build and run the collision sample (same pattern in audio/README.md:9, local_multiplayer/README.md:9, components/README.md:108).** Each sample README is a bare four-line command block 'from the repository root': no clone step, no link to the website prerequisites (local_multiplayer points at the terse root README instead), no expected output, no time, no failure recovery, and the components block runs the exe before ctest. Browser sections say 'Serve that folder over HTTP' with no command (collision:26, local_multiplayer:77) and assume emsdk is active ('In a shell where vcvars and emsdk_env.bat have both run') with no link to install it. *Fix:* Put one line at the top of each sample README: 'New to the command prompt? Follow <website guide for this sample>; these commands assume a clone at C:\dev\Labrador and the x64 Native Tools Command Prompt.' Link prerequisites to labradorengine.com/docs/get-started/prerequisites/ and browser sections to /docs/guides/browser/. Give the serve command (python -m http.server --directory ...) and the URL to open. Keep the guided version on the website guides so the README stays short for experienced readers.

### Found by the completeness pass

Not refutation-checked.

#### `(no page)`

- **no guide, no line: Make the camera follow the player, or a world bigger than the window.** drawing.mdx L60-66 says a camera that follows a player 'is the game's own' and points at the local-multiplayer sample, which builds two such cameras with split-screen and clear_views every tick. No guide shows a single-player follow camera in the starter. It would need to set the camera's translation in update() from the greeting's position, using Camera::frame or a Camera built from translation and scale, and keep the HUD in pane coordinates through set_camera(Camera::default_camera) in an overlay. Scrolling past the window edge is a very common thing to play with. *Fix:* Add a guided step on the starter. It should: (1) add a Camera member to HelloState; (2) in update(), set translation = greeting position minus half the window; (3) pass the camera to add_view each tick, or clear_views and add again; (4) draw the controls hint in an overlay with the default camera. Include before/after code, the rebuild command and what you will see.
- **no guide, no line: Change the background colour, or put a background picture behind everything.** Beginners want this early. The engine has no clear-colour option: grep of engine/app/application.h and engine/render/renderer.h finds none, and renderer.h L179 says 'A background is put behind a player by drawing it first'. So a background needs a full-window sprite drawn first, using white_texture_name tinted, or a texture. That means a GameObject added to the scene before the text. No page says the colour cannot be set, or shows the first-drawn rectangle on the starter. I did not verify what colour the back buffer is cleared to. *Fix:* Add 'Change the background' to the play-around guides. Say there is no clear-colour setting and why (drawn first). Give a complete small GameObject that draws resolve_texture(white_texture_name) over the window with a Colour tint, add it to HelloState's scene before the greeting, then rebuild and run. Then show replacing it with a texture, linking the add-a-picture walkthrough.
- **no guide, no line: Start the starter game full screen, or change its window title.** ApplicationOptions has window_title, resolution and fullscreen (engine/app/application.h L48-51). The only page that covers full screen is settings-and-saves.mdx L20-36, and it quotes the components gallery's option-row callback and set_fullscreen. No page tells the floor reader that one line in game\main.cpp (options.fullscreen = true; or options.window_title = L"...") does it. It also does not say how to leave a full-screen game: the game's own quit, or Alt+F4, which I did not verify. The rename gap already confirmed covers the title only for release names. *Fix:* Add these as steps on the first-change follow-up page. For each of window_title, resolution and fullscreen in main.cpp, give the before/after line, the list of ScreenResolution values (link the reference), how to quit a full-screen window, and the rebuild-and-run command.

#### `docs/concepts/drawing.mdx`

- **minor, line 167: Taking a screenshot or capture of your game.** 'Capturing a frame' is a procedure written as prose: begin a frame, draw the stack, submit, then call read_back_buffer from an update(). It gives no code a beginner can paste into HelloState. It does not say what read_back_buffer returns or how to save that as a PNG; the engine has no PNG writer in game-facing headers, which I did not verify. It does not say that a beginner who only wants a picture to share can press Win+Shift+S or use the Snipping Tool. The other route on the site, local-multiplayer.mdx L148 '--capture', belongs to that sample only. *Fix:* In drawing.mdx, say plainly that Win+Shift+S or the Snipping Tool is how to take a screenshot to share, and that the in-engine capture is for tests. If the in-engine route stays, give a full code example on the starter, with a key that triggers it, and say where the pixels go and how they are saved.

#### `docs/reference/index.mdx`

- **major, line 13: Looking up an API, or copying code from a guide, when the starter ZIP is an older release than the site.** Every guide quotes source through SourceFile from the site's own checkout, and the API reference is generated from the same checkout. website/published-versions.json lists no releases, so there are no per-release docs and the whole site describes master. A starter user has the engine at the version in C:\dev\mygame\README.txt ('Labrador version:'). Code they copy from a guide can name a function, member or spelling their engine does not have. They then get C2039 'is not a member' or C2065, with no sign that the docs are the cause. reference/index.mdx L13-16 and move-pin.mdx L118-123 say that the headers under external/labrador/engine are the reference for an older pin. Neither says how to check which version you have against the site's revision, or how to open and search those headers: Notepad, findstr /s /n in external\labrador\engine, or VS Ctrl+, / Go To Definition. Starter pages link the reference with no such warning (first-change.mdx L121). The starter-update page, which is the fix, is not linked from there. *Fix:* Add a short section, 'Is this page about my version?', to the reference index and link it from first-change's Where to go next and from Troubleshooting. Its steps: type README.txt to see your version; compare it with the revision in each page's footer; if they differ, open external\labrador\engine\<module>\<header>.h in Notepad, or run `findstr /s /n "name" external\labrador\engine\*.h`, to see what your engine has. Add a Troubleshooting entry for C2039/C2065 on an engine name that sends the reader to Move a starter project to a newer Labrador. Once releases exist, also print the reader's version beside copied excerpts.

#### `docs/troubleshooting.mdx`

- **no guide, line 12: Asking for help or reporting that a page did not work (issue tracker).** Troubleshooting L12 and get-started/index.mdx L117 send the reader to the GitHub issue tracker in one sentence. A floor reader has no GitHub account and has never filled in an issue form. The bug form (.github/ISSUE_TEMPLATE/bug-report.yml) asks for 'Engine revision: The commit hash you saw it on' and 'The CMake preset'. A starter-ZIP user has no commit hash and does not know what a preset is called. The page also does not say how to copy text out of the command prompt, which needs a mouse selection and then Enter or right-click in a Windows Terminal or console window, or how to paste an error, or how to attach a screenshot of a message box (Ctrl+C copies a MessageBox's text). They also are not told to include README.txt's version line. *Fix:* Add an 'Asking for help' guide, or a section of Troubleshooting. Cover: making a GitHub account; choosing 'Bug or build problem' or 'Question'; what to paste (README.txt's Labrador version line in place of the commit hash, the command, the first error line and the 20 lines after it); how to copy from the prompt and from a message box with Ctrl+C; and what happens next. Also change the bug form's revision field to accept a starter version.

### Minor gaps

Not individually refutation-checked.

#### `(no page)`

- **no guide, no line: Change the controls (rebind keys or pad buttons) in the starter game.** input.mdx quotes keyboard_direction and binding tables from samples but gives no 'change WASD to IJKL / add Space to quit' step for game\states\hello_state.cpp, and does not say where the Key:: names are listed. *Fix:* Add a short guided recipe (edit, rebuild, test) to first-change's 'Where to go next' or as an input-guide section aimed at the starter's files, with a link to the Key enum in the reference.
- **no guide, no line: Rename the game / change the window size / change the background colour.** first-change covers the title and greeting. The program stays MyGame.exe (starter.mdx:237 defers to Start your own project, which is written for the Git route); window size and clear colour have no guided step for the starter. *Fix:* Extend Make a first change with optional extra steps: window size in main.cpp, background colour, and renaming MyGame (every place the name occurs, then delete out\build and reconfigure).

#### `README.md`

- **minor, line 116: Configure, build, test (repo README).** The Building section gives three commands with a comment-crammed preset list, and says nothing about cloning, which prompt to open beyond a late note at line 143, the first configure's duration and download size, or what success looks like. A beginner arriving on GitHub and scrolling to 'Building' gets no pointer back to the guided page (the 'New here?' line is 100 lines above). *Fix:* Add one sentence at the start of Building: 'If you have not built C++ from a command prompt before, follow Get Started instead; these are the short commands for people who have.' Put the x64 Native Tools Command Prompt requirement before the command block, not after it.
- **minor, line 283: Running the engine's tests (reading the ctest result).** Says 'Twenty entries on the Windows presets' and 'a wasm-* build has twenty-eight where Chrome is found'. AGENTS.md's preset table says D3D12 presets have 21 and wasm has 32 Debug / 33 Release with Chromium. A reader comparing the count ctest prints with the README will think something is missing. I took the counts from AGENTS.md and did not run ctest. *Fix:* Correct the counts (20 D3D11/GL/Vulkan, 21 D3D12, 19 null, 32/33 wasm with Chromium, 19 without), or just say ctest's final line '100% tests passed, 0 tests failed out of N' is what to check.

#### `docs/concepts/reading-minimal.mdx`

- **minor, line 16: Read and modify the minimal sample's C++.** States the page assumes the reader 'can already write small C++ functions and classes'. That is above the owner's floor (very little programming experience). The page asks for no edits itself, but the guides it feeds into (input, menus, states) assume the same skill, and no guide bridges to 'change this line and see it'. *Fix:* Keep the preparation link, and add 'Try it' boxes per section that change one thing in game\states\hello_state.cpp with before/after and the rebuild line (e.g. change the dim colour in on_suspend, or print the touch count), each pointing back to first-change's rebuild/error-recovery block.

#### `docs/concepts/tick.mdx`

- **minor, line 41: Call reset_elapsed_time after a deliberate block.** Tells the reader to call `app.reset_elapsed_time()` after loading, without saying where that is reachable from a state (this->app_->reset_elapsed_time()) or giving an example location. *Fix:* Add a two-line example inside a state's update after a synchronous load, using this->app_.

#### `docs/get-started/debug-your-game.mdx`

- **minor, line 242: Installing Windows Graphics Tools for Direct3D diagnostics.** 'Install it when you want graphics validation' gives no steps (Settings > System > Optional features > View features > search 'Graphics Tools'), no size or time, no way to check that it is installed, and no description of where 'the debugger's output' is (Output window, Show output from: Debug). *Fix:* Give the numbered Settings path, how long it takes, and what a D3D11 debug-layer message looks like in the Output window.
- **minor, line 258: Producing and keeping release PDB symbols.** 'Producing symbols for an optimized release is an explicit build choice to make before shipping' asks the reader to do something but gives no procedure: no CMake option, no preset change, nothing. *Fix:* Either give the exact change (for example a cache variable or a preset field, plus the commands, where the PDB appears, and what to keep in the archive), or mark this as advanced and say plainly that a beginner can skip it.

#### `docs/get-started/first-change.mdx`

- **minor, line 21: Choosing an editor other than Notepad.** The page says 'any text editor or IDE does as well'. Since 2026-10-29, labrador_settings compiles source as UTF-8 (samples/minimal/README.md), so an editor that saves in ANSI or another code page breaks non-ASCII text. A beginner cannot tell which editors are safe. *Fix:* Say that files must be saved as UTF-8. Say that Windows 11 Notepad, Visual Studio and VS Code do this by default, and how to check: the encoding shown in Notepad's status bar.
- **minor, line 43: Step 1: change the greeting text.** The template font holds only the 95 characters U+0020 to U+007E (resource_factory.cpp says MakeSpriteFont writes exactly those). Any other character, such as an accented letter, a curly apostrophe pasted from a web page or an emoji, draws as '?'. The page warns about this for the window title (L83) but not for the greeting, which is where a beginner types their name. *Fix:* Add: 'Use plain English letters, digits and punctuation. The font has no other characters, and anything else shows as ?. Adding characters means making a new font: see Sprites and text.'
- **minor, line 99: Step 4: what a successful rebuild and test run look like.** There is no sample output and no time for the incremental build, which only says that changed files are compiled again. The page also does not say what a failed MyGameTests or MyGameSmokeTests looks like (doctest's 'ERROR: CHECK(...) is NOT correct!', or the smoke test printing 'startup failure: ...') or what to do. A reader who changes motion.cpp beyond this page meets one of these at once. *Fix:* Show the expected output (a few [n/N] lines, then the ctest summary) and say it takes a few seconds. Add one paragraph that quotes a failing test and links Test your game.

#### `docs/get-started/prerequisites.mdx`

- **minor, line 89: Step 3: find the x64 Native Tools Command Prompt.** Start search right after an install often does not find the shortcut yet. The page gives no fallback, such as Start > All apps > Visual Studio 2026 (or 2022) folder > x64 Native Tools Command Prompt. *Fix:* Add the All apps path as a second way, and suggest pinning the shortcut to Start or the taskbar, since every later page opens it.

#### `docs/get-started/starter.mdx`

- **minor, line 250: Step 7: run the tests, when one fails.** Only the success output is described. The page does not say what 'tests failed out of 2' means, what the smoke test prints when it cannot start (testing.mdx L259 shows 'startup failure: No file at ...'), or what to do next. *Fix:* Quote a failing summary and say: 'the lines above it say why; MyGameSmokeTests failing means the game cannot start on this machine: see Troubleshooting > Running.'
- **minor, line 293: What is in the folder.** The FileTree for game/ lists main.cpp, states, rules, content and tests, but not CMakeLists.txt, main_web.cpp, web/, dpi_aware.manifest or README.md, which your-project.mdx L40-51 shows are there. A beginner looking for 'the CMakeLists the guides tell me to edit' does not see it. *Fix:* List every file in game/ with a one-line purpose, as your-project.mdx does.
- **no guide, line 354: Renaming the game (the program is still MyGame.exe).** 'The program in it is still called MyGame.exe; the names inside the project are explained on Start your own project.' That page explains the names but has no procedure for changing them: the targets in game\CMakeLists.txt, the test names, the project() name, vcpkg.json's name, the exe paths in every later command, and the message-box title in main.cpp. *Fix:* Add a 'Rename your game' guide: a list of the files and the exact text to replace, a find-and-replace box like your-project's PowerShell include rewrite, deleting the build folder, reconfiguring, and the new exe path.

#### `docs/guides/assets.mdx`

- **minor, line 84: Add content to the browser build.** The page explains that --embed-file packs the whole content folder, but not that the template's LINK_DEPENDS list names only the manifest and the font. An edited texture or sound therefore does not relink the page, and the browser keeps showing the old asset. sprites-and-text.mdx:158 mentions this only for strings and gives no exact line. *Fix:* Give the exact LINK_DEPENDS line to add for each new file, for example `"${CMAKE_CURRENT_SOURCE_DIR}/content/textures/hero.dds"`, and say what goes wrong without it.

#### `docs/guides/audio.mdx`

- **minor, line 207: Convert a sound with FFmpeg.** FFmpeg's install is not mentioned. The owner's machine has it from winget (Gyan.FFmpeg), but a beginner has no command for it and no warning that a new prompt is needed for PATH afterwards. *Fix:* Add `winget install Gyan.FFmpeg`, say to open a new Native Tools prompt, give `ffmpeg -version` as a check, and say where to put the source and output files.
- **minor, line 219: Encode MS-ADPCM with adpcmencode3.** The command writes to a pcm\ subfolder that the page never tells the reader to create. The claim that the tool is on the Native Tools PATH is verified (Windows Kits\10\bin\10.0.26100.0\x64\adpcmencode3.exe). The advice to make each sound a multiple of 128 samples has no procedure, so a beginner cannot do it. *Fix:* Give the mkdir/move steps. Give an ffmpeg command that pads to a multiple of 128 samples, or describe the audio-editor step, and show the expected output.
- **minor, line 252: Switch the browser build from --embed-file to --preload-file.** 'Replace the existing embed options' has no exact before/after CMake text, no word on where the .data file appears, and no step for checking that the page loads. *Fix:* Show the exact before/after target_link_options lines for the starter's game/CMakeLists.txt, the output file list, and the serve-and-check steps.

#### `docs/guides/collision.mdx`

- **minor, line 28: Play the collision sample with a gamepad.** Says 'the left stick' and 'gamepad Y/B', but collision_state.cpp reads only pad slot 0 (`pads.state(0)`, `pads.pressed(0, ...)`). The input guide (input.mdx:72-76) says reading only slot 0 can ignore the player's only controller. A beginner whose pad sits in slot 1 sees no response and has no explanation. *Fix:* Either say 'the first gamepad (slot 0)' with the input guide's caveat, or change the sample to read all four slots as minimal does.

#### `docs/guides/input.mdx`

- **minor, line 110: Make a pad vibrate.** API prose only, with no code to paste into the starter: where to call it, which include, or how to test with no pad (it returns unavailable). The reader also cannot tell whether it worked. *Fix:* Add a copyable snippet for HelloState::update (vibrate every slot on a pressed A), its include, and what `VibrationResult::unavailable` means for a reader without a pad.
- **minor, line 141: Make a binding table for your own game.** Recommends a binding table for more than a handful of bindings but shows only LineSweeper's, which depends on its byte input and rules. There is no adaptation for the starter, so a beginner cannot get from the quoted code to their own. *Fix:* Add a small Binding table for the starter (struct, array, loop producing a direction plus a jump flag) with the full code, where to put it in hello_state.cpp, and the rebuild step. Or say plainly that it is optional for beginners.

#### `docs/guides/local-multiplayer.mdx`

- **no guide, line 45: Make the starter game two-player.** The guide explains the sample's lobby, views and cameras, but there is no procedure to take the reader's own starter to two players: a second greeting moved by arrows while WASD moves the first, then optionally two_player views. Every code reference is to sample internals (Arena, Lobby, InputSource) the reader does not have. *Fix:* Add a short 'Two players in your game' Steps section: split keyboard_direction into WASD and arrow functions, add a second Motion and Label, update both, then (optional) set view_capacity=2 and use ViewportManager::two_player. Full before/after and rebuild/run.

#### `docs/guides/menus.mdx`

- **minor, line 131: Choose a menu row with the mouse.** Describes the mouse route in prose ('the mouse route is how to reuse that pattern') with no code. A beginner cannot write the hit test from this. *Fix:* Give the complete mouse variant of tapped_row (mouse.pressed(MouseButton::left), position -> world_position, bounds test) as copyable code.

#### `docs/guides/settings-and-saves.mdx`

- **minor, line 74: Connect a volume slider to sound groups.** Depends on an audio bank ('tones') and a copied Slider, neither of which the starter has, and gives fragments without saying which file or function they go in (the load-time code versus the state's init). A beginner cannot assemble it. *Fix:* Say plainly that this requires the Audio guide and the components copy first, link both procedures, and show the fragments placed in a full state init().
- **minor, line 147: Persist browser saves with IDBFS (persist.js, CMake link options, flushSave).** 'Add ... to the browser target's existing link options' has no before/after against the starter's EMSCRIPTEN block. The applyVolume JS needs `_save_volume` exported and a page button wired into shell.html, and neither is shown for the starter. There is no build/run/verify step for the reader's own game (only the repo's save_check test, which runs from a Labrador checkout). *Fix:* Show the starter's EMSCRIPTEN target_link_options block before/after. Give the shell.html button and script edit in full, plus a manual verify: build wasm-debug, serve, click, reload, read the value back. Mark it as following Build for the browser.

#### `docs/guides/sprites-and-text.mdx`

- **minor, line 413: Make pixel art blocky (set_filter).** The page names DrawList::set_filter but not where a starter game can call it. The scene draws for you, and the page does not say what the default filter is. *Fix:* Show the exact code that sets point filtering in the starter, where it goes, and what changes on screen.

#### `docs/guides/starter-to-git.mdx`

- **minor, line 256: Step 5: check out the same release.** The version is changed by editing the box before pasting, but the page does not use the pattern from Typing the commands ('before you press Enter, change v0.3.0 to ...'). A beginner may paste and run it unchanged. *Fix:* Use the standard wording: paste, then before you press Enter change v0.3.0 to the version from step 2. Quote the error for a tag that does not exist ("pathspec 'vX' did not match") and its fix.

#### `docs/guides/starter-update.mdx`

- **minor, line 45: Step 2: deciding whether the downloaded ZIP is newer.** 'If its version is the one you already have' does not say where to read the downloaded version. In the browser-download case it is the name printed by dir; in the curl case it is the asset name in the box. Nothing tells the reader to compare it with step 1's 'Labrador version:' line. *Fix:* Say: 'compare the version in the ZIP's name (labrador-starter-vX.Y.Z.zip) with the Labrador version: line from step 1. If they are the same, delete the ZIP with del and stop.'

#### `docs/guides/testing.mdx`

- **minor, line 18: Run the project's tests.** Shows `ctest --preset x64-debug` with no expected output and no reminder of the folder or prompt. The bar pages show the exact pass line. *Fix:* Add the `cd /d C:\dev\mygame` line, the expected `100% tests passed, 0 tests failed out of 2`, and what a smoke-test failure looks like, with a link to the troubleshooting entries.

#### `docs/index.mdx`

- **minor, line 18: Finding the right guide.** The Guides row says 'Nine guides' and lists nine topics, but guides/index.mdx has fifteen cards, including the starter-specific Move a starter project and Put your project in Git. The row also has no Status, unlike every other row. *Fix:* Update the count and list, mark status, and say which guides are full step-by-step (starter-update, starter-to-git) and which are reference-style that assume you can edit C++.

#### `docs/troubleshooting.mdx`

- **minor, line 11: Reporting a problem that is not on the page.** The issue tracker needs a GitHub account, and the page does not say what to include so the report can be acted on. *Fix:* Say that a free GitHub account is needed. List what to paste: the command, the whole output from the first Error line, the Visual Studio version (the prompt's banner), the starter's README.txt version line, and the Windows version.
- **minor, line 278: Content missing beside the executable.** 'check that your CMakeLists.txt has the copy lines for every content folder' assumes the reader can write CMake. A beginner who added a textures or sounds folder needs the exact two lines to copy: a copy_directory_if_different command modelled on the fonts one. *Fix:* Show the existing fonts copy command from game\CMakeLists.txt and the same command for a new 'textures' folder, followed by the rebuild and a dir check on out\build\x64-debug\game.

#### `examples.mdx`

- **minor, line 94: Running LineSweeper's match replays.** Links to the README's rules-test commands, which use x64-debug-null and 'from the repository root'. Starter users are not told this works from external\labrador, and there is no expected output or time. *Fix:* Fold into the starter-route sample section above with expected ctest output.
- **minor, line 192: Running a sample in the browser.** 'Under a wasm-* preset each is a page instead ... serve the folder over HTTP and open the page' links the browser guide, which adds a wasm preset to the reader's own project. It does not cover building the engine checkout's wasm presets (emsdk install, emsdk_env.bat with vcvars, MSYSTEM caveat per AGENTS.md), so a beginner cannot get from this sentence to a running sample page. *Fix:* Either say plainly 'to try a sample in a browser, play the hosted LineSweeper demo; building the samples for the browser is for experienced users', or add the full emsdk-to-served-page procedure for the engine checkout (or external\labrador) with copyable commands.

#### `guides/browser.mdx`

- **minor, line 62: Run emsdk_env.bat in the build prompt.** The page does not say that emsdk_env.bat prints a screenful: 'Setting up EMSDK environment', PATH +=, a very long PATH = line, EMSDK =, EMSDK_NODE =, EMSDK_PYTHON =. I verified this on this machine with C:\Tools\emsdk. A beginner may read that as an error. The page also does not tell the reader to check that the prompt's title still says x64 Native Tools. *Fix:* Show the trimmed expected output, the lines ending `EMSDK = C:/dev/emsdk`, `EMSDK_NODE = ...node.exe` and `EMSDK_PYTHON = ...python.exe`, and say the long PATH line is normal.
- **minor, line 200: Check the page with run_page.mjs.** The page only gives Chrome's path. It does not give the Edge path, though every Windows machine has Edge. It does not say what happens when the path is wrong: the runner fails to launch the browser, and the page does not show that message. A reader who has no Chrome is left to work out the Edge path. *Fix:* Give the Edge alternative (`C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe`) in its own box, a `dir` check that the browser exists, and the runner's message for a bad --browser path.
- **minor, line 265: Gather the browser release and notices.** The curl step is written for the v0.2.0 Git pin. Starter ZIPs ship only from v0.3.0 (lib/starter.ts), and there `external\labrador\tools\web_bundle\Microsoft-LICENSE.txt` already exists, so a ZIP user downloads a file they already have. The 20-line `^`-continued command breaks if one line is missed or a trailing space is pasted, and the page gives no expected output, timing or failure messages, such as a missing --licence file or a wrong release build path. *Fix:* Lead with `copy external\labrador\tools\web_bundle\Microsoft-LICENSE.txt game\web\` and keep curl as the fallback for older pins. Offer the command as a saved `release-web.bat` to reuse. Show the bundler's success output and its common failure lines, such as 'no such file' when wasm-release was not built.

#### `guides/ci.mdx`

- **minor, line 56: Keep the path short.** The page gives no concrete limit for the repository name, and does not show the error a too-long name produces on the runner. *Fix:* Give a concrete limit, for example 'keep the repository name under N characters, as mygame is'. Show the C1083 or object-path error text and link its troubleshooting entry.

#### `guides/linesweeper-bundle.mdx`

- **minor, line 264: Verify the bundle.** The page gives no success output and no failure messages, and gives no recovery when the check reports dirty or Debug (rebuild after committing, or use wasm-release). 'compare it with the one you intend to deploy' gives no command for getting that revision (`git rev-parse HEAD`). *Fix:* Show a passing output sample. List each refusal message with its fix: dirty means commit or stash and rebuild, Debug means build wasm-release, a hash mismatch means rebuild without hand-editing. Add `git rev-parse HEAD` to compare.

#### `guides/move-pin.mdx`

- **minor, line 191: Teammate takes the new pin.** `git submodule update` without `--init` does nothing for a clone that never initialized the submodule. The page gives no expected output. *Fix:* Use `git submodule update --init --recursive` and show its output.

#### `guides/web-host.mdx`

- **minor, line 27: Link NOTICE.txt from the hosting page / change the script src.** The page says to 'Link NOTICE.txt from your hosting page' (line 27) and to 'change that `src` after the build' (line 97), but it shows neither edit. A beginner does not know where in shell.html to put a link, or that editing the generated MyGame.html is undone by the next build. *Fix:* Show the exact `<a href="NOTICE.txt">Third-party notices</a>` line to add to game\web\shell.html, and the rebuild. For the hashed-folder option, show the exact src edit and when to make it.

#### `guides/windows-release.mdx`

- **minor, line 196: Change the startup message box title.** 'which you should change to your game's name' does not name the file (game\main.cpp; the string is "Sample - startup failure" at samples/minimal/main.cpp:153), and it gives no edit or rebuild steps. *Fix:* Name game\main.cpp, show the line before and after, and give the rebuild command.

#### `samples/audio/README.md`

- **minor, line 119: Regenerate the sample's WAVs and bank.** It needs Python, which Get Started does not install (prerequisites defers it to the browser guide), and on a fresh Windows `python` opens the Store alias instead. It needs xwbtool on PATH with no install step, and it gives no expected output for verify_content.py. Lines 65-68 (wasm build, http.server) also assume Python and emsdk without linking their installs. *Fix:* Link the Python and content-tool install sections, give the expected output of each command, and note the Store-alias pitfall.

#### `why.mdx`

- **minor, line 20: Deciding whether Labrador suits you (entry).** 'you are comfortable compiling it' contradicts get-started/index.mdx:49 ('Very little ... someone who has hardly programmed can follow them'). The homepage tagline ('for developers who want ... to understand the machinery') says the same. A beginner may stop here thinking they are excluded. *Fix:* Reword to match the owner rule, for example 'you are willing to compile it from a command prompt; Get Started shows every step', and keep the honest note that going beyond the first change means learning C++.
