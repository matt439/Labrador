# Backlog

The order of work: stories in four horizons, each with the exit criteria that end it. **This is the one file in `docs/product/` that is kept current**: tick a box in the same commit as the change that closes the story, and amend a horizon here rather than letting the work drift away from it. The other files are the design record of 2026-10-13 and are read as of that date.

Each line reads: id, MoSCoW, size, the persona it serves, title, and what it waits on. The reasoning for every placement is in the *why* under each horizon. The original stories are in [STORIES.md](STORIES.md); later additions have their scope and acceptance here.

## How the order was decided

Built from the ranked backlog after three corrections to its inputs. (a) Duplicates were merged before ranking: 23 groups fold 27 stories into their leads, so each piece of work appears once and capacity is not double-counted. (b) Every t_ref was checked against the cited text; 105 were corrected, and where a merge joined two incompatible readings (OCA-48/SM-39 on a backgrounded pad) the reading that matches the header's stated contract was taken. (c) The critique's 16 corrections and the owner's 2026-10-13 facts were applied: a physical XInput pad and an iPhone are owned, no Android phone; the MacBook Air stops at Big Sur; the iGPU needs AMD's driver before any adapter choice; ColourWars' math-split migration is done, so its next pin move is an ordinary bump. Horizons were then set by the earlier tests, in order: (1) does delay compound (change list, consumer CI, security route, agent brief); (2) does it serve the primary outside-cpp-adopter's evaluate-adopt-ship-keep path; (3) can one person with agents finish it on owned hardware. Now holds 35 stories in 20 commit batches, each one self-contained PR under the branch, PR, rebase-merge-on-green rule; only two are larger than S (OCA-68 L, OCA-11 M), and every owner-only step in Now is a sign-off or a repository setting rather than hardware. PHILOSOPHY.md amendments use separate PRs, each rebased on the last, so parallel agent branches never conflict on it. The planned order was: A (Now) OCA-05 + FES-03 + NMS-02, facts and permanence, no owner decision; B (Now, last) OCA-69 + OCA-67, the deletion rule, the settle criterion and the first 0.x tag, owner-worded; C (Next) OCA-08, the accessibility position in the UI section, owner-worded; D (Next) SM-03, the per-claim measurement decision in Performance and ratchet section 5, resolved independently of C on 2026-10-27; E (Later) SM-02, the four-core hold sentence at :691-693, after D; F (Later) SRL-14, T10 and The public face, only if the series is withdrawn. Dependency rules were checked mechanically: no dependency sits in a later horizon than its dependant or carries a weaker MoSCoW, so SM-02, SM-04, SM-05, SM-08, SM-14, BDP-04 and BDP-23 were promoted where a stronger story waits on them. Engine mechanism is added only where a present caller is recorded (PI-05, PI-11 after PI-10). No item adds an editor, scripting, 3D, online play or action mapping.

## Decisions only the owner can make

| Decision | Blocks |
|---|---|
| Decided 2026-10-27: the engine supplies input/UI mechanisms and games own accessibility choices; LineSweeper aims for keyboard/controller play, clear focus, readable contrast, reduced motion and the agreed palettes, with verified support and limitations stated | OCA-08, BDP-24, BDP-21, BDP-22, BDP-25 |
| Decided 2026-10-26: ColourWars' pin reaches each Labrador minor tag within a week of it being cut; its gameplay check is ColourWars' own, outside this repository | SM-36, PI-14 |
| Decided 2026-10-27: separate CPU phase and cadence p99s from GPU execution and pipeline latency; the ratchet document's section 5 owns the mapping and PHILOSOPHY cites it | SM-03, SM-01, SM-07, SM-02 |
| Decided 2026-10-27: retain minimal engine-focused ColourWars disclosure, with no private client paths, names or lines; recheck and file or withdraw the reports within that boundary | PI-09, PI-10, PI-11 |
| Decided 2026-10-27: iPhone evidence alone may lift the phone gate after SM-13 and BDP-09; Android is optional future evidence, not a prerequisite | BDP-10 |
| Decided 2026-10-27: keep the existing 4.3 MB on-demand phone fallback video | BDP-20 |
| Clarified 2026-10-27: the C++ introduction has substantial pre-production work but is unfinished; publish its actual scope and status, without claiming a completed engine API series | SRL-14, SRL-15, SRL-17, SRL-16 |
| Decided 2026-10-27: rename non-macro uppercase constants to snake_case across both repositories; retain CONVENTIONS and record the source migration | SRL-07 |
| Decided 2026-10-27: v0.3.0 gets the first complete immutable documentation snapshot; no earlier-release backfill; implement and verify versioning before cutting it, with no release date promised | SITE#3 |
| Decided 2026-10-27: the Windows samples/template default to per-monitor DPI awareness; implemented, and the reviewed 150% scaling run remains | OCA-66 |
| Decided 2026-10-30: the outside adopter's floor is someone with very little programming experience who wants to play around, not 'some C++'. Terminal commands and manual setup are acceptable, but every procedure has an exhaustive guide (every command in a copyable block, nothing to infer), which experienced users skip. Python is an acceptable tool prerequisite; no bundled installer. Many such readers will not clone with Git, so each release has a starter ZIP needing no Git: download, extract, build, play; Git stays the experienced route. This settles G96's direction without a C++ tutorial or a T10 rewrite | OCA-78, SRL-15 |
| Owner facts 2026-11-03: ColourWars' repository is public; a current MacBook Air is owned and replaces the 2013 machine as M3's Safari candidate, so the Big Sur ceiling no longer decides M3; the desktop drives its four QHD screens at 60 Hz, and one at 144 Hz with the other three unplugged; no Radeon GPU is available, because the desktop's integrated Radeon is switched off, so the named low tier cannot be measured on owned hardware until the owner re-enables it or names another tier (SM-01; decided 2026-11-03, below: re-enable it) | DOC#4, SRL-07, SM-09, WEB#1, WEB#2, BDP-07, SM-01, SM-07, PI-14 |
| Decided 2026-11-03: a check that can be written as a list is automated, and runs on every change it covers; the owner's manual testing is informal play on real hardware, reporting whatever looks wrong, not a scripted checklist. An acceptance criterion written as an owner checklist is re-planned as an automated suite plus, where only a person can judge (listening, a pad's feel, visible judder, real-device numbers), informal play | SITE#3, WEB#1, SM-09, SM-13, BDP-06, OCA-48, PI-21, WEB#2, WEB#3, WEB#5, BDP-07, REV#3, REV#8, REV#12, OCA-66 |
| Decided 2026-11-03: cut `v0.3.0` without waiting for the iOS Simulator acceptance job to pass reliably; `SITE#5` stays open as its own item and no longer gates a release | SITE#3, SITE#5 |
| Decided 2026-11-03: the desktop's integrated Radeon stays the named low tier, with no re-plan; the owner re-enables it in the BIOS at the next reboot, then AMD's driver and SM-01's adapter check follow. The primary persona is renamed "The Outside Adopter" from "The Outside C++ Adopter", keeping the id `outside-cpp-adopter` and every `OCA-` id (DOC#5). PHILOSOPHY's opening says outside users are served now, not 'eventually', with the reason; that none has yet appeared is PERSONAS' to record (DOC#6). The GitHub description now names Windows and desktop browsers (WebGL2) (DOC#7, done). OCA-18 closes on the 2026-10-31 agent runs, a person's use of the page being informal. PI-10 closes with every filed report answered; PI-11 stays parked until a request is filed (T1). OCA-45 closes on headless coverage of the slot choice plus informal play with the one owned pad, with no second pad and no ViGEm, recording that unplugging slot 0 has not been seen on hardware. SM-11 moves from Won't this time to Later; its work is WEB#10 | SM-01, SM-07, DOC#5, DOC#6, DOC#7, OCA-18, PI-10, PI-11, OCA-45, SM-11, WEB#10 |
| Decided 2026-11-16: select the eighteen bounded recommendations as Later's L66 to L83, with the scope, prerequisites and verification below. Selection authorises planned work; every story remains open until its implementation and acceptance land. | OCA-85 to OCA-92, SM-76 to SM-83, PI-22, PI-23 |
| Decided 2026-11-16: defer Random's move/expansion until a math-only rules caller needs it, and defer a wasm size gate until a measured download or startup target justifies a budget. Their [live review ledger](../review/2026-11-10/STATUS.md) retains the revisit conditions; neither gets an implementation story now. | REV#35, REV#53 |
| Decided 2026-11-16, second batch: select the fourteen bounded stories in L84 to L97. Keep vcpkg's default tool downloads; OCA-96 explains their expected output alongside its optional Visual Studio configuration route. Selection records future scope, not implementation or qualification. | OCA-93 to OCA-101, SM-84, SM-85, SRL-23, SRL-24, PI-24; REV#121 |
| Decided 2026-11-16, second batch: defer the debug panel, extra consumption routes, prebuilt samples, fuzzing and static-analysis tooling until their named needs or evidence arise. Their [live review ledger](../review/2026-11-10/STATUS.md) retains the individual triggers; no additional implementation scope is selected. | REV#43, REV#65, REV#66, REV#67, REV#68 |
| Decided 2026-11-16, third batch: select the eight bounded stories in L98 to L105. Keep non-Xbox controller qualification gated on a real controller; retain four native slots in this scope. Selection records future work and changes no implementation, dependency, hardware, release or service. | OCA-102 to OCA-108, SM-86 |
| Decided 2026-11-16, third batch: defer nine proposals and decline speculative easing, a tilemap/Tiled subsystem and a runtime font subsystem. The [feature candidates](../features/feature-candidates.md) and [engine comparison's current ledger](../survey/2026-10-27.md) retain the individual reasons and revisit triggers; existing post-processing and authored materials remain implemented. | GAP#2, GAP#3, GAP#5, GAP#7 to GAP#13; IDEA#8, IDEA#18 |
| Decided 2026-11-16, fourth batch: select the twelve bounded stories in L106 to L117. Layout labels follow the selected rebinding example; extra weekly configurations wait for native Release qualification. Reporting and release collection are explicitly invoked, and rebuild comparison neither publishes nor replaces assets. Selection is not implementation or execution. | OCA-109 to OCA-115, SM-87 to SM-91 |
| Decided 2026-11-16, fourth batch: retain the wide renderer text API and the existing UTF-8 conversion boundary; defer contact edges, named-frame animation, an unfocused render cap, small math helpers, texture repeat, pad identity and a shared fatal-error helper under their live owner records. | REV#56; IDEA#9, IDEA#12, IDEA#14, IDEA#19, REV#55, REV#59, REV#61 |
| Decided 2026-11-16, fifth batch: select the eleven bounded stories in L118 to L128. Starter browser build/test automation follows OCA-79; deployment automation waits for hosting, repository-visibility and credential choices. Factual agent-use disclosure comes from the owner, account/settings work begins with current read-only state, and browser/Simulator observations retain their qualification limits. SM-96 has an independent release-preparation lane for the actual candidate. | OCA-116 to OCA-119, SRL-25, SM-92 to SM-97 |
| Decided 2026-11-16, fifth batch: release verified batches without a fixed calendar or new per-module stability badges; retain Windows/browser scope rather than a whole-SDL window/audio port, and retain the explicit default WebGL hint. REV#156 still owns its factual wording repair. Defer the six remaining speculative or unqualified scopes under their live review records. | REV#74, REV#90, REV#156; REV#37, REV#71, REV#75, REV#77, REV#79, REV#83 |
| Decided 2026-11-16, final acceptance batch: separate unresolved choices from already-approved execution and acceptance. Owner-attended hardware acceptance with settled policy is blocked on session/device access; waiting means a named external event. Reclassification closes no acceptance. Group pad, Air/iPhone, audio and display play while retaining each row's evidence limits. | OCA-48, OCA-45, PI-21, SM-09, SM-14, WEB#3, REV#8, BDP-07, REV#3, OCA-66, SM-01 |
| Decided 2026-11-16, final acceptance batch: close Labrador's PI-14 coordination as delegated to ColourWars, preserving its candidate-only proof and SM-36 responsibility. Authorise OCA-79's dedicated public current-release starter proof/first push and SM-30's read-first Cloudflare gate convergence within the scope below; wait for the next respective deployments for SITE#4 and WEB#12. | PI-14, OCA-79, SM-30, SITE#4, WEB#12 |
| Decided 2026-11-16, final acceptance batch: select L129 to L131 for default Release refusal of known software Direct3D with an explicit truthful CI opt-in, a narrow render-device-unavailable exception category and mutable contact participants with a pinned dispatch contract. Amend SM-78 to offer its constructed scripted source alongside shipping XInput/web in the same library. Registry names/slots remain stable; forgetting or recycling them is declined. | SM-98, OCA-120, PI-25, SM-78; issues #122 to #125 |
| Decided 2026-12-13 (Adoption & Expansion Review, C1–C4): (C1) re-anchor primary persona in PERSONAS.md on C++20 / systems indie & test-first 2D developers (retiring the 2026-10-30 near-beginner floor); (C2) amend PHILOSOPHY T1 to treat unbuildable-above-the-seam 2D mechanisms as engine baseline (`GAP#1` non-Xbox pads, `GAP#3` game-owned render targets, `GAP#5` scissor/clip rects, `GAP#2` streamed Ogg Vorbis music, `GAP#6` filled primitives/`draw_triangles`, `GAP#12` load-time `stb_truetype` atlas baking, `OCA-76` RapidJSON writer + save-dir helper) — **Phase 4 implemented 2026-12-13**; (C3) adopt SDL3 behind `Window`, `GamepadReader` and `AudioDevice` to unlock native Windows/Linux/macOS, non-Xbox pads and zero-DLL audio (retiring `DirectXTK`/`xaudio2redist`) and remove `render/d3d12` (keeping D3D11, OpenGL 3.3/WebGL2, Vulkan, Null) — **Phase 3 implemented 2026-12-13**; (C4) archive frozen `docs/review/` on tag `archive/reviews-2026`, trim Starter ZIP to engine-only, support `FetchContent`/Template Repo/prebuilt Windows samples, publish scoped benchmarks, soften issue intake, enable Discussions, publish `SM-95` AI-use disclosure and launch publicly — **Phase 5 implemented 2026-12-13** (`FetchContent`, prebuilt Windows samples packager, scoped desktop benchmarks, website/TODO/BACKLOG reconciliation; `SM-95` published 2026-12-13; GitHub Discussions/Template Repo/public launch remain owner-only). | PERSONAS, PHILOSOPHY T1/T9, GAP#1–#3/#5/#6/#12, OCA-76, OCA-108, REV#65, REV#66, REV#75, REV#90, SM-95 |

`SITE#3` closed on 2026-11-03 under [the versioning policy](../website/versioning.md):
its qualification preceded the cut, and `v0.3.0`'s snapshot was published,
deployed and [checked](../website/versioning.md#publication-evidence-2026-11-03). Verified candidate builds,
versioned links and search, the release manifest, the snapshot archive,
assembly, CI verification, the release index and the version selector are
implemented and checked offline with fixtures;
[the policy's evidence](../website/versioning.md#candidate-build-evidence-2026-10-27)
distinguishes that fixture from an actual engine release. The selector, index
page and notice were qualified on assembled real snapshot output
[in headless Chrome](../website/versioning.md#headless-chrome-qualification-2026-10-27)
and [again in Chrome and Firefox](../website/versioning.md#rebuilt-fixture-qualification-2026-10-27),
as emulation. Since 2026-11-03 those checks are
[an automated suite](../website/versioning.md#browser-acceptance-suite) that CI
runs in Chrome, Firefox and Safari as required checks, with an axe-core WCAG
A/AA scan, and NVDA is heard announcing the notice. The owner decided on
2026-11-03 not to hold `v0.3.0` for the iOS Simulator, and the owner's iPhone
use that day, which found `SITE#4`, stands as the informal phone play; since
2026-11-05 the iOS Simulator is a required check as well (`SITE#5`). Immutable releases were enabled on 2026-10-27.

## Now

**Complete** — all 36 stories shipped in `v0.1.0`–`v0.5.0`.
Full completed checklists, batch notes and rationale are preserved at Git tag
`archive/evidence-2026` (`git show archive/evidence-2026:docs/product/BACKLOG.md`).

## Next

The remaining open/blocked stories in `Next` (47 completed
stories archived at tag `archive/evidence-2026`):

**Stories**

- [ ] **[SM-09](STORIES.md#sm-09)** Should · S · The Sole Owner-Maintainer · **Owner**: Record the MacBook Air's Safari ceiling, and play the demo in it if it can
- [ ] **[OCA-48](STORIES.md#oca-48)** Should · S · The Outside Adopter · **Owner**: One physical-pad session: trust the desktop pad mapping and know what a backgrounded game receives
- [ ] **[BDP-06](STORIES.md#bdp-06)** Should · S · The Browser and Phone Demo Player · **Owner**: Play the bundle page with the owned pad in Chrome during OCA-48's session
- [ ] **[OCA-45](STORIES.md#oca-45)** Should · S · The Outside Adopter: A one-player game that accepts the pad in whatever slot it is in — after OCA-44
- [ ] **[SM-01](STORIES.md#sm-01)** Should · S · The Sole Owner-Maintainer · **Owner**: Run the frame bench on the integrated Radeon, not the RTX 5080 — after SM-03

## Later

The remaining open, blocked, waiting and deferred stories in `Later`
(166 completed stories and 89
completed story detail blocks archived at tag `archive/evidence-2026`; see
[CHANGES.md](../../CHANGES.md) and `docs/verification/releases/` for what shipped).

**Stories**

- [ ] **[SM-07](STORIES.md#sm-07)** Should · M · The Sole Owner-Maintainer · **Owner**: Take and publish low-tier CPU phase/cadence p99s and separate pipeline-latency evidence — after SM-04, SM-05, SM-02, SM-01, SM-03
- [ ] **[SM-14](STORIES.md#sm-14)** Should · S · The Sole Owner-Maintainer · **Owner**: Serve a development page to a phone on my network
- [ ] **[SM-13](STORIES.md#sm-13)** Should · M · The Sole Owner-Maintainer · **Owner**: Record a real iPhone run of the development page and the live demo — after SM-08, using the SM-14 draft in the same session
- [ ] **[BDP-10](STORIES.md#bdp-10)** Could · XS · The Browser and Phone Demo Player: Lift the phone gate after the real iPhone and host layout pass — after SM-13, BDP-09
- [ ] **[BDP-07](STORIES.md#bdp-07)** Could · M · The Browser and Phone Demo Player · **Owner**: Smooth play on the displays visitors actually use — after SM-08
- [ ] **[OCA-66](STORIES.md#oca-66)** Could · S · The Outside Adopter: Declare per-monitor DPI awareness and review the template at 150% scaling
- [ ] **[PI-11](STORIES.md#pi-11)** Could · M · The Pinned Submodule Integrator: Stage the runtime files the engine makes my game need, without hand-keeping that list — after PI-10, OCA-60
- [ ] **[PI-21](#pi-21)** Should · M · The Pinned Submodule Integrator: Send controller vibration through the engine's input seam — [scope and acceptance](../review/colourwars-reports/vibration.md)
- [ ] **[SM-30](STORIES.md#sm-30)** Could · S · The Sole Owner-Maintainer: Converge the approved website build settings after reading current state — after SM-29
- [ ] **[OCA-108](#oca-108)** Should · L · The Outside Adopter: Use a qualified non-Xbox controller layer on Windows — blocked until a real non-Xbox pad is available
- [ ] **[SM-92](#sm-92)** Should · M · The Sole Owner-Maintainer: Audit current dependency alerts and qualify selected action-runtime updates
- [ ] **[OCA-119](#oca-119)** Could · S · The Outside Adopter: Know what Escape does when the browser owns full screen
- [ ] **[SM-97](#sm-97)** Could · M · The Sole Owner-Maintainer: Invoke an iOS Simulator game pilot without adding a recurring acceptance lane

### OCA-108. Qualify a bought non-Xbox controller layer with a real pad

Selected from `GAP#1` in
[the engine comparison](../survey/2026-10-27.md).

**Prerequisite:** a real non-Xbox controller is available for qualification.
This story is blocked until that hardware gate clears; synthetic or emulated
pad results do not close it.

**Acceptance**

- Select a bought platform controller layer, such as an appropriate Windows
  controller API or SDL's gamepad layer, behind the existing input seam.
  Use its mapping rather than hand-writing per-device controller mappings.
- Qualify the selected non-Xbox controller's axes, buttons, connection changes
  and supported vibration through the shipping reader and Application path.
  Retain the existing four-slot contract and document identity/mapping and
  unsupported-feature behaviour.
- Preserve the XInput and web paths and their contracts; update selected
  backend/dependency build guidance, notices, public contracts and CHANGES.md
  in the implementation that adds the layer.

**Boundaries and verification:** more than four native pads requires a
separate concrete caller and is not selected here. No game action map or
input-policy framework is added. Deterministic transport/mapping and
native-null integration checks complement a dated physical-pad session;
real controller acceptance remains distinct from the scripted backend.
Follow the input/app verification owners and affected consumer, dependency,
lint and website checks. This planning decision purchases no hardware,
installs no dependency and changes no live configuration.

The following twelve stories are the fourth decision batch selected on
2026-11-16. Implementation and qualification remain open; OCA-111 and SM-89
also wait for their named earlier stories.

<a id="oca-109"></a>

### SM-92. Audit dependency alerts and qualify action-runtime updates

Selected from [`REV#69`](../review/2026-11-10/FINDINGS.md#rev69).

**Acceptance**

- Read the repository's current dependency-alert/settings state and the
  selected actions' runtime/update requirements before proposing changes.
  Preserve the recorded rapidjson source identity and update inventory.
- Enable the selected dependency alerts as alerts-only where needed; do not
  add automatic dependency-update pull requests or automatic merging.
- Qualify deliberately selected action-version/runtime updates against their
  actual workflow behaviour and required checks, recording changed pins,
  dependencies and validation limits rather than assuming every old runtime
  label can be replaced mechanically.

**Boundaries and verification:** no account mutation or action update is
executed by this planning record. Fixture tests cover any settings-audit or
inventory tooling; read workflow diffs as changes to checks, retain fresh CI
evidence after an implemented update, and amend dependency/security guidance
where needed. Run local lint and the website gate.

**Status on 2026-11-20.** GitHub's dependency-alerts endpoint returned HTTP
204 and its automated-security-fixes endpoint returned `enabled: false`.
The selected alerts-only setting is in place. The November 17 handoff (`2026-11-17-overnight-handoff.md#completed-isolated-scopes-awaiting-integration`, *archived at tag `archive/evidence-2026`*)
identifies the prepared Action updates (`455d7be4`) and website dependency
repair (`7d8d1272`). Both are integrated. The local website gate passed its
219 tests and 196-page build, the two Chromium diagram checks passed, and the
lockfile audit reported zero advisories. The [Action record](../ops/action-runtime-updates.md)
holds the pinned revisions. The [hosted qualification](../ops/action-runtime-updates.md#hosted-qualification-2026-11-20)
records the passing required build and website workflows, cache restore and
save, artifact handoffs and master watch. On 2026-12-15 the weekly workflow's
passing run (`49205954310`) was added to that record, and on 2026-12-16 the
sanitizer workflow's passing run (`49733616593`) was added as well; retain a
hosted run of the optional starter browser recipe before closing this story.

<a id="sm-93"></a>

### OCA-119. Observe actual Escape behaviour in browser full screen

Selected from [`REV#93`](../review/2026-11-10/FINDINGS.md#rev93).

**Acceptance**

- Observe a real browser-owned full-screen session where Escape is also a
  game pause/quit binding, recording both actual full-screen exit and whether
  the game receives the key. Use a headed trusted-key route only after
  qualifying that it reproduces the browser action being tested.
- Attempt to retain a bounded automated regression for that qualified route;
  if synthetic/headless dispatch cannot reproduce the action, keep the
  remaining informal human-browser observation explicit.
- Update the guide with the observed behaviour and its browser/version scope,
  preserving existing tests of the full-screen flag and explicit exit calls.

**Boundaries and verification:** `document.exitFullscreen` or a dispatched DOM
event is not evidence of physical Escape behaviour. No Keyboard Lock or new
engine binding policy is selected. Retain the actual observation/driver
evidence, run any runner fixtures and qualified page test, and finish with
lint and the website gate; this planning record observes no browser session.

**Blocked, 2026-11-17:** the [headed attempt](../port/2026-11-17-browser-escape-attempt.md)
started an isolated Chrome 157.0.8103.78 window, but Computer Use could not
determine its URL confidently enough to enforce policy and stopped before
any trusted click or Escape. No full-screen session, browser exit or game-key
delivery was observed. Owned processes were closed; no alternate OS-input
route was attempted. A bounded headed runner option and offline argument
fixtures are retained for attended inspection, without claiming physical
input from DevTools keys. The observer prototype is not a qualified test.
Acceptance still awaits a qualified trusted-key route or informal human
browser observation; the story remains unchecked.

<a id="sm-94"></a>

### SM-97. Invoke an iOS Simulator game pilot

Selected from [`REV#152`](../review/2026-11-12-work-audit/FINDINGS.md#rev152).

**Acceptance**

- Provide an explicitly invoked pilot that loads and plays the game in the
  iOS Simulator's Safari, using a bounded route and recording simulator,
  browser, build and source identity with the actual results.
- Exercise the selected startup/play/quit and lifecycle checks that the
  simulator can support, preserving useful failure logs and naming omitted
  input, layout, audio or memory observations rather than assuming coverage.
- Keep the pilot distinct from the website's existing Simulator acceptance
  and from SM-13's real-iPhone qualification. A passing Simulator does not
  lift the phone gate or establish physical-device acceptance.

**Boundaries and verification:** no recurring/required CI lane or schedule is
selected. Verify the pilot's protocol through fixtures and an explicitly
invoked Simulator run, retain the evidence and integration limits, and run
affected tooling, lint and the website gate. No Simulator session starts as
part of this planning record.

**Integrated 2026-11-20.** The [pilot record](../port/ios-simulator-pilot.md)
retains the protocol fixtures and Windows refusal. Play, quit and lifecycle
qualification require an available iPhone Simulator with SafariDriver on a
Mac with Xcode. That run remains the acceptance gate.

The final acceptance batch of 2026-11-16 selected the following three stories.
v0.4.0 ships OCA-120's public exception type. The
November 17 handoff (`2026-11-17-overnight-handoff.md#completed-isolated-scopes-awaiting-integration`, *archived at tag `archive/evidence-2026`*)
identifies the retained backend mappings, mutable-contact commits and
Direct3D software-selection draft. The
[November 20 integration](../verification/2026-11-20-todo-integration.md)
records the combined local qualification and the remaining hosted evidence.

<a id="sm-98"></a>

### OCA-84. Write a post-processing shader in my game

Selected 2026-11-16 by the owner from P6 and the accepted E1 decision in
[the effects plan](../effects.md#12-decisions). A game's HLSL function owns its pixel
look; C++ owns when it is selected and the values it receives. The engine
owns the fixed material frame, compiled source formats and backend pipelines.

**Acceptance**

- `labrador_add_material(target name SOURCE path DEPENDS ...)` builds one
  HLSL pixel function into a generated `MaterialSource` header for every
  configured render backend. GL and WebGL2 use host dxc and spirv-cross;
  the optional vcpkg `materials` feature supplies those tools without adding
  them to default starter builds.
- A renderer copies the source into a stable `MaterialHandle`, selects one
  custom post pass, accepts its eight `float4` values, and restores the
  pipeline and selection after device or context loss. Invalid kinds,
  sources, handles and frame timing are refused with the caller identified.
- Tests cover observable custom output, parameter updates, overlay isolation,
  the return to built-in or direct rendering, and device/context restoration.
  Null records the material without compiling a GPU shader.
- The assembled starter builds a material from its own game folder natively
  and for wasm; consumer CI retains that path. An authoring guide gives the
  file, build and C++ steps and a broken material fails the build naming it.
- The authored-material checks pass in the required render configurations,
  alongside lint and the website gate. Full-suite results, baseline failures,
  measured device evidence and any unrun acceptance are stated separately.

This story does not add game-owned render targets, multi-pass chains,
per-draw materials, bloom or persistence. Their effects milestones retain
their own acceptance. HLSL pixel presentation and byte-header generation
are scoped explicitly under PHILOSOPHY T10 and T12; game behaviour stays C++.

**Implemented 2026-11-16.** All five native Debug suites pass; compiled game
materials pass the browser pixel and context-restoration checks, and both
assembled starter consumers build and run them. Lint and the website gate
pass. The [qualification record](../effects.md#16-game-material-implementation-amendment) distinguishes those results
from full browser suites, whose fullscreen and Firefox-startup failures also
reproduce on unchanged November 13 artifacts. The CI workflow retains the
material checks; its remote matrix and Release/device acceptance remain unrun
for this change.

<a id="sm-75"></a>

## Won't this time

Held on T1 and capacity grounds: each needs recorded demand, a regression it would have caught, or a decision, before it is worth one person's capacity

**Done when**

- Each item's revisit trigger is recorded in its why, and none is reopened until that trigger exists

**Lands as**

1. W (not scheduled): SM-28, OCA-04, OCA-47, BDP-19, SM-41 (SM-11 moved to Later's L57 on 2026-11-03)

**Stories**

- [ ] **[SM-28](STORIES.md#sm-28)** Won't (this time) · M · The Sole Owner-Maintainer: Catch a website accessibility regression in CI
- [ ] **[OCA-04](STORIES.md#oca-04)** Won't (this time) · L · The Outside Adopter · **Owner**: Watch the split-screen sample and the small samples run in a browser
- [ ] **[OCA-47](STORIES.md#oca-47)** Won't (this time) · M · The Outside Adopter: See three- and four-player layouts work
- [ ] **[BDP-19](STORIES.md#bdp-19)** Won't (this time) · S · The Browser and Phone Demo Player · **Owner**: Decide whether a best score survives, and if so keep it
- [ ] **[SM-41](STORIES.md#sm-41)** Won't (this time) · S · The Sole Owner-Maintainer: A component promotion rule that can be evaluated

<details><summary>Why each is placed here</summary>

| Story | Why |
|---|---|
| SM-11 | G70: a WebDriver BiDi runner is a second protocol to maintain. Revisit when a Firefox-only regression it would have caught is recorded; BDP-06's manual record is the fallback. *Amended 2026-11-03 by the persona re-review:* both reasons are overtaken. The BiDi runner exists (`tests/render/web/run_firefox.mjs`, its protocol held by `BrowserProtocolTests`) and has run five sample pages, so its maintenance cost is already paid; and the 2026-11-03 decision withdraws the manual-checklist fallback. What remains is adding LineSweeper and the bundle page and registering the runs as ctest entries when a Firefox is found (`WEB#10` in TODO.md). Moving the story out of Won't is the owner's reorder. *Moved to Later (L57) by the owner on 2026-11-03; its why is there now.* |
| SM-28 | G120: a CI accessibility scan buys axe-core (T9 says buy) but costs CI time. Revisit when a manual WCAG check finds a regression, or OCA-08's position names the site as an aim. Since 2026-11-03 axe-core is a dev dependency and the acceptance suite scans the versioning pages at WCAG A/AA in both themes; the whole-site scan of dist/ this story asks for is still open. |
| OCA-04 | G45 (merged with SRL-13): hosting more samples is an L bundle generalisation plus owner deploys. Revisit after SM-12's checks, SM-27's verify and a recorded request for a hosted second sample. |
| OCA-47 | G113: three- and four-player layouts exist and were extracted from a four-pane client (PHILOSOPHY.md:662-667); showing them is not urgent. Revisit with OCA-46's join screen. |
| BDP-19 | G85: whether a best score survives is a decision nobody has asked for. Revisit if the owner decides yes. |
| SM-41 | G126: a component promotion rule that can be evaluated. Revisit when a second client copies a component (PHILOSOPHY.md:603-611). |

</details>

## Deferred

Not in any horizon: each waits on something outside the backlog.

| Story | Why | Unblocked by |
|---|---|---|
| [SM-44](STORIES.md#sm-44) Record a real Android phone run of the development page and the live demo | No Android phone is accessible. This is optional future evidence and does not gate iPhone acceptance (owner decision 2026-10-27). | A borrowed Android phone; SM-14 written and SM-08 available, as SM-13 uses them |

## Risks to the plan

- Now holds 35 stories in 20 batches. It fits a few weeks only if each batch is one PR; split further and the branch, PR, green-CI, rebase-merge overhead crowds out the compounding items (OCA-68, OCA-11, OCA-73, SM-21). OCA-68's backfill (L) and OCA-11's consumer job (M) are the schedule risks inside Now.
- Owner review is the binding constraint, not agent time: every owner sign-off and repository setting in Now is made, amendment B has landed and `v0.1.0` is cut on it, and the hosted demo is redeployed and linked: Now is finished. Next's owner-gated batches (X3, X5, X6, X21, X25, X27) are where it binds now.
- PHILOSOPHY.md is touched by six PRs across three horizons. They are serialised A to F and each rebases on the last; a parallel branch that edits PHILOSOPHY outside that order will conflict and should be refused at review.
- The primary persona is unevidenced: no issues, analytics or independent adopter. Next spends real capacity on a stranger's ship path. Mitigation: most of Now is truth fixes that also serve the agents who read the same documents, and PI-09/PI-10 are the only stories backed by recorded demand.
- Doc edits can fail the website build by design: quoted lines and public header comments are read at build time. Header-contract stories (OCA-55, OCA-59, OCA-56) and the brief trim (SM-43) must fix any quoting page in the same commit.
- The consumer CI job adds build minutes and a vcpkg cold cache to every PR. If it is slow it will tempt someone to drop it; cache it deliberately and keep SM-21's documented contexts in place.
- Hardware-bound claims may stay open: the iGPU p99 needs AMD's driver first and may still need a code option if the per-app preference fails; the Big Sur MacBook Air's Safari may sit below the wasm-exceptions floor. *Amended 2026-11-03:* the current MacBook Air's Safari 27.0.1 is above that floor, and no Radeon GPU is available, so the low-tier p99 waits on the owner's SM-01 decision. *Decided 2026-11-03:* the owner re-enables the Radeon at the next reboot, so the AMD-driver risk applies again as first written. BDP-10 now waits only on the real iPhone and host layout checks; Android remains unverified without an accessible device.
- Windows Sandbox (OCA-61, PI-14) proves the loader and runtime requirements on a clean OS, but its default virtual GPU is the host's adapter behind a paravirtual driver (Release has no WARP fallback, so `--vgpu Disable` gives a loud refusal); G77's target-GPU half stays open until a real machine runs it.
- Linking the live demo widens its exposure before Safari, real phones and the player-facing failure messages are settled. BDP-23's flash check now precedes the link, and the platform statement names the phone gate plainly.

## What the adversarial review changed

A critic reviewed the first draft of this backlog; these are its corrections and how each was applied.

| Correction | Applied |
|---|---|
| Merge the 23 duplicate groups into their leads (orchestrator list) | Done. 27 stories folded (NMS-01, SM-37, BDP-01, SRL-01, SRL-13, PI-13, PI-06, PI-04, SM-33, PI-01, SM-34, PI-02, SM-35, PI-03, PI-07, SM-42, SRL-10, SRL-11, SRL-12, PI-12, SM-38, SM-39, NMS-05, FES-01, BDP-02, BDP-08, BDP-05). Each lead keeps its id, lists merged_from, takes the folded personas as also_serves, unions gap and journey ids (plus the journeys and gaps each group named), and carries a rewritten acceptance list that takes the folded stories' needed criteria. Folded ids appear nowhere in the backlog; every depends_on that named one was re-pointed at its lead. |
| Apply the 105 t_ref fixes from the citation check | Done: each listed story's t_refs replaced by its corrected list. For merged leads the corrected lists of lead and folded stories were combined and deduplicated by hand. OCA-01, not on the list, carried the same T6-for-page-wording misuse as NMS-01, so it took NMS-01's corrected refs. OCA-62's 'the bought edge carries its terms' was reworded in OCA-61's corrected form for the same reason. OCA-48 and SM-39's corrected refs contradict each other on a backgrounded pad; SM-39's reading (gamepad_reader.h:50-52 states an engine contract, so a failure is fixed in engine/input/xinput/) was taken and OCA-48's acceptance rewritten to match. |
| Critique 1: OCA-02/SM-37 misread PHILOSOPHY.md:663 as resting on 'no caller in this tree' | Applied. OCA-05 (lead of SM-37) amends only the factual sentence, keeps the passage's refusal of the caller-count argument word for word, says local_multiplayer strengthens 'the mechanism stays', and carries no owner decision. OCA-02 dropped its PHILOSOPHY criterion and lands in or after OCA-05's commit. |
| Critique 2: the matt_math.h risk and SM-36's why are stale; consider a pin move in Now | Applied with owner confirmation (ColourWars 77a7a7f; pin 4cefb68, 45 behind). The risk is deleted and replaced by a risk about the stale MEMORY.md index line. SM-36's acceptance and notes call the next move an ordinary bump. Considered for Now and placed first in Next instead: OCA-11 (Now) already supplies the consumer check the critique wanted, and the bump is cheapest once OCA-68's backfill (Now) and OCA-70's procedure exist. PI-14 follows it in Next. |
| Critique 3: G116-G151 unregistered | Void: register-final.json holds them (G124, G125, G148, G149 and the rest were checked by id). No story is marked 'unregistered gap'; the add_to_lead notes asking to register G124, G125, G148 and G149 were dropped for the same reason. |
| Critique 4: BDP-23's dependency points the wrong way and its method is unnamed | Applied. OCA-03 now depends on BDP-23; BDP-23 is promoted to Must (the Must link waits on it) and stays in Now because G118 is registered. Its acceptance names the method: LineSweeperCapture frames from a checked-in script, analysed frame by frame with the WCAG relative-luminance formula against WCAG 2.3.1's three-flashes threshold. |
| Critique 5: SM-12/BDP-02's Now exit criterion cannot be met (phone item; stale deploy step) | Applied. SM-12 (lead of BDP-02) ticks the server-side checks now, records the phone item under Chrome emulation labelled as such, links its real-phone half to SM-13, and rewrites the deploy step to name PersonalWebsite main plus npm run deploy. The Now exit criterion says 'server-side checks ticked'. |
| Critique 6: SM-01 skips the cheap precondition (AMD driver) | Applied with the owner fact (1002:13C0 on the Microsoft Basic Display Adapter; Windows' per-app GPU preference is a no-code route). SM-01 gains an XS first step: install AMD's driver, then try the per-app preference; a code option is argued in its own story only if that fails, read at device creation or launch. Size M to S, moved from Later to Next beside SM-03, owner-only. PI-14's iGPU criterion now records which driver it ran on. |
| Critique 7: SM-09/BDP-05 (Safari on the MacBook Air) belong earlier | Applied with the owner fact (Big Sur ceiling). SM-09, now the lead of BDP-05, moves to Next before OCA-28; it records the exact Safari ceiling from Apple's update source (the brief's 'Safari 14-ish' is to be confirmed, since Big Sur took later Safari releases) and plays the demo only if the ceiling meets the wasm-exceptions floor. OCA-28 and OCA-01 say 'checked on Safari X' or 'out of reach on owned hardware' rather than 'unchecked'. |
| Critique 8: SM-39 invents a no-pad constraint | Answered by the owner: a physical XInput pad is owned. SM-39 is folded into OCA-48, which moves from Later to Next with the 'blocked until a pad is to hand' text removed. BDP-06 moves to Next too and can share the session. SM-40 stays separate (no hardware needed). |
| Critique 9: NMS-04 would refuse the wasm presets on non-Windows hosts | Applied. The story was already scoped to x64-* presets; acceptance now also requires the wasm-* presets to carry no host condition and the docs to call them unverified, not refused, on a non-Windows host, with an optional recorded Linux configure attempt. |
| Critique 10: OCA-22 should precede OCA-20 | Applied. OCA-22 moves from Later to Next as Should, ranked before OCA-20, and OCA-20 depends on it; OCA-20's acceptance no longer has to explain the d3d11 default. |
| Critique 11: split OCA-37 (font terms) | Applied. OCA-37 becomes the disclosure (XS, Must, Now, in the sprites-and-fonts batch with OCA-34). Replacing the font is new story OCA-75 (M, Could, Next, owner decision), because it means regenerating and reviewing every golden and capture that draws text. |
| Critique 12: FES-03 is an amendment to a recorded decision, not an open owner decision | Applied. FES-03 cites CLAUDE.md's 'permanently out of scope' and needs an owner sign-off only; it is off the owner-decision blockers (listed as a sign-off) and lands in PHILOSOPHY amendment A with OCA-05. |
| Critique 13: four parallel PHILOSOPHY edits in Now will conflict | Applied and extended. All PHILOSOPHY amendments are sequenced as separate PRs: A (Now: OCA-05, FES-03, NMS-02), B (Now, last: OCA-69, OCA-67, owner-worded, with the first tag), C (Next: OCA-08), D (Next: SM-03, if it lands in PHILOSOPHY), E (Later: SM-02, after D), F (Later: SRL-14, only if withdrawn). The method states the order. |
| Critique 14: the consumer CI job would build against master | Applied to OCA-11 (lead of PI-06): the consumer takes the PR's own checked-out engine tree and runs from a short workspace path. Size stays M. |
| Critique 15: MoSCoW inconsistencies along dependency chains; OCA-60's unexplained OCA-29 dependency | Applied. SM-02 and SM-05 promoted to Should (SM-07), BDP-04 to Should (BDP-15); also SM-04 and SM-08 to Should and BDP-23 to Must, found by the same check. OCA-60 no longer depends on OCA-29. The build script checks every dependency for horizon and MoSCoW order and fails on a violation. |
| Critique 16: anti-persona and tertiary minors in Now while primary majors wait | Applied. FES-02, FES-04, SRL-02, SRL-04 and SRL-05 open Next (X4). FES-01 stays in Now inside OCA-06's README edit, SM-31 stays. The freed slots take OCA-37's disclosure and OCA-34 (G12 major). FES-04's note no longer asks to land in FES-03's commit; it completes the list in a follow-up PR that keeps FES-03's permanence markers. |
| Process gap: stories have no acceptance criteria | Void: stories.json has acceptance criteria on every story; the merged and edited stories carry rewritten ones. |
| Process gap: owner-only actions not separated from agent work | Applied: owner_only is set on 31 stories (decisions, repository settings, hardware in hand, the PersonalWebsite and ColourWars-side actions), and owner_decisions lists 16 decisions with what each blocks. Stories whose only change is owner_only are carried by owner_only_ids rather than repeated in changed_stories. |
| Critique unstoried item: the agent brief's narrative history | Added SM-43 (sole-maintainer, M, Next rank 1, depends on SM-22 and OCA-68), registered against G66 as the nearest gap; no registered gap covers the trimming itself. |
| Critique unstoried item: a host-site integrator embedding linesweeper.js | Added OCA-74 (outside-cpp-adopter, also serves browser-demo-player; S, Could, Later, depends on OCA-26 and OCA-23), registered against G142 and G51. Persona argued in its notes: a host integrator codes against a module contract on the adopter's ship-to-the-web journey, and the bundle is the shape an adopter copies. |
| Owner fact: iPhone owned, no Android phone | SM-13 (lead of BDP-08) becomes the iPhone run (title, i_want and acceptance rewritten) and leaves deferred for Later, with SM-14 (written in the same session) and SM-08 promoted to Should. The Android run is new story SM-44, deferred. BDP-10 stays deferred, needing SM-44 or the owner's decision that iPhone evidence suffices (an owner decision). OCA-54's note says 'not yet played on a real iPhone' is now closable. |
| Owner fact: physical XInput pad owned | OCA-48 (with SM-39) and BDP-06 move to Next; see critique 8. |
| Owner fact: MacBook Air runs up to Big Sur | SM-09 (with BDP-05) moves to Next and is sized S; see critique 7. |
| Owner fact: iGPU on the Microsoft Basic Display Adapter until AMD's driver is installed | SM-01's first step and PI-14's driver line; see critique 6. |
| Owner fact: ColourWars' math-split migration is done; pin 4cefb68, 45 behind | SM-36 reworded to an ordinary bump; risk replaced; OCA-68's backfill serves that bump; see critique 2. |
| Journey id 'oca-native-gamepad-local-play' (cited by SM-39 and SM-40, and named in the OCA-48 merge instruction) is not defined in journeys.json | Replaced by the defined journey oca-grow-a-game on OCA-48 and SM-40. |
