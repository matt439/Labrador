# The web port — what is still to be tested

This ledger combines dated results and open acceptance from `web.md`'s
milestones. Each result applies to its recorded revision, browser and device;
an earlier desktop or headless pass does not qualify later code or physical
hardware. What remains needs a person, hardware, another browser or a hosted
run. Tick a box in the commit that checks it,
add the result to [web-as-built.md](web-as-built.md) under its milestone, and
update `web.md` §9's status summary, milestone row or risk row.

## Approved acceptance actions, 2026-11-16

The independently scoped `SM-93` iframe regression is
[locally qualified](2026-11-17-cross-origin-iframe.md) in headless Chromium.
It leaves the physical, headed, other-browser and external-host acceptance
in this ledger open.

The owner approved the remaining acceptance scopes in the final decision
batch. Approval records what to do; it supplies no play, listening, display,
phone, driver or live-service result. [BACKLOG.md](../product/BACKLOG.md) owns
the story acceptance, and [TODO.md](../../TODO.md) indexes the next actions.

In TODO, `BLOCKED` on the hardware rows means approved work awaiting owner
attendance or a physical prerequisite. `WEB#12` is `WAITING` for a demo deployment.
Listable checks stay automated; the owner's contribution remains informal
play, listening and observations on the real devices.

`OCA-119` is also **BLOCKED** on a qualified trusted-key or informal human
headed-browser observation. The [2026-11-17 attempt](2026-11-17-browser-escape-attempt.md)
stopped at Computer Use's URL-policy gate before any trusted click or Escape.
No full-screen exit or game-key routing was observed. Headed launch and
offline runner fixtures do not satisfy that acceptance, and the existing
explicit-exit/full-screen-flag tests remain separate evidence.

| Approved session | Remaining evidence and boundary |
|---|---|
| Pad: `OCA-48`, `OCA-45`, `PI-21`, with `BDP-06` | Informal native and Chrome play with the owned XInput pad, including background-input behaviour and how vibration feels. Record date, source and device identity with observations. Automated mapping and slot tests remain their own evidence; this session does not imply a second pad or an observed unplug-slot-0 path. |
| MacBook Air: `SM-09` | Informal Safari play on the Air, with its actual OS/browser and played revision recorded. The earlier version ceiling and hosted Safari runs remain distinct from this unperformed acceptance. |
| iPhone and LAN: `SM-14`, then `SM-13` | Try and correct the LAN-serving draft in the real iPhone session; retain the phone's layout, touch and measurement limits. The phone gate stays closed until its existing acceptance is met; optional Android evidence remains separate. |
| Listening and recovery: `WEB#3`, `REV#8` | Listen through real output and observe endpoint loss/reappearance, retained-bank playback and suspension/resume. Wave recordings, fake endpoints and analyser values do not establish audible output or recovery on a physical endpoint. |
| Displays: `BDP-07`, `REV#3`, `OCA-66` | Record physical 60/144 Hz pacing observations, the real display-change case for the D3D11 same-size factory-refresh question, and template play at actual 150% Windows scaling. Callback timing, source inspection and emulated scale do not replace visible judder, driver behaviour or the real scaled display. |
| Radeon: `SM-01`, before `SM-07` | The already approved owner-attended BIOS enablement, AMD driver and display-path/adapter checks precede low-tier measurement. Record the actual driver and created Radeon device; a cross-adapter present or the RTX/L4 cannot supply this evidence. No current hardware state or new measurement is claimed here. |

On 2026-11-20 the [live documentation footer](https://labradorengine.com/docs/)
identified revision `f7b717c42199c1f5098a8c3fccbc17e970f1df67` of 2026-11-17.
`SITE#4` is **BLOCKED** on the owner's real-iPhone search observation. Record
what pressing Return does with an empty search and with a query, together with
the date, browser and revision shown on the phone.

On 2026-11-20 the hosted demo still identified the recorded `v0.3.0` revision
`0f4f5033b317a334d89e3cf14ab98684e0598ddd` in both
[BUILD.json](https://mattharding.dev/demo/linesweeper/BUILD.json) and
[SITE.json](https://mattharding.dev/demo/linesweeper/SITE.json). After the
next demo deployment, `WEB#12` runs `check_live.mjs` for the intended commit
and retains its dated output.

`OCA-79` closed on 2026-11-16: the unchanged current-release `v0.3.0` starter,
with plain engine files, passed its
[first push's workflow](https://github.com/matt439/labrador-starter-proof/actions/runs/43874327329)
in the dedicated public repository after account, target and payload review.
The guides retain that result and the remaining browser-form/sign-in limits.
This proof pushed no Labrador work branch, deployed no site and created no
recurring publication bot; `OCA-79` (*archived at tag `archive/evidence-2026`*) owns its receipt.

`SM-30` is `BLOCKED` on [read access to Workers Builds](../../website/README.md#sm-30-access-check-2026-11-16).
Once access is available, reconcile only differences from
`npm ci && npm run gate`, Node from `.node-version`, and no `NODE_VERSION`
override. The next normal production log must show Node 24 and the gate
before closure; no forced deployment or setting change occurs here.

Labrador's `PI-14` coordination story is closed as delegated to ColourWars.
Its candidate acceptance remains in that repository, with the previously
recorded candidate ZIP and Sandbox limitations preserved. Delegation does not
certify a current client release, physical pad, audible audio or Radeon run.

## Needs a push (CI)

- [x] The wasm job is green on the GitHub runner: the pixel pages on its
      SwiftShader, `RenderPixelTestsWithoutS3tc`, `WebWindowTests` and the six
      `*PageTests`. Run 38130728123, PR #1, every step passed, with the five
      there were then; run 38339603954, on master at `fbb753d`, passed all six,
      `ComponentsPageTests` among them.
- [x] The null backends run even when a page step fails, and the jobs go
      red. They are now a separate `wasm-null` job rather than a step after
      the pages. Procedure: on a throwaway `review-*` branch from `master`
      (pushes there run CI without a pull request), add
      `console.error('...')` as the first line of the `<script>` in
      `samples/minimal/web/shell.html`, push, read the run, then delete the
      branch; nothing merges. [Run 40868195679](https://github.com/matt439/Labrador/actions/runs/40868195679), 2026-10-29: in
      `wasm`, the sample-pages step failed on `MinimalPageTests` alone (9 of
      10 passed), the bundle upload was skipped and the job failed;
      `wasm-null` configured, built and ran all 28 tests, 27 passing and
      `MinimalPageTests` failing on the same error, since it registers the
      pages too; `wasm-consumer` failed on it as well, its project copying
      the template's page; every other job passed and the run failed.
- [x] The x64 jobs' `RenderPixelTests` pass against the 17 regenerated text
      goldens and the three new frames on the runner's Direct3D adapter
      (`x64-release` and `x64-debug-d3d12`, same run).
- [x] The wasm job uploads the `linesweeper-web` artifact and its `BUILD.json`
      names the commit CI built, clean. On a pull request that is GitHub's
      merge commit for it rather than the branch head, since that is what the
      job checks out.
- [x] One run with `allowed_channel_drift` at 0 measures the runner's
      adapters: run 41053232985 (2026-10-30) failed `RenderPixelTests` on
      five frames by 1 under all three Direct3D jobs and on three by 1 in
      Chrome 156's SwiftShader, and nothing moved by 2. The allowance is 1
      (`tests/render/golden_image.cpp`).

## Desktop Safari evidence and remaining Air play (M3)

- [x] LineSweeper, local_multiplayer, minimal, collision, the audio sample and
      the components gallery in desktop Safari: drawing, keys, quit, context loss and restore.
      Moving off legacy wasm exceptions needs Safari 18.4 on every browser the
      demo claims. Checked 2026-11-05 in Safari 26.6.2 on GitHub's hosted
      `macos-26-arm64` runner; the [Safari section](#archived-check-logs) (*archived at tag `archive/evidence-2026`*)
      has the run. The owner's current MacBook Air (macOS 27.0.1, Safari
      27.0.1, 2026-11-03) has loaded and briefly played the live demo; play
      there stays informal (SM-09).
- [x] Safari masks `RENDERER` as "WebKit WebGL", as assumed, so the device
      strings are unmasked through the extension. The same run read
      `RENDERER` as `WebKit WebGL` and, through `WEBGL_debug_renderer_info`,
      `Apple GPU` from `Apple Inc.`.

*Amended 2026-11-03:* re-planned as an automated safaridriver run on
`macos-latest` ([`WEB#1`](#archived-check-logs), *archived at tag `archive/evidence-2026`*) plus the owner's
informal play on the Air. The [November 20 hosted evidence](#archived-check-logs) (*archived at tag `archive/evidence-2026`*)
also covers Safari pixel readback and supported WebWindow inputs.

## Needs real displays (R5)

- [ ] Frame pacing of the fixed 60 Hz step under `requestAnimationFrame` on a
      60 Hz display and on a high-refresh one: judder or none.
      [R5 method and results template](pacing-method.md#2-r5-raf-delivery-and-observed-judder):
      console rAF timestamps, raw JSON and nearest-rank p50/p99; separately
      record visible irregular holds/jumps during comparable motion. Callback
      bins alone are not visible-judder or scan-out evidence. The console
      procedure has run in headless Chrome; no display result is added.
- [x] The mattharding.dev stage at 1x, 1.25x, 1.5x and 2x and with browser
      zoom: the HUD text is readable when the game is drawn smaller than
      1280x720.

**WEB#6 emulated stage check, 2026-10-29.** Headless Chrome (ANGLE D3D11 on
the RTX 5080) loaded `https://mattharding.dev/demo/linesweeper/` ("Built from
Labrador 1e60fb2"), pressed Play, made eight hard drops and captured the stage
at one image pixel per device pixel through DevTools. Device scale and browser
zoom were emulated with `Emulation.setDeviceMetricsOverride`: zoom as device
scale equal to the zoom and a CSS viewport of 1280x900 divided by it. No
physical scaled display or real zoom control was used. The stage is the 52rem
column at 16:9, 800x450 CSS pixels from a 1280-wide window, and the drawing
buffer follows device pixels.

| Case | Drawing buffer | HUD |
|---|---|---|
| Scale 1, 1.25, 1.5, 2 | 800x450, 1000x563, 1200x675, 1600x900 | Labels, values and the controls line read cleanly |
| Zoom 150%, 200% | 1200x675, 1186x667 | Clean |
| Zoom 80%; 640-pixel window at scale 1 | 640x360; 593x334 | Readable; board grid lines thin unevenly and adjacent cells merge |
| Zoom 67% | 536x302 | Readable with effort; letters lose strokes (NEXT nearly reads WEXT) and the queued O piece draws as two bars |
| Zoom 50% | 400x225 | Not reliably readable: NEXT reads MEXT, the score digits deform and the controls line breaks up |

The page logged no console message, warning or exception. On 2026-10-29 the
owner checked the live demo at a real Windows display scale, and it reads
fine. The owner judged 50% browser zoom too small a setting to support, so
its illegible HUD needs no fix. Zoom down to 67% stays readable.

## Needs a gamepad (M4)

- [ ] A standard-mapping pad plays LineSweeper in Chrome, Firefox and Safari.
- [ ] Unplug and replug with more than four pads seen, to check slot
      compaction against real browser indices.
- [ ] A tab switch or minimise suspends and resumes the pad (visibility was
      faked headlessly).
- [ ] Windows: alt-tab, minimise and restore with a pad and keyboard; activation
      behaves as before.

## Needs a touchscreen (M7a)

- [ ] Windows: two or more fingers on `MinimalSample.exe` each show a marker
      with its own id; a tap never also clicks; losing the foreground mid-gesture
      cancels every point. LineSweeper's touch buttons work through `WM_POINTER`.
- [ ] A pen still drives the mouse.
- [ ] Firefox and Safari touch on the web path. Chrome's emulation and
      Firefox's synthetic BiDi touches (the
      [Firefox section](#archived-check-logs), *archived at tag `archive/evidence-2026`*) have driven it; a real
      finger, a cancel the browser makes and Safari have not.
- [ ] The components gallery by finger, natively and in a browser: a tap on a
      row's value steps it once, a drag sets a slider and clamps past its
      ends, and a second finger does nothing. `ComponentsPointerPageTests`
      drives it with Chromium's touch emulation only.

## Needs real phones (M7b)

The explicitly invoked [iOS Simulator pilot](ios-simulator-pilot.md) has offline-qualified
tooling but no actual Simulator run yet. It is separate from the checks below
and cannot close them or lift the phone gate.

**Owner decision, 2026-10-27 (`BDP-10`):** recorded iPhone evidence (`SM-13`)
and the host page's phone layout (`BDP-09`) are sufficient to lift the phone
gate. It stays closed until both are complete. No Android phone is available;
`SM-44` is deferred optional evidence. Android remains unverified.

- [ ] A current iPhone in Safari plays LineSweeper's development page:
      portrait layout, safe-area insets, no scroll or zoom under a finger, no
      full-screen button on iOS, rotation, two fingers held at once, button
      size by thumb.
- [ ] Without S3TC the CPU-decoded atlas draws legibly and its load time and
      memory are acceptable.
- [ ] R6: time the 9,600-particle top-out frame on a phone.
      [R6 fixture requirements and results template](pacing-method.md#3-r6-prerequisites-for-an-exact-9600-particle-browser-frame)
      name the instrument: completed-frame CPU phases from
      `Application::frame_timings()`, paired with rAF intervals and the same
      observed-judder record as R5. The opt-in exact fixture/export passes
      in headless Chrome on the desktop.
      Headless ParticleField counts, ordinary played top-out, native bench
      timings and the throttled desktop rehearsal in
      [web-as-built.md](web-as-built.md#throttled-desktop-rehearsal-2026-11-13)
      cannot supply this phone result. No phone measurement is added.
- [ ] Rotating with the pause menu open re-arranges the match underneath only
      on resume (known and documented; check it reads acceptably).
- [ ] Deferred, optional (`SM-44`): repeat the phone checks on a mid-range
      Android phone in Chrome when one is available. This does not gate
      `BDP-10`.

## Needs ears (Web Audio)

- [ ] The audio sample in a real browser through speakers: ping, chime, the
      drone, pan left and right, pitch, volume; the held keys.
- [ ] The first key, click or tap unlocks audio in Firefox, Safari, iOS Safari
      and Android Chrome, and the sound triggered by that same key is heard.
- [ ] Backgrounding the tab pauses and resumes the context without leaving it
      stuck suspended.
- [ ] An ADPCM bank written by Microsoft's own tools is read via
      `engine/audio/xwb_file.cpp`, and SDL3 native playback and Web Audio both
      play the test fixture `ping_adpcm.xwb`.

## Archived check logs

Historical dated run logs from October–November 2026 (`The live demo (M5), checked 2026-10-13`,
`Repeated play (BDP-18), measured 2026-10-29`, `Firefox sample checks (WEB#4)`,
`Safari sample checks (WEB#1)`, and `Browser comparison and window checks, 2026-11-20`) are preserved at Git tag `archive/evidence-2026`
(`git show archive/evidence-2026:docs/port/web-to-be-tested.md`).
Concise milestone outcomes remain in [web-as-built.md](web-as-built.md).
