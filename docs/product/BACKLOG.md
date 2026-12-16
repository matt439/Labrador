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
| Decided 2026-11-16, third batch: defer nine proposals and decline speculative easing, a tilemap/Tiled subsystem and a runtime font subsystem. The [feature candidates](../feature-candidates.md) and [engine comparison's current ledger](../survey/2026-10-27.md) retain the individual reasons and revisit triggers; existing post-processing and authored materials remain implemented. | GAP#2, GAP#3, GAP#5, GAP#7 to GAP#13; IDEA#8, IDEA#18 |
| Decided 2026-11-16, fourth batch: select the twelve bounded stories in L106 to L117. Layout labels follow the selected rebinding example; extra weekly configurations wait for native Release qualification. Reporting and release collection are explicitly invoked, and rebuild comparison neither publishes nor replaces assets. Selection is not implementation or execution. | OCA-109 to OCA-115, SM-87 to SM-91 |
| Decided 2026-11-16, fourth batch: retain the wide renderer text API and the existing UTF-8 conversion boundary; defer contact edges, named-frame animation, an unfocused render cap, small math helpers, texture repeat, pad identity and a shared fatal-error helper under their live owner records. | REV#56; IDEA#9, IDEA#12, IDEA#14, IDEA#19, REV#55, REV#59, REV#61 |
| Decided 2026-11-16, fifth batch: select the eleven bounded stories in L118 to L128. Starter browser build/test automation follows OCA-79; deployment automation waits for hosting, repository-visibility and credential choices. Factual agent-use disclosure comes from the owner, account/settings work begins with current read-only state, and browser/Simulator observations retain their qualification limits. SM-96 has an independent release-preparation lane for the actual candidate. | OCA-116 to OCA-119, SRL-25, SM-92 to SM-97 |
| Decided 2026-11-16, fifth batch: release verified batches without a fixed calendar or new per-module stability badges; retain Windows/browser scope rather than a whole-SDL window/audio port, and retain the explicit default WebGL hint. REV#156 still owns its factual wording repair. Defer the six remaining speculative or unqualified scopes under their live review records. | REV#74, REV#90, REV#156; REV#37, REV#71, REV#75, REV#77, REV#79, REV#83 |
| Decided 2026-11-16, final acceptance batch: separate unresolved choices from already-approved execution and acceptance. Owner-attended hardware acceptance with settled policy is blocked on session/device access; waiting means a named external event. Reclassification closes no acceptance. Group pad, Air/iPhone, audio and display play while retaining each row's evidence limits. | OCA-48, OCA-45, PI-21, SM-09, SM-14, WEB#3, REV#8, BDP-07, REV#3, OCA-66, SM-01 |
| Decided 2026-11-16, final acceptance batch: close Labrador's PI-14 coordination as delegated to ColourWars, preserving its candidate-only proof and SM-36 responsibility. Authorise OCA-79's dedicated public current-release starter proof/first push and SM-30's read-first Cloudflare gate convergence within the scope below; wait for the next respective deployments for SITE#4 and WEB#12. | PI-14, OCA-79, SM-30, SITE#4, WEB#12 |
| Decided 2026-11-16, final acceptance batch: select L129 to L131 for default Release refusal of known software Direct3D with an explicit truthful CI opt-in, a narrow render-device-unavailable exception category and mutable contact participants with a pinned dispatch contract. Amend SM-78 to offer its constructed scripted source alongside shipping XInput/web in the same library. Registry names/slots remain stable; forgetting or recycling them is declined. | SM-98, OCA-120, PI-25, SM-78; issues #122 to #125 |
| Decided 2026-12-13 (Adoption & Expansion Review, C1–C4): (C1) re-anchor primary persona in PERSONAS.md on C++20 / systems indie & test-first 2D developers (retiring the 2026-10-30 near-beginner floor); (C2) amend PHILOSOPHY T1 to treat unbuildable-above-the-seam 2D mechanisms as engine baseline (`GAP#1` non-Xbox pads, `GAP#3` game-owned render targets, `GAP#5` scissor/clip rects, `GAP#2` streamed Ogg Vorbis music, `GAP#6` filled primitives/`draw_triangles`, `GAP#12` load-time `stb_truetype` atlas baking, `OCA-76` RapidJSON writer + save-dir helper) — **Phase 4 implemented 2026-12-13**; (C3) adopt SDL3 behind `Window`, `GamepadReader` and `AudioDevice` to unlock native Windows/Linux/macOS, non-Xbox pads and zero-DLL audio (retiring `DirectXTK`/`xaudio2redist`) and remove `render/d3d12` (keeping D3D11, OpenGL 3.3/WebGL2, Vulkan, Null) — **Phase 3 implemented 2026-12-13**; (C4) archive frozen `docs/review/` on tag `archive/reviews-2026`, trim Starter ZIP to engine-only, support `FetchContent`/Template Repo/prebuilt Windows samples, publish scoped benchmarks, soften issue intake, enable Discussions, publish `SM-95` AI-use disclosure and launch publicly — **Phase 5 implemented 2026-12-13** (`FetchContent`, prebuilt Windows samples packager, scoped desktop benchmarks, website/TODO/BACKLOG reconciliation; `SM-95` published 2026-12-13; GitHub Discussions/Template Repo/public launch remain owner-only). | PERSONAS, PHILOSOPHY T1/T9, GAP#1–#3/#5/#6/#12, OCA-76, OCA-108, REV#65, REV#66, REV#75, REV#90, SM-95 |

`SITE#3` closed on 2026-11-03 under [the versioning policy](../website-versioning.md):
its qualification preceded the cut, and `v0.3.0`'s snapshot was published,
deployed and [checked](../website-versioning.md#publication-evidence-2026-11-03). Verified candidate builds,
versioned links and search, the release manifest, the snapshot archive,
assembly, CI verification, the release index and the version selector are
implemented and checked offline with fixtures;
[the policy's evidence](../website-versioning.md#candidate-build-evidence-2026-10-27)
distinguishes that fixture from an actual engine release. The selector, index
page and notice were qualified on assembled real snapshot output
[in headless Chrome](../website-versioning.md#headless-chrome-qualification-2026-10-27)
and [again in Chrome and Firefox](../website-versioning.md#rebuilt-fixture-qualification-2026-10-27),
as emulation. Since 2026-11-03 those checks are
[an automated suite](../website-versioning.md#browser-acceptance-suite) that CI
runs in Chrome, Firefox and Safari as required checks, with an axe-core WCAG
A/AA scan, and NVDA is heard announcing the notice. The owner decided on
2026-11-03 not to hold `v0.3.0` for the iOS Simulator, and the owner's iPhone
use that day, which found `SITE#4`, stands as the informal phone play; since
2026-11-05 the iOS Simulator is a required check as well (`SITE#5`). Immutable releases were enabled on 2026-10-27.

## Now

Trust and clocks: the public face and the tree's records stop misleading readers and agents, the live demo is checked and one click away, Get Started and the template work as written, and every item whose delay compounds has landed

**Done when**

- CLAUDE.md and AGENTS.md are one brief with a build-time sync check, and the branch, PR, rebase-merge procedure is written in the tree
- web.md sections 7 and 9 and its [as-built record](../port/web-as-built.md) record the LineSweeper demo as live; its server-side deploy checks are ticked against the live URL, the phone item is recorded as emulated and linked to SM-13, a flash check of the top-out burst is recorded with its method, and only then is the demo linked from the README, the site and samples/linesweeper/README.md
- Every public page gives one platform answer (Windows and a desktop browser), with the browser pad's, touch's and phones' verification state disclosed
- No design document or published page contradicts the tree on split-screen, action mapping, the preset count, the template's neighbours or the exclusions' permanence (PHILOSOPHY amendment A), and GitHub detects the licence as MIT
- SECURITY.md exists with private vulnerability reporting enabled, and an issue template states the exhibit rule
- CHANGES.md exists with its rule, the merge procedure requires it, and its backfill covers every engine commit since ColourWars' pin 4cefb68
- Required checks survive a workflow edit, and a consumer-shaped project built against the PR's own engine tree is a required, green CI job
- Get Started, the template folder and the sprites-and-fonts guide are true as written, including the content tools and the template font's terms
- PHILOSOPHY amendment B has landed with the owner's wording: a checkable settle criterion, a deletion rule a public repository can follow, and the first 0.x tag with release notes linking CHANGES.md

**Lands as**

1. N1 Agent brief: merge procedure, then one brief with a sync check: SM-20, SM-22
2. N2 Demo records say live; server-side deploy checks ticked: SM-12
3. N3 Flash check of the top-out burst (before the link): BDP-23
   - N3b Calm the top-out by default, on the owner's strict reading of WCAG 2.3.1 (2026-10-13): BDP-23
4. N4 Link the live demo from README, site and LineSweeper README: OCA-03
5. N5 One platform statement, with the browser verification caveats: OCA-01, OCA-54
6. N6 PHILOSOPHY amendment A (first): facts and permanence: OCA-05, FES-03, NMS-02
7. N7 Why page points at the split-screen sample (after N6): OCA-02
8. N8 LICENSE says only what is true: OCA-07
9. N9 README and GitHub front door: OCA-06, OCA-10
10. N10 Concept pages say true things about the samples: SRL-03
11. N11 SECURITY.md and the request route: OCA-73, OCA-72
12. N12 CHANGES.md, its rule and the backfill to 4cefb68: OCA-68
13. N13 Required checks that survive a workflow edit: SM-21
14. N14 Consumer CI job against the PR engine tree: OCA-11
15. N15 Get Started pages true as written: OCA-09, OCA-17, OCA-14, OCA-16
16. N16 Template folder: comments and how to copy it: OCA-13, OCA-15
17. N17 Sprites and fonts guide: content tools and the template font terms: OCA-34, OCA-37
18. N18 Header contracts: layer_depth and collidable retirement: OCA-55, OCA-59
19. N19 Ledger fixes: STATUS box, Firefox claim, canonical host: SM-06, SM-10, SM-31
20. N20 PHILOSOPHY amendment B (owner-reviewed, last): deletion rule, settle criterion and first 0.x tag: OCA-69, OCA-67
21. N21 Replace the template font with JetBrains Mono Bold (the owner's choice, moved from Next's X9; after N17): OCA-75

**Stories**

- [x] **[SM-20](STORIES.md#sm-20)** Must · XS · The Sole Owner-Maintainer: Write the merge procedure into the tree
- [x] **[SM-22](STORIES.md#sm-22)** Should · XS · The Sole Owner-Maintainer: One agent brief, not two copies — after SM-20
- [x] **[SM-12](STORIES.md#sm-12)** Must · S · The Sole Owner-Maintainer: Make the records say the demo is live, and tick its server-side deploy checks against it
  *Amended 2026-11-03 by the persona re-review:* the ticks were taken against
  the `v0.1.0` deploy of 2026-10-13. The host repository's committed
  `BUILD.json` has since named a bundle built at `1e60fb2` (`v0.2.0`); the
  live page was not re-checked against it, and the record says a later
  deploy needs the checks run again. Under the 2026-11-03 decision that listable check is
  a script run after each deploy (`WEB#12` in TODO.md), not dated manual ticks.
  Later that day the owner deployed `v0.3.0` (`0f4f503`); the served
  `BUILD.json` and file hashes were compared, not the headers.
- [x] **[BDP-23](STORIES.md#bdp-23)** Must · S · The Browser and Phone Demo Player: Check the top-out burst against flash limits
- [x] **[OCA-03](STORIES.md#oca-03)** Must · S · The Outside Adopter: Try LineSweeper in my browser from the site and the README — after SM-12, BDP-23
- [x] **[OCA-01](STORIES.md#oca-01)** Must · S · The Outside Adopter: One answer to 'where does it run?' on every public page
- [x] **[OCA-54](STORIES.md#oca-54)** Should · S · The Outside Adopter: Know which browser pad and touch paths have met real hardware — after OCA-01
- [x] **[OCA-05](STORIES.md#oca-05)** Must · S · The Outside Adopter: Design documents say nothing that is false even as target
- [x] **[FES-03](STORIES.md#fes-03)** Should · S · The Full-Environment Seeker (anti-persona) · **Owner**: State the exclusions' permanence, the editor included, to match the recorded decision
- [x] **[NMS-02](STORIES.md#nms-02)** Should · XS · The Native Multi-Platform Shipper (anti-persona, for now): Published design pages do not read Vulkan's reach as support
- [x] **[OCA-02](STORIES.md#oca-02)** Must · S · The Outside Adopter: The Why page points me at the split-screen sample that ships — after OCA-05
- [x] **[OCA-07](STORIES.md#oca-07)** Must · XS · The Outside Adopter: My licence scanner sees MIT
- [x] **[OCA-06](STORIES.md#oca-06)** Should · XS · The Outside Adopter · **Owner**: The GitHub front door leads me to the site, not a private game
- [x] **[OCA-10](STORIES.md#oca-10)** Must · XS · The Outside Adopter: The README's consumer section is complete and points at a real consumer
- [x] **[SRL-03](STORIES.md#srl-03)** Must · S · The Sample-Reading Learner: Concept pages say true things about the samples they cite
- [x] **[OCA-73](STORIES.md#oca-73)** Must · S · The Outside Adopter · **Owner**: Report a vulnerability privately and know what input is trusted
- [x] **[OCA-72](STORIES.md#oca-72)** Should · S · The Outside Adopter: Ask a question or request an API change through a stated route
- [x] **[OCA-68](STORIES.md#oca-68)** Must · L · The Outside Adopter: Read what changed that affects my game, from the pin I am on — after SM-20
- [x] **[SM-21](STORIES.md#sm-21)** Must · S · The Sole Owner-Maintainer · **Owner**: Required checks that survive a workflow edit
- [x] **[OCA-11](STORIES.md#oca-11)** Must · M · The Outside Adopter · **Owner**: The project shape Get Started teaches is built against every engine change — after SM-21
- [x] **[OCA-09](STORIES.md#oca-09)** Must · S · The Outside Adopter: Get Started tells me the truth about long paths
- [x] **[OCA-17](STORIES.md#oca-17)** Should · XS · The Outside Adopter: Prerequisite and naming instructions that work as written
- [x] **[OCA-14](STORIES.md#oca-14)** Should · XS · The Outside Adopter: The 'dozen lines of CMake' claim matches the file and says what shipping adds
- [x] **[OCA-16](STORIES.md#oca-16)** Could · XS · The Outside Adopter: First-change sends me on to the guides
- [x] **[OCA-13](STORIES.md#oca-13)** Should · XS · The Outside Adopter: The template's comments describe public code and the current content rule
- [x] **[OCA-15](STORIES.md#oca-15)** Should · S · The Outside Adopter: The template folder tells me how to copy it and what changed — after OCA-13, OCA-68
  *Amended 2026-11-03 by the persona re-review:* the 23 entries in
  `samples/minimal/README.md`'s change list that lacked a commit id were
  back-filled on 2026-11-03. Since the rebase-merge rewrites a commit's id,
  the release preparation now back-fills the ids of entries added since the
  previous tag ([CONTRIBUTING.md](../../CONTRIBUTING.md)).
- [x] **[OCA-34](STORIES.md#oca-34)** Must · S · The Outside Adopter: Get the content tools and the commands to make sprites and fonts
- [x] **[OCA-37](STORIES.md#oca-37)** Must · XS · The Outside Adopter: Know whether I may ship the template font, before I copy it — after OCA-34
- [x] **[OCA-55](STORIES.md#oca-55)** Should · XS · The Outside Adopter: Know that layer_depth orders nothing
- [x] **[OCA-59](STORIES.md#oca-59)** Should · XS · The Outside Adopter: Know that a collidable must say how it is retired
- [x] **[SM-06](STORIES.md#sm-06)** Should · XS · The Sole Owner-Maintainer: Stop the low-tier STATUS box sending me after a fixed contradiction
- [x] **[SM-10](STORIES.md#sm-10)** Should · XS · The Sole Owner-Maintainer: Make web.md's Firefox claim match what was actually checked
- [x] **[SM-31](STORIES.md#sm-31)** Could · XS · The Sole Owner-Maintainer · **Owner**: One canonical host for the engine site
- [x] **[OCA-69](STORIES.md#oca-69)** Must · S · The Outside Adopter · **Owner**: Know how a public name leaves the engine
- [x] **[OCA-67](STORIES.md#oca-67)** Must · S · The Outside Adopter · **Owner**: Pin a named version and know what it promises — after OCA-68, OCA-69
- [x] **[OCA-75](STORIES.md#oca-75)** Could · M · The Outside Adopter · **Owner**: A template font I may ship without checking its terms — after OCA-37, OCA-34

<details><summary>Why each is placed here</summary>

| Story | Why |
|---|---|
| SM-20 | G65: the merge procedure lives only in the owner's memory, and agents carry out every other story here. One paragraph makes all of them cheaper and safer, so it goes first. |
| SM-22 | G66: two 602-line copies drift silently; a pointer or a sync check (T4, T5) stops every amendment being made twice. Lands with SM-20 and before SM-43 trims the brief. |
| SM-12 | G05 (merged with BDP-02): the records say the demo is not deployed when it is live. Server-side checks are tickable now; the phone item is emulated and its real-phone half linked to SM-13 (critique split). |
| BDP-23 | G118: the flash check must precede the link that widens the page's audience (critique reversed the dependency). Promoted to Must because the Must link waits on it; the method (LineSweeperCapture frames against WCAG 2.3.1) is named. |
| OCA-03 | G04 (merged with BDP-01, SRL-01): the live demo is the cheapest proof of the browser claim and is one page edit away (website-plan.md:90). Three placements, one commit. |
| OCA-01 | G02 (merged with NMS-01): pages disagree on where Labrador runs. One answer serves the primary persona's fit decision and the anti-persona's early exit; the Safari line stays 'not yet checked' until SM-09. |
| OCA-54 | G47 (merged with NMS-05's input.mdx part): disclose which browser pad and touch paths met real hardware. Rides the platform sweep's PR. |
| OCA-05 | G44, G03 (merged with SM-37): statements false even as target, published word for word. PHILOSOPHY amendment A, a factual edit with no owner decision (critique), lands first of the PHILOSOPHY PRs. |
| FES-03 | G99: PHILOSOPHY's 'for now' contradicts CLAUDE.md's recorded decision that an editor is permanently out. An amendment with an owner sign-off, not an open decision (critique); same PR as OCA-05. |
| NMS-02 | G102: published design pages read Vulkan's reach as support. Same PR as amendment A if PHILOSOPHY.md:395-404 is reworded; a site-side note otherwise. |
| OCA-02 | G03: the Why page says no sample draws a second view while local_multiplayer ships. Lands in or after amendment A so the page and PHILOSOPHY agree. |
| OCA-07 | G149 (merged with PI-13): a stale LICENSE paragraph breaks MIT detection and ships inside ColourWars' release ZIP. One paragraph. |
| OCA-06 | G55, G100 (merged with FES-01): the front door names a private game as proof and no exclusions. Rides the README edit; the About fields are owner-only settings. |
| OCA-10 | G07, G106: the README's consumer section is incomplete for the primary persona's adopt step. Same PR as the front-door edit. |
| SRL-03 | G36: concept pages say false things about the samples they cite, and the quote check cannot catch prose. |
| OCA-73 | G148 (merged with SM-42): a public repository with no private vulnerability route; delay compounds with exposure. The setting is owner-only. |
| OCA-72 | G21 (merged with PI-07): no stated route for questions and exhibit-backed requests. Same PR as SECURITY.md; PI-09 files into it in Next. |
| OCA-68 | G18 (merged with PI-01, SM-34, PI-02): no consumer-visible change list, and every merge without one widens the backfill (test 1). The backfill to 4cefb68 serves ColourWars' next ordinary bump. *Amended 2026-11-03 by the persona re-review:* the third criterion has one recorded failure, `0c15f34` (2026-10-21), which changed a comment in `engine/CMakeLists.txt` without a CHANGES.md entry or `not consumer-visible`; `v0.2.0`'s release audit caught it and CHANGES.md names it as the exception. Only that manual audit checks the rule; automating it is `CI#3` in TODO.md. *Amended 2026-11-05:* `CI#3` landed: the lint job checks each commit for an entry, the declaration or an exception CHANGES.md records (`tools/check_changes_rule.py`), and the release audit runs the same check over its range; whether a classification is right stays review's. |
| SM-21 | G134: required contexts are matrix strings held only in GitHub settings; renaming an entry wedges PRs. Must precede adding the consumer job's context. |
| OCA-11 | G08 (merged with PI-06): nothing builds the project shape Get Started teaches. The only M in Now; it consumes the PR's own engine tree from a short path (critique). |
| OCA-09 | G06: Get Started's long-path advice fails as written (seven C1083 failures observed). |
| OCA-17 | G58, G60: prerequisite and naming instructions that do not work as written. Same PR as OCA-09. |
| OCA-14 | G41: 'a dozen lines of CMake' is 64 lines with an Emscripten branch. Same PR. |
| OCA-16 | G56: first-change ends without sending the reader on. One link in the same PR. |
| OCA-13 | G40, G42: the template's comments point into private ColourWars code and describe the pre-92966b0 content rule. |
| OCA-15 | G43: the template folder has no copy instructions; its change list points at CHANGES.md rather than duplicating it (T4). |
| OCA-34 | G12 (major): no content tools or commands for sprites and fonts. Moved into Now by the critique, docs-only and XS-S. |
| OCA-37 | G107 (major): every adopter who copies the template copies a font whose terms NOTICE does not settle. The disclosure moves to Now (critique split); replacing the font is OCA-75, N21. |
| OCA-55 | G138: layer_depth orders nothing and the header does not say so where a caller reads it. |
| OCA-59 | G49: a collidable's retirement hook is a silent no-op by default. Same header-contract PR as OCA-55. |
| SM-06 | G64: the low-tier STATUS box sends readers after a contradiction already fixed. |
| SM-10 | G69: web.md overstates what Firefox checked. OCA-28 waits on it. |
| SM-31 | G57, G136: two hosts for the engine site; its delay compounds as links accumulate (critique kept it). The host setting is owner-only. |
| OCA-69 | G19 (merged with SM-35): the deletion rule cannot be followed in a public repository. Owner-worded; PHILOSOPHY amendment B with OCA-67. Must because the Must tag depends on it. |
| OCA-67 | G17 (merged with PI-04, SM-33): no named version to pin. The settle criterion and the first 0.x tag land together, last in Now, once the change list and deletion rule exist so the tag promises only what the process keeps. |
| OCA-75 | G107: replacing the template atlas with an openly licensed font (critique split from OCA-37). The owner chose JetBrains Mono Bold (SIL OFL) on 2026-10-13 and moved it into Now; the cost is reviewing every regenerated golden and capture that draws text. |

</details>

## Next

Pin, test, ship: an adopter moves a pin by procedure, tests their game, makes content, ships a Windows release with its runtime and notices, starts a browser build and reads a reference that gives the contract; the owned pad, Safari and iGPU checks are taken

**Done when**

- The agent brief is a current-state brief, its narrative history moved to dated documents
- A written pin-move procedure exists and ColourWars' pin has been moved with it once, as an ordinary bump
- The template has a test target and a --smoke-test check, both built by the consumer CI job, and a copyable CI recipe is published
- Content tools, premultiplied alpha and the audio formats that load on both platforms are documented, and the template font is either replaced or its replacement declined
- A Release package staged by the template's install rules has run on a clean Windows install, and its runtime requirement, notice list, OS and hardware floor and backend choice are stated
- An adopter can install the pinned Emscripten and add a browser build to their own project from public pages, with gl as the browser default, hosting requirements and an honest browser list
- Every game-facing reference page says how a game obtains the type, links the guide that teaches it and names members correctly
- The physical-pad session, the MacBook Air's Safari ceiling and the first iGPU step (AMD driver plus per-app preference) are recorded. *Amended 2026-11-03 by the persona re-review:* the Safari ceiling is recorded (SM-09); the pad session is informal play under the 2026-11-03 decision; the iGPU term waits on the owner's SM-01 decision, since no Radeon is available. *Amended again 2026-11-03 by the owner's decision:* the owner re-enables the Radeon in the BIOS at the next reboot, and the iGPU term then proceeds as written
- The accessibility position (PHILOSOPHY amendment C) is recorded, the bundle page a host serves is a ctest entry with its failure paths, and the ColourWars drafts are filed

**Lands as**

1. X1 Trim the agent brief to current state: SM-43
2. X2 Pin-move procedure page and running the engine suite at a pin: OCA-70, OCA-71
3. X3 ColourWars: pin cadence and the first ordinary bump (ColourWars repository): SM-36
4. X4 Small truths for the exclusion seeker and the learner: FES-04, FES-02, SRL-02, SRL-04, SRL-05
5. X5 Safari ceiling on the MacBook Air, and a play if it allows: SM-09
6. X6 Physical pad session, desktop and browser: OCA-48, BDP-06
7. X7 Template test target, smoke check, cold-cache record and CI recipe: OCA-29, OCA-30, OCA-12, OCA-33
8. X8 Content and audio guides: OCA-35, OCA-38, OCA-39, OCA-36
9. X9 Replace the template font: moved to Now as N21
10. X10 Windows notices and the template install rules: OCA-62, OCA-60
11. X11 Clean-machine run, OS and hardware floor, backend choice: OCA-61, OCA-64, OCA-65
12. X12 ColourWars release on a clean machine (ColourWars repository): PI-14
13. X13 Input and menus guides: OCA-44, OCA-45, OCA-49, OCA-52
14. X14 Settings and saves guide: OCA-53
15. X15 Reference: how a game gets each type: OCA-56
16. X16 Reference generator: names, audience marker, Explained in: OCA-58, SRL-08, OCA-57
17. X17 Browser preset defaults to gl or refuses at configure: OCA-22
18. X18 Adopter browser build: Emscripten install, the page and the template web files: OCA-21, OCA-20, OCA-19
19. X19 What a web host must send: OCA-23
20. X20 Which browsers can be promised: OCA-28
21. X21 PHILOSOPHY amendment C (owner-reviewed): accessibility position: OCA-08
22. X22 Demo accessibility note: BDP-24
23. X23 Bundle page in ctest, with its failure paths: BDP-03, BDP-04
24. X24 Engine revision for consumers: PI-05
25. X25 Per-claim measurement decision (PHILOSOPHY amendment D and ratchet section 5): SM-03
26. X26 iGPU first step: AMD driver and per-app preference: SM-01
27. X27 File the ColourWars drafts upstream: PI-09
28. X28 Reviews index and CI guards: SM-16, SM-19, SM-25

**Stories**

- [x] **[SM-43](STORIES.md#sm-43)** Should · M · The Sole Owner-Maintainer: A current-state agent brief, with its narrative history moved out — after SM-22, OCA-68
- [x] **[OCA-70](STORIES.md#oca-70)** Must · S · The Outside Adopter: Move my engine pin by a written procedure
- [x] **[OCA-71](STORIES.md#oca-71)** Could · XS · The Outside Adopter: Run the engine's own tests at my pin — after OCA-70
- [x] **[SM-36](STORIES.md#sm-36)** Should · S · The Sole Owner-Maintainer · **Owner**: A cadence for moving ColourWars' engine pin — after OCA-70, OCA-68
- [x] **[FES-04](STORIES.md#fes-04)** Should · XS · The Full-Environment Seeker (anti-persona): 'What Labrador is not' covers every want the seeker arrives with and names the alternatives — after FES-03
- [x] **[FES-02](STORIES.md#fes-02)** Could · XS · The Full-Environment Seeker (anti-persona): Get Started points at the exclusions before it asks for Visual Studio — after FES-04
  *Amended 2026-11-03 by the persona re-review:* the non-regression guard
  that "the five-step path keeps its five cards" was superseded on 2026-10-30
  by the starter-ZIP path (OCA-78), which has three steps and a separate Git
  route. The toolchain sentence and the exclusions link still come before the
  first step card, so the story's main criteria hold.
- [x] **[SRL-02](STORIES.md#srl-02)** Could · XS · The Sample-Reading Learner: Read Concepts without first building the minimal sample
- [x] **[SRL-04](STORIES.md#srl-04)** Could · XS · The Sample-Reading Learner: Examples page states LineSweeper's real reading size
- [x] **[SRL-05](STORIES.md#srl-05)** Could · XS · The Sample-Reading Learner: LineSweeper README's open question states how much the unchecked layer rule covers
- [ ] **[SM-09](STORIES.md#sm-09)** Should · S · The Sole Owner-Maintainer · **Owner**: Record the MacBook Air's Safari ceiling, and play the demo in it if it can
  Owner fact 2026-11-03: a current MacBook Air is owned. Its macOS and Safari
  versions, and a play of the live demo on it, are this story's record; the
  2013 machine's ceiling no longer decides whether M3 can close on owned
  hardware. Recorded 2026-11-03: macOS 27.0.1 and Safari 27.0.1, above the
  18.4 floor; the live demo loaded and was played briefly.
  *Amended 2026-11-03 by the persona re-review:* the ceiling half is met,
  since Safari 27.0.1 is above the 18.4 floor. Under the 2026-11-03 decision
  the scripted match, quit and replay is re-planned with `WEB#1` as an
  automated Safari run on a `macos-latest` runner (safaridriver, which the
  website workflow already uses), driving CI's `wasm-release` sample pages and
  bundle through frames, keys, quit and replay, plus the owner's informal play
  on the Air. If the runner's Safari has no usable WebGL2, that is recorded as
  the reason the drawing check stays informal on the Air.
  *Recorded 2026-11-05:* `WEB#1` landed as CI's `safari` job. Its first run,
  in Safari 26.6.2 on the hosted `macos-26-arm64` runner, had WebGL2 on a
  virtual Apple GPU, drew the six sample pages with a forced context loss and
  restore, keys and quit, and played, quit and replayed the bundle
  ([record](../port/web-to-be-tested.md#safari-sample-checks-web1)). Left:
  the owner's informal play on the Air.
- [ ] **[OCA-48](STORIES.md#oca-48)** Should · S · The Outside Adopter · **Owner**: One physical-pad session: trust the desktop pad mapping and know what a backgrounded game receives
  *Amended 2026-11-03 by the persona re-review, under the 2026-11-03
  decision:* the per-button and per-direction mapping criterion is met by
  SM-40's headless XInput translation test and leaves the owner's part. The
  owner's part is informal play of an `x64-release` sample with the physical
  pad, reporting anything wrong, plus one named observation: whether pad
  input reached the game while another window had focus. That observation,
  recorded with pad model, Windows build, date and commit but no per-button
  list, decides the remaining criteria: the `gamepad_reader.h` disclaimer
  replaced, the input guide's focus-loss note, or a defect in
  `engine/input/xinput/`.
  *Amended 2026-11-05 by SM-73:* the engine now decides the suspended case.
  A suspended XInput reader answers every slot disconnected, as the web
  reader did, and `gamepad_reader.h` states that one contract with no
  disclaimer. The session's observation checks it on the physical pad; it no
  longer chooses between the three outcomes above.
- [ ] **[BDP-06](STORIES.md#bdp-06)** Should · S · The Browser and Phone Demo Player · **Owner**: Play the bundle page with the owned pad in Chrome during OCA-48's session
  *Amended 2026-11-03 by the persona re-review, under the 2026-11-03
  decision:* the Firefox half is automated rather than played: a bundle mode
  for the existing BiDi runner, `tests/render/web/run_firefox.mjs`, serves
  `web-dist/linesweeper/` and plays, quits and plays again with the bundle
  page test's assertions, registered when a Firefox is found (`WEB#10`).
  *2026-11-05:* that half landed as `FirefoxLineSweeperBundlePageTests`.
  *2026-11-16:* hosted Firefox passed the bundle route on ANGLE/WARP.
  [Hosted Firefox evidence](../port/web-to-be-tested.md#hosted-browser-verification-2026-11-16).
  Whether DevTools can drive a real context loss and a real tab switch in
  Chrome was investigated for the same treatment (`WEB#14`): it can, and
  since 2026-11-04 the bundle and host page tests crash Chrome's GPU process
  and switch tabs ([M5](../port/web-to-be-tested.md#the-live-demo-m5-checked-2026-10-13)).
  Informal Chrome play with the physical pad remains in OCA-48's session.
- [x] **[OCA-29](STORIES.md#oca-29)** Must · M · The Outside Adopter: A test target for my game's rules from the start — after OCA-11
- [x] **[OCA-30](STORIES.md#oca-30)** Must · S · The Outside Adopter: A start-up smoke check for my Windows game — after OCA-29
- [x] **[OCA-12](STORIES.md#oca-12)** Should · S · The Outside Adopter: The first-build time and public-clone path are observed from a cold cache — after OCA-11
- [x] **[OCA-33](STORIES.md#oca-33)** Should · M · The Outside Adopter: A CI workflow I can copy for my game's repository — after OCA-29, OCA-30, OCA-11
- [x] **[OCA-35](STORIES.md#oca-35)** Must · XS · The Outside Adopter: Know that translucent textures must be premultiplied — after OCA-34
- [x] **[OCA-38](STORIES.md#oca-38)** Should · XS · The Outside Adopter: The guide's XWBTool command makes a bank that loads in the browser too
- [x] **[OCA-39](STORIES.md#oca-39)** Should · S · The Outside Adopter: Export my sounds in a format the engine accepts on both platforms — after OCA-38
- [x] **[OCA-36](STORIES.md#oca-36)** Should · S · The Outside Adopter: Copy a guide sample without broken paths
- [x] **[OCA-62](STORIES.md#oca-62)** Must · S · The Outside Adopter: Know the notices my Windows game must ship
- [x] **[OCA-60](STORIES.md#oca-60)** Must · M · The Outside Adopter: Know what files my Windows release needs and build a package — after OCA-62
- [x] **[OCA-61](STORIES.md#oca-61)** Must · S · The Outside Adopter · **Owner**: My release runs on a clean Windows machine — after OCA-60
- [x] **[OCA-64](STORIES.md#oca-64)** Should · S · The Outside Adopter: Know the minimum hardware and Windows my players need — after OCA-61
- [x] **[OCA-65](STORIES.md#oca-65)** Should · S · The Outside Adopter: Know which render backend to ship and what to do when a machine refuses it
- [x] **[PI-14](STORIES.md#pi-14)** Should · M · The Pinned Submodule Integrator: Coordinate the client's release qualification — **closed as delegated**; actual runs and records remain ColourWars' — after OCA-61, SM-36
  *Amended 2026-11-03 by the persona re-review:* the Radeon criterion is
  recorded as not run, since no Radeon GPU is available (owner fact
  2026-11-03), which the criterion allows; it no longer waits on SM-01. The
  pad match is informal play in OCA-48's session. Under the 2026-10-26
  decision the run and its record are ColourWars'. **Evidence reconciled
  2026-11-15:** ColourWars now records a 2026-11-13 Sandbox run of candidate
  `c61cb219af7d872c23b621567a320bb69aad3c60`, whose engine gitlink is
  `e7fc50e3bfc114979bcbb1841dca89401c860551` (`v0.3.0` plus nine commits).
  [REL#1 and REL#2](https://github.com/matt439/ColourWars/blob/f7b2652d3ebbed96278e4e30d10f96f5f5869f16/docs/releasing.md#sandbox-run-of-the-candidate-rel2)
  record the candidate ZIP's SHA256
  `736086e2d97b554242e904aec380df3ae078711e6181ed4200f5d8efb84c6534`,
  its match inside the guest, the opened game window, created save and
  `WM_CLOSE` exit 0. This supersedes the missing `v0.3.0`-era candidate-run
  evidence, not the public-tag ZIP or current-master acceptance: later code
  or content changes require a new candidate. The
  [ROAD#37 record](https://github.com/matt439/ColourWars/blob/f7b2652d3ebbed96278e4e30d10f96f5f5869f16/docs/feature-roadmap.md#windows-sandbox-run-of-the-release-zip-road37)
  supplies the preceding run's environment and limits, not another claim of
  physical-pad, audio, target-GPU or Radeon acceptance. No new Sandbox run
  was made for this reconciliation. **Closed as delegated, 2026-11-16:**
  Labrador's coordination is complete; ColourWars owns its current candidate
  qualification and the release/pin responsibility in SM-36. This closes no
  public-tag ZIP, current-master, physical-pad, audio, target-GPU or Radeon
  acceptance by implication. Listable checks stay automated; physical-pad
  acceptance remains informal play in OCA-48's session.
- [x] **[OCA-44](STORIES.md#oca-44)** Should · XS · The Outside Adopter: Know which controllers work on Windows and how slots are assigned
- [ ] **[OCA-45](STORIES.md#oca-45)** Should · S · The Outside Adopter: A one-player game that accepts the pad in whatever slot it is in — after OCA-44
  *Amended 2026-11-03 by the persona re-review:* the open criterion, a dated
  physical run with two pads after unplugging slot 0, cannot be made on owned
  hardware, which is one XInput pad. Proposed under the 2026-11-03 decision,
  for the owner to confirm: move the slot scan from `hello_state.cpp` into a
  pure function in `samples/minimal/rules` that takes the four slots' states
  and returns quit and the summed stick, and have MinimalTests assert it with
  only slot 1 or 3 occupied and with slot 0 empty after a disconnect, with no
  fake-reader seam added to engine `Gamepads`; the guide keeps quoting the
  loop. Any physical impression goes into OCA-48's informal pad play. The
  dated story's note that minimal has no test target is out of date:
  `samples/minimal/tests` exists.
  *Decided 2026-11-03 by the owner:* no second pad and no ViGEm. The story
  closes on headless coverage of the slot choice plus informal play with the
  one owned pad, recording plainly that the unplug-slot-0 path has not been
  seen on hardware. Checked the same day, that coverage does not yet exist:
  the scan is inline in `HelloState::update` and `ConfirmState`
  (`samples/minimal/states/`), and MinimalTests' only file,
  `motion_tests.cpp`, asserts motion alone. InputTests holds what the scan
  relies on, an absent pad reading neutral (`gamepad_tests.cpp`,
  `xinput_gamepad_tests.cpp`) and browser slot assignment
  (`standard_gamepad_tests.cpp`), but nothing asserts that a pad in slot 1
  or 3, or with slot 0 emptied, moves the greeting and quits. That pure
  function and its MinimalTests case remain before the box is ticked.
  *Coverage landed 2026-11-04:* `combine_pads` in
  `samples/minimal/rules/motion.h` takes the four slots' readings and returns
  the summed stick and quit; `HelloState::update` only reads the slots into
  it, and MinimalTests' "the only pad counts in whichever slot it is in"
  asserts a lone pad in slot 1 and in slot 3 quitting and moving the greeting,
  slot 0 emptied after an unplug, and no pad. `ConfirmState`'s A/B loop is
  unchanged. Left before the box is ticked: the informal one-pad play in
  OCA-48's session; the unplug-slot-0 path stays unseen on hardware.
- [x] **[OCA-49](STORIES.md#oca-49)** Could · XS · The Outside Adopter: The default disabled menu row looks unavailable
- [x] **[OCA-52](STORIES.md#oca-52)** Could · XS · The Outside Adopter: The menus guide routes me to the components I can copy
- [x] **[OCA-53](STORIES.md#oca-53)** Should · M · The Outside Adopter: Keep my players' settings and saves on desktop and in the browser
- [x] **[OCA-56](STORIES.md#oca-56)** Must · M · The Outside Adopter: Reference pages say how I get each type and what its parameters mean
- [x] **[OCA-58](STORIES.md#oca-58)** Should · S · The Outside Adopter: The Application and Colour reference pages are navigable and correctly named
- [x] **[SRL-08](STORIES.md#srl-08)** Could · S · The Sample-Reading Learner: The reference tells me which headers are for game code — after OCA-58
- [x] **[OCA-57](STORIES.md#oca-57)** Could · M · The Outside Adopter: From a reference page, reach the guide that teaches the type — after OCA-56, SRL-08
- [x] **[OCA-22](STORIES.md#oca-22)** Should · S · The Outside Adopter: A browser preset that omits the render backend gets GL or a named refusal at configure
- [x] **[OCA-21](STORIES.md#oca-21)** Should · S · The Outside Adopter: Install the Emscripten version the engine is built with
- [x] **[OCA-20](STORIES.md#oca-20)** Should · M · The Outside Adopter: Add a browser build to my own project — after OCA-22, OCA-21, OCA-11
- [x] **[OCA-19](STORIES.md#oca-19)** Could · XS · The Outside Adopter: Know what to do with the browser files the template copy brings — after OCA-20
- [x] **[OCA-23](STORIES.md#oca-23)** Should · S · The Outside Adopter: Know what my web host must send — after OCA-20
- [x] **[OCA-28](STORIES.md#oca-28)** Should · S · The Outside Adopter: Know which browsers my players can be promised — after SM-09, SM-10
  *Amended 2026-11-03 by the persona re-review:* the 'out of reach on owned
  hardware' branch assumed the 2013 MacBook Air and is dropped, and the story
  no longer waits for SM-09 to close. The Safari entry states what has run,
  with Safari and macOS versions and the date (Safari 27.0.1 on macOS 27.0.1,
  2026-11-03), and is updated when SM-09 or `WEB#1` records more. The public
  Safari sentences gain the macOS version in the commit that closes this story.
- [x] **[OCA-08](STORIES.md#oca-08)** Should · S · The Outside Adopter · **Owner**: Know what accessibility the engine gives my game and what is mine to do — after OCA-05
- [x] **[BDP-24](STORIES.md#bdp-24)** Could · XS · The Browser and Phone Demo Player: The demo says what it offers players with access needs — after OCA-08
- [x] **[BDP-03](STORIES.md#bdp-03)** Should · M · The Browser and Phone Demo Player: ctest loads and plays the bundle page a visitor gets
  *Amended 2026-11-03:* the tested page is the bundle's example, not the
  host's deployed page; the host page is checked by
  `LineSweeperHostPageTests` (`WEB#13`, 2026-11-04).
- [x] **[BDP-04](STORIES.md#bdp-04)** Should · M · The Browser and Phone Demo Player: The bundle page's failure paths are tested — after BDP-03
- [x] **[PI-05](STORIES.md#pi-05)** Could · S · The Pinned Submodule Integrator: The engine tells my build which revision of it I am shipping — after OCA-67
- [x] **[SM-03](STORIES.md#sm-03)** Should · XS · The Sole Owner-Maintainer · **Owner**: Assign separate measurements to CPU phases, cadence, GPU execution and pipeline latency
- [ ] **[SM-01](STORIES.md#sm-01)** Should · S · The Sole Owner-Maintainer · **Owner**: Run the frame bench on the integrated Radeon, not the RTX 5080 — after SM-03
  *Amended 2026-11-03 by the persona re-review:* the owner reported that no
  Radeon GPU is available; the desktop's integrated Radeon (1002:13C0) is
  switched off. This story, SM-07, Next's iGPU exit term and PHILOSOPHY's
  named low tier all assume it. The owner decides: re-enable it in firmware,
  so this story proceeds as written; re-plan SM-01 and SM-07, amending
  PHILOSOPHY's named low tier first with the decision as its reason; or
  record that the named tier cannot be measured on owned hardware.
  *Decided 2026-11-03 by the owner:* the first. The owner re-enables the
  integrated Radeon in the BIOS at the next reboot; then AMD's driver is
  installed and the bench's adapter check run, as written. No re-plan; the
  named low tier stands.
- [x] **[PI-09](STORIES.md#pi-09)** Should · S · The Pinned Submodule Integrator: Recheck and file or withdraw the live reports within the approved disclosure boundary — after OCA-72
- [x] **[SM-16](STORIES.md#sm-16)** Should · S · The Sole Owner-Maintainer: One index of reviews and which ledger is live — after SM-06
- [x] **[SM-19](STORIES.md#sm-19)** Could · XS · The Sole Owner-Maintainer: Gate the offline tooling tests in CI — after SM-21
- [x] **[SM-25](STORIES.md#sm-25)** Should · S · The Sole Owner-Maintainer: Pin the Vulkan SDK, record the browser, and detect drift on a schedule — after SM-21

<details><summary>Why each is placed here</summary>

| Story | Why |
|---|---|
| SM-43 | No registered gap (closest G66): the brief's narrative history fights CONVENTIONS' no-history rule and costs every agent context. Closed 2026-10-27: 680 lines to 274 initially, 285 at PR verification, with the original and relocation map in [the dated record](../2026-10-26-agent-brief-history.md#verification-and-remaining-acceptance). Local tooling, CMake, native and website checks pass; [PR #59](https://github.com/matt439/Labrador/pull/59) passes all thirteen required checks at head `0ed6b12`, including all 81 Python tests and the website's 21 tests and 146-page build. |
| OCA-70 | G20, G37 (merged with PI-03): no written pin-move procedure. Tested once on the walkthrough and once by SM-36's bump. Closed 2026-10-26: the guide *Move your engine pin*, linked from Start your own project's step 2, the guides index and the reference index. An agent followed it once, moving a v0.1.0 walkthrough project to v0.2.0; that walk found that a project started before the template's tests has no test presets, which the page now says. SM-36's bump is the second run. |
| OCA-71 | G38: the engine's suite at a pin. Rides OCA-70's page. Closed 2026-10-26: the page's last section. Run once in that walk at v0.2.0: 20 of 20 entries passed, and the consumer's and the submodule's `git status` were both clean afterwards. |
| SM-36 | G73: ColourWars' pin is 45 commits behind. The math-split migration is done (77a7a7f), so the first move is an ordinary bump; first in Next rather than Now because OCA-11 already supplies a consumer check and the bump is cheapest with OCA-68's backfill and OCA-70's procedure (critique considered Now). Closed 2026-10-26 on this side: the owner set the cadence, each new minor tag within a week of its cut, and ColourWars moved its pin to `v0.2.0` the day that tag was cut, with its CI green. Writing the rule down and any gameplay record are ColourWars' own and are not tracked here. |
| FES-04 | G99, G100: the exclusions list omits scripting, hot reload and community. Moved from Now to the top of Next (critique: anti-persona minors were crowding primary majors). |
| FES-02 | G100: Get Started asks for Visual Studio before pointing at the exclusions. |
| SRL-02 | G95: Concepts reads without building minimal. Moved to Next by the critique. |
| SRL-04 | G89: Examples misstates LineSweeper's reading size. Moved to Next by the critique. |
| SRL-05 | G90: the README's open question understates the unchecked layer rule. Moved to Next by the critique. |
| SM-09 | G28, G23 (merged with BDP-05): M3's cheapest open question, on owned hardware (Big Sur MacBook Air). Moved to Next before OCA-28 (critique). *Amended 2026-11-03:* the machine is now the owner's current MacBook Air (owner facts), so no Big Sur ceiling applies; see the story's amendment. |
| OCA-48 | G124, G125 (merged with SM-39): the owner has a physical XInput pad (owner fact), so the wait is gone. One session settles mapping and backgrounded input. |
| BDP-06 | G23: Firefox, the physical pad in the browser, a real tab switch and a real context loss. The pad is owned, so it moves from Later and shares OCA-48's session. |
| OCA-29 | G10 (major): no test target for a game's rules. The consumer job (OCA-11, Now) builds it. |
| OCA-30 | G11 (major): no start-up smoke check for a Windows game. |
| OCA-12 | G61: first-build time and the public-clone path are unobserved from a cold cache; OCA-11's cold-cache log can supply it. |
| OCA-33 | G110: no CI workflow an adopter can copy; shares steps with OCA-11. Closed 2026-10-26: the walkthrough's `ci.yml` ran unchanged in matt439/labrador-mygame, the walkthrough project at v0.2.0, green twice on windows-latest (runs 40242503246, cold cache, and 40242709388, cache restored); *Check your game in CI* links both. |
| OCA-35 | G12: translucent textures must be premultiplied, and nothing says so. Follows OCA-34 (Now). Closed 2026-10-25: the sprites guide says the engine does no premultiplication at load and that texconv's `-pmalpha` does it, and Troubleshooting has a fringe-or-halo entry that points there. |
| OCA-38 | G129: the guide's XWBTool command makes a bank the browser refuses. Closed 2026-10-25: the command has `-nc` and says why. XWBTool `may2026` was run on the sample's three WAVs; the engine's reader loads its bank, and refuses the same command without `-nc` as compact entries. |
| OCA-39 | G130: which sound formats load on both platforms. Closed 2026-10-25: the audio guide lists what the reader accepts and refuses, mono or stereo, the browser's rate range, the sample's format as the default, how to export PCM and MS-ADPCM, and the browser's memory cost. A 2,000 Hz bank was loaded in headless Chrome and failed as the guide says. MS-ADPCM was found to need `adpcmencode3`: XAudio2 refuses every block size FFmpeg's encoder can write. |
| OCA-36 | G13: guide samples borrow paths that break when copied. Closed 2026-10-24: the solid-rectangle recipe uses the engine's own white texture (`white_texture_name`), so no sample borrows LineSweeper's, and the collision, components and local_multiplayer READMEs each list the paths outside their folder they still use and what a copy does about them. |
| OCA-62 | G16 (major, merged with PI-12): no notice list for what a Windows game ships. |
| OCA-60 | G14 (major): no release-package guidance or install rules. The unexplained dependency on OCA-29 is removed (critique). |
| OCA-61 | G15 (major): nobody had run a release on a clean Windows install. Windows Sandbox is interactive and owner-run. Closed 2026-10-26: the template's release folder, built at `2fdb322`, passed its smoke test in Windows Sandbox (10.0.26100, no runtime DLLs in System32, a virtual GPU over the host's), recorded on *Ship a Windows release* and in the walkthrough's README. Whether it draws on a player's GPU needs a real machine. |
| OCA-64 | G105: the OS and hardware floors the code enforces are unstated. |
| OCA-65 | G150: which render backend to ship and what a refusal looks like. |
| PI-14 | G77. Windows Sandbox half run 2026-10-28: ColourWars CI's Release ZIP (ColourWars `26a249d`, engine `1e60fb2` = v0.2.0) on Windows 11 Enterprise 10.0.26100 with no Visual C++ runtime in System32 and no Visual Studio, through `tools/consumer_check/sandbox.py`'s configuration with a scripted run. The sandbox's GPU was the host's RTX 5080 passed through (paravirtual driver 10.0.26100.1150; host driver 32.0.16.1692), so the game drew rather than refusing. Synthetic keys reached a keyboard-seat match and its pause menu; closing the window exited 0. Not checked: a match with the owner's physical pad, the Radeon iGPU (SM-01), a non-paravirtual GPU; the record itself belongs in ColourWars. |
| OCA-44 | G121: which controllers work on Windows and how slots are assigned. Closed 2026-10-26: input and troubleshooting state XInput compatibility, system user slots and replug behavior; the website type check, 14 tests and build pass. |
| OCA-45 | G122: a one-player game that accepts the pad in whatever slot it is in. Implemented 2026-10-26: minimal greeting and confirmation scan all slots; native MinimalTests, MinimalSmokeTests and InputTests pass, and the guide quotes the loop. Still open for the required dated physical two-pad/unplug run; no such run is claimed. *Decided 2026-11-03 by the owner:* no two-pad run; it closes on a headless slot-choice test, not yet written, plus informal play with the one owned pad. |
| OCA-49 | G116: the default disabled row is indistinguishable. Closed 2026-10-26: default dim_gray (105) is below gray (128), an applied-paint luminance regression passes in native UiTests, the guide and CHANGES agree, and a generated palette was visually reviewed. Clang compiled the case; its link was denied replacing the existing UiTests.js output, so no browser/Node runtime pass is claimed. |
| OCA-52 | G111: the menus guide does not route to the components. |
| OCA-53 | G108 (major): settings and saves on desktop and in the browser. On 2026-10-24 its engine half, where a game may write, was split out as OCA-76 (Later); this story owns the guide and browser example. Closed 2026-10-27: the guide quotes a standard-library JSON writer, Unicode per-user Windows location, IDBFS preRun population and awaited sync. Native compile/link and website checks pass. After the earlier GPU startup denial and a reload-driver navigation fix, Chrome 156.0.8078.48 starts empty, writes volume 37 through C++, awaits sync and reloads to C++ reading {version: 1, volume: 37}. This establishes same-origin/profile reload persistence, not retention after eviction or cleared site data. |
| OCA-56 | G139 (merged with SRL-10): reference pages do not say how a game gets each type. Closed 2026-10-26: eight public headers now state input accessors/shell ownership, Text/Label font/resource/error/anchor/radian contracts, state initialization timing and camera arithmetic. Non-comment lines are unchanged. Independent implementation review, website validation, all five native backend builds and focused headless tests pass; clang compiles the affected browser sources, while its existing UiTests.js replacement is access-denied. |
| OCA-58 | G141 (merged with SRL-12): mislabelled members and an unreadable Colour page. Closed 2026-10-26: initializer calls no longer name fields, fields have individual anchors, and static constants use a compact list. Website check, 14 tests and build pass; generated Application has max_threads as its own h3 and Colour has a Constants entry with all heading anchors at most 41 characters. |
| SRL-08 | G93: which headers are for game code. Closed 2026-10-26: every published header has an explicit validated audience, reference pages show its marker and indexes group the audiences. Website type check, 21 tests and build pass; the four required helper pages show renderer-writer markers. |
| OCA-57 | G140 (merged with SRL-11): reference pages do not lead to the guide or concept that teaches them. Closed 2026-10-26: generated Explained in lists use authored guide/concept links, API code and source excerpts with the same link rules, deterministic ordering and edit invalidation. Website check, 21 tests and build pass; all six required reference pages show guide/concept links. Removal and render-order regressions are covered. |
| OCA-22 | G50: a browser preset defaults to d3d11. Moved from Later and ranked before OCA-20 (critique) so the adopter page needs no workaround. |
| OCA-21 | G46: installing the pinned Emscripten; also carries NMS-05's EMSDK and 6.0.12 criterion. |
| OCA-20 | G09 (major): no page for adding a browser build to an adopter's project. |
| OCA-19 | G39: what to do with the browser files a template copy brings. |
| OCA-23 | G51, G52: hosting requirements only in an internal plan, and a wrong claim about the MIME type. |
| OCA-28 | G23: which browsers can be promised. After SM-09 so Safari reads 'checked on X' or 'out of reach', and after SM-10 (Now). Two pages wait on it: the website's guides/browser.mdx and guides/web-host.mdx link Platform support in place of this statement, and are repointed to it in the commit that closes this story. Closed 2026-11-12: [Platform support](../../website/src/content/docs/why.mdx) lists Chrome, Edge, Firefox and Safari, each with how and when it was checked, Safari as 27.0.1 on macOS 27.0.1; it states no speed figure, and agrees with web.md section 9 once that records the Safari play of 2026-11-03. Both guides already link it. |
| OCA-08 | G119 (merged with SM-38). Closed 2026-10-27 with the owner's approved aim in [PHILOSOPHY, UI](../design/PHILOSOPHY.md#ui) and the public Menus guide's accessibility section. The engine supplies input, focus/navigation and browser Tab preservation; games own styling, contrast, palettes, actions, bindings and any rebinding. LineSweeper aims for keyboard/controller play, clear focus, readable contrast, reduced-motion options and the full-name palette groups in BDP-25. Its documentation states verified support, planned features and remaining limitations. BDP-24 supplies the demo note. BDP-22's reduced-motion option and BDP-25's palettes have since landed; the palettes' player validation and the hardware checks remain open. |
| BDP-24 | G119. Closed 2026-10-27: the packaged host page has a visible support/limitations note referenced by Play and each fresh canvas, and the sample README agrees and assigns planned palettes to LineSweeper. The rebuilt Release bundle-page test passes note visibility/reference, replay and real browser Tab focus checks. Two desktop-width captures were reviewed; this is local bundle verification, not a live-site deployment or physical-controller, real-phone or screen-reader acceptance. [Evidence](../port/web-as-built.md#packaged-page-verification-2026-10-27). |
| BDP-03 | G33 (major): the page hosts serve had no automated test. Closed 2026-10-27: following the initial GPU startup denial, all 31 `wasm-release` entries pass locally in Chrome 156.0.8078.48 on the RTX 5080. The [PR #59 wasm job](https://github.com/matt439/Labrador/actions/runs/40419996949/job/121911813526), at initial head `0fffdf1`, also passes and reports `LineSweeperBundlePageTests` passed in 6.62 seconds on Chrome 156 with SwiftShader. [Evidence and limits](../port/web-as-built.md#packaged-page-verification-2026-10-27). |
| BDP-04 | G33: the bundle page's failure paths. Closed 2026-10-27: `LineSweeperBundlePageTests` passes locally in Chrome 156.0.8078.48 within the 31-entry `wasm-release` run, including context loss/restore, truncated-wasm failure and captured-config `onError` recovery UI. [Evidence](../port/web-as-built.md#packaged-page-verification-2026-10-27). The earlier GPU startup denial is superseded for this local check; no hosted or physical-device acceptance is added. |
| PI-05 | G53: no engine revision a consumer can stamp; two present callers (the web bundle and a client). The first tag (Now) gives the fallback value. Closed 2026-10-26: LABRADOR_SOURCE_REVISION exports a configure-time hash/dirty or unknown identity, with an own-root guard for archives. Offline checkout/consumer/dirty-refresh/worktree/unborn/archive/missing-Git and bundle fixtures pass; the existing CI lint job runs them. README documents reconfigure-before-packaging and the bundle build-time distinction. |
| SM-03 | G26. Closed 2026-10-27 by the owner's decision to split the measurements: [ratchet section 5](../performance/2026-09-19-g6f-ratchet.md#measurement-decision-sm-03) owns the field mapping; PHILOSOPHY's Performance section cites it. CPU update, recording/submission and frame-start cadence have separate p99s. GPU execution and pipeline latency require separate evidence with stated endpoints. The low-tier capture uses the existing presentation pacing and synchronised present; an unsynchronised seam option is not adopted (T5, T8). This Performance amendment was independent of OCA-08's UI position. SM-07 and the low-tier acceptance box remain open; no hardware result is added. |
| SM-01 | G01 (major): the bench cannot reach the iGPU. The XS first step (AMD driver, per-app preference, no code) moves it to Next beside SM-03 (critique, owner facts); a code option is argued only if that fails. *Decided 2026-11-03:* the owner re-enables the switched-off Radeon in the BIOS at the next reboot, so this first step stands. |
| PI-09 | G74. Closed 2026-10-27 within the owner's minimal engine-focused disclosure boundary. The original fifteen are withdrawn as already answered, with individual dispositions in the [reports table](../review/colourwars-reports/README.md#filing-recheck-2026-10-27). The two newer reports were rechecked at `1b3120b`: 23 is fixed with a failing-before/passing-after native activation regression, and 25 is accepted narrowly with implementation split into PI-21. Both answers use public engine evidence only, so no duplicate issue or private exhibit is needed. *Amended 2026-11-03 by the persona re-review:* the story's F8 criterion, a packaging request filed with the client's packaging scripts as its exhibit, was not met as written. F8 reached the engine only as report 15, whose staging half is answered as documentation only; the client kept the runtime-install half out of its filing, so no packaging request was filed. That half is left for PI-10 and PI-11 to decide or drop. |
| SM-16 | G29: one index of reviews and which ledger is live. Follows SM-06 (Now). Closed 2026-10-26: docs/review/INDEX.md maps every review entry to its live ledger or frozen disposition, owns remaining D3D12/Vulkan candidate tracking and links the verification limits. AGENTS points there; historical review README.md is unchanged. Local paths and anchors were checked. |
| SM-19 | G32: the offline tooling tests were not gated in CI. Implemented 2026-10-26: the existing Windows lint job runs the tools unittest suite as a non-tolerated step beside the flash suite; priority 3 is tracked in STATUS.md. On 2026-10-27 all 81 local Python tests pass with no skips, superseding the earlier execution-policy blocker. Closed 2026-10-27: a throwaway head of [PR #74](https://github.com/matt439/Labrador/pull/74) at `fb67d6c` added one test that fails on purpose, and the [lint job](https://github.com/matt439/Labrador/actions/runs/40470680489/job/122076786279) went red at *Run the offline tooling tests*: 82 tests ran on windows-latest, the deliberate one failed, the step exited 1 and the job concluded failure. The throwaway commit was then replaced and never merged. |
| SM-25 | G133: the Vulkan SDK floats and drift is undetected. Implemented 2026-10-26: SDK 1.4.357.0 and its official SHA-256 are pinned, Monday 03:17 UTC forces the full CI matrix, and the page runner logs browser identity. On 2026-10-27 [LunarG metadata](https://vulkan.lunarg.com/sdk/home) confirms the pin/hash. After PR #59's hosted download received HTTP 403, a local GET with default urllib reproduces Cloudflare 403/error 1010; identifying the application as LabradorCI returns 200 from the same URL. The helper now sends that application identity. The exact pin/checksum and terminal handling of HTTP 403 are unchanged. The repaired [PR #59 Vulkan job](https://github.com/matt439/Labrador/actions/runs/40422181511/job/121919076713), at head `0ed6b12`, downloads the pinned SDK, verifies its SHA-256, installs it and passes 18 enabled tests. No scheduled run existed when checked on 2026-10-27. Closed 2026-11-03: the first [scheduled run](https://github.com/matt439/Labrador/actions/runs/41382891595), on 2026-11-02 at `aa8f5a2`, passed all twelve jobs; its Vulkan job downloaded 1.4.357.0 from LunarG, passed the SHA-256 check, installed it and passed 18 tests, and the browser pages logged Chrome/156.0.8078.80. |

</details>

## Later

The browser in depth for adopters, a kinder hosted demo, the measured low tier and phones, couch and text depth, and the maintainer's guards against drift

**Scheduling amendment, 2026-10-28.** Ready Later batches may run while Next
waits on hardware, a scheduled run or an owner session. Keep their order below,
skip only the items whose own prerequisites are unmet, and return to an earlier
item when its gate clears. This does not complete Next or relax its acceptance.
TODO's NOW names the next ready batches. Later
work includes code and tools as well as guides: the join screen (L19), working
settings and pointer menus (L20), text examples (L21), strict asset keys (L26),
verification tooling (L28/L29) and the new sample checks/examples (L35).

**Maintenance lane, added 2026-10-28:** L36 to L47 may run alongside the
product batches above, in their own order and with their own prerequisites.
They cover comment audits, source/test organisation and backend responsibility
reviews under [Code hygiene](../code-hygiene.md). This makes hygiene available
without waiting for all feature stories. A long cohesive file may receive a
keep verdict; an unproven backend split is reviewed before implementation.
L41 adds the bounded shared-table exception repair selected from the source
audit on 2026-10-29, with its acceptance below.
L42 follows it with direct regression coverage of the shared byte cursor.
L43 closes confirmed path-spelling gaps in the existing engine include wall.
L44 follows the next source audit's malformed-JSON boundary repair.
L45 takes its negative authored animation-count diagnostic next.
L46 repairs the existing StepPosition range guarantee for large periods.
L47 follows the next audit's sound-bank publication invariant.

**Contract follow-up, 2026-10-29:** SRL-17's source audit files SRL-22 within
L32, after the audit and before the glossary. Correcting a false bank-pointer
lifetime promise and missing unit/loan contracts gives callers firmer rules
for that explanation; this bounded documentation repair takes priority over
adding more tutorial prose. It selects no API redesign or runtime change.

**Onboarding amendment, 2026-10-30:** the owner lowered the adopter's floor
(Decisions only the owner can make) and required a starter ZIP that needs no
Git. L55 takes OCA-78 next, ahead of the ready-work order above; it waits on
no hardware or outside event. The Get Started pages were made exhaustive for
that reader first, in the commit that added this story.

The [feature candidates](../feature-candidates.md) add nineteen proposals
beyond the existing `GAP#` comparison: six from a read of the samples and
guides, and thirteen from the engine review of 2026-10-31 (`IDEA#7` to
`IDEA#19`). They need selection before implementation and
are not counted as ready stories. A selected proposal gets a story here, with
its acceptance and dependencies; the dated STORIES.md and comparison stay as
written.

**Shader authoring amendment, 2026-11-16:** the owner selected user-authored
post-processing shaders from the accepted E1/P6 scope in
[the effects plan](../effects.md). L65 takes OCA-84 independently of P4's game
render targets and P5's multi-pass chains. It builds on the existing scene
target, overlay boundary and built-in effects; those later mechanisms are
not prerequisites for one custom pixel function.

**Decision triage amendment, 2026-11-16:** the owner accepted eighteen
bounded recommendations from the reviews of
[2026-11-10](../review/2026-11-10/STATUS.md) and
[2026-11-12](../review/2026-11-12-work-audit/STATUS.md), selected below as L66
to L83 in their agreed order. Ready batches may proceed while existing Next
or Later hardware gates remain open; skip only a batch whose own prerequisite
is unmet. The texture query precedes atlas validation. Native MSVC Release
IPO must qualify before any default changes, and ASan must preserve its
failure tests and instrument dependencies consistently before a scheduled
lane is added. This selection changes no workflow, repository setting,
build default or runtime behaviour. All eighteen implementation boxes stay
unticked. `REV#35` and `REV#53` are deferred under the decisions above.

**Second decision triage amendment, 2026-11-16:** L84 to L97 follow the
accepted recommendations for adopters, sample teaching and bounded tooling.
They use the same ready-work scheduling rule as L66 to L83; existing hardware
gates do not block unrelated work. Keep the full engine in the starter while
making the assembled game's own files clear. The Visual Studio configuration
and command wrappers are optional routes alongside the documented manual
commands. Keep vcpkg's default tool downloads and explain their normal output
in OCA-96; there is no separate implementation story for `REV#121`.
SM-84 is a three-guide compilation pilot; wider rollout waits for its recorded
cost. OCA-98 teaches the existing Random API without reopening `REV#35`.
The five deferrals above retain their individual revisit triggers. All fourteen
new story boxes stay unticked; this selection changes no build, workflow,
installed software, release asset or runtime behaviour.

**Third decision triage amendment, 2026-11-16:** L98 to L105 follow the
eight accepted feature scopes in their agreed order, under the same
ready-work scheduling rule as the earlier batches. Copyable debug drawing
and camera following stay outside the engine's gameplay policy. Shared
pointer arithmetic takes page-authored target rectangles. WAV and in-memory
audio retain XWB support and require genuine implementation on every audio
backend; compressed streaming remains separate. Nominal monitor-rate metadata
is a platform-window fact, not a frame-rate measurement. OCA-108 is blocked
until a real non-Xbox controller is available for qualification; no emulated
pad closes that gate. Nine deferrals and three declines are recorded in their
owners with revisit triggers. All eight new story boxes remain unticked;
the earlier thirty-two stories and their order are unchanged.

**Fourth decision triage amendment, 2026-11-16:** L106 to L117 follow the
twelve selected scopes in their agreed order, under the same ready-work rule
as the earlier batches. Typed entry and rebinding are copied game-owned
examples; saves retain game-owned format and recovery policy. OCA-111 waits
for OCA-110's rebinding client, and SM-89 waits for SM-81's native Release
qualification and policy before extending scheduled coverage. Touch fixtures
do not establish real-glass acceptance. Keep the renderer's wide text API;
OCA-109 uses the existing UTF-8 conversion boundary when edited text changes.
The seven deferrals retain their triggers in
[Feature candidates](../feature-candidates.md) and
[the live review ledger](../review/2026-11-10/STATUS.md). All twelve new story
boxes stay unticked, and the earlier forty stories and their order remain
unchanged. No collector, workflow, account query, release rebuild or publication
runs as part of this planning selection.

**Fifth decision triage amendment, 2026-11-16:** L118 to L128 follow the
eleven selected scopes under the same ready-work rule. The selection made
OCA-116 conditional on OCA-79's starter repository proof and selected browser build/test automation,
with deployment automation deferred until its hosting, visibility and
credential choices are made. SM-95 waits for owner-supplied factual public
wording rather than invented assurances or a new contributor AI policy.
Settings changes, action updates,
iframe regression, image metadata and Simulator work keep the bounded scopes
below; selection starts none of their runtime, account or publication actions.
The three retained policies and six deferrals are recorded in
[the live review ledgers](../review/INDEX.md), with the factual WebGL wording
follow-up still open as REV#156. This selection left all eleven story boxes
unticked and the earlier fifty-two implementation stories and their order unchanged.

**Independent release-preparation lane:** SM-96 may prepare and qualify the
actual selected v0.4.0 candidate without waiting for the unimplemented stories
in L66 to L128. Its position in the list below records this selection rather
than making those stories release prerequisites. Preserve the existing first
six product priorities; release preparation has its own bounded evidence and
owner-cut handoff, and does not tag or publish as part of this record.

**Final acceptance and ownership amendment, 2026-11-16:** the owner accepted
the remaining policy calls and the status clarification recorded above.
Existing hardware acceptance stays open and unticked; a blocked attended
session is not an unresolved design choice. Do not turn informal play into
another manual checklist: automate listable behaviour and retain only the
actual physical, audible or visual observations in the owner records.

The shared acceptance groups are:

- **Pad play:** OCA-48 carries OCA-45 and PI-21's remaining informal native
  and Chrome play. Existing mapping, slot-choice and vibration transport
  coverage remains automated. The unobserved physical unplug-slot-0 path is
  still stated; no second-pad or ViGEm prerequisite is reintroduced.
- **Air and iPhone:** SM-09 retains informal play on the Air despite hosted
  Safari coverage. SM-14 is tried and corrected while serving SM-13's iPhone
  session; the real phone, layout, touch, memory and top-out terms stay open.
  Simulator evidence does not close them, and optional Android evidence does
  not become a prerequisite.
- **Audio:** WEB#3's listening and REV#8's actual endpoint loss/reappearance
  can share one attended session. Deterministic lifecycle/retry tests stay
  separate from what was heard and from retained-bank playback after a real
  endpoint transition.
- **Display:** BDP-07's automated real-display cadence capture, REV#3's real
  D3D11 factory-refresh transition and OCA-66's template play at actual 150%
  scaling may share a session. The owner judges visible judder and layout;
  each claim still needs its own recorded observations and identities.
- **Radeon readiness:** SM-01 remains blocked on the owner's firmware enable,
  AMD driver and a usable render/display-path proof identifying the actual
  Radeon in the bench's adapter check. SM-07's low-tier measurements follow
  only after that readiness; enumeration or RTX/software results do not
  substitute for the selected adapter.

This planning amendment made OCA-79 and SM-30 ready approved work in their
existing Later positions, within the scope below; it performed neither action.
OCA-79's later [hosted proof](#oca-79) is recorded with its result.
SITE#4 waits for the next documentation-site deployment before its informal
iPhone search, while WEB#12 waits for the next demo deployment before the live
automated bundle check. Neither waiting row authorises a deployment.

L129 to L131 follow the new engine scopes below. SM-78's selected scope is
amended in place to answer the same-library input-source requirement; it
remains unimplemented. The other earlier implementation stories retain their
order and the independent release-preparation lane remains available.
The [client-report owners](../review/colourwars-reports/README.md) record the
public-issue decisions and the stable-registry rider. No source, device run,
account setting, push, release, deployment or implementation acceptance changes
as a consequence of this planning record.

The registry rider of [issue #122](../review/colourwars-reports/scripted-pad.md)
selects no forgetting or recycling of names/slots. The existing empty-payload
replacement route may release a payload while retaining its stable name and
handle, subject to the documented borrowed-value lifetime before replacement.
If a game creates a new catalog for a different name set, it retires the old
catalog's handles rather than treating them as valid in the new catalog.
No new removal API or stale-handle guarantee is implied.

**Done when**

- The page contract, the LineSweeper bundle's factory contract, browser troubleshooting and the browser notices are public
- The demo's failure messages are written for players, it probes support before downloading, pauses on focus loss, honours reduced motion, offers the three agreed colour-vision-deficiency palette groups with their verification status stated, and every landing shadow meets 3:1 contrast
- Separate low-tier CPU phase and cadence p99s on the integrated Radeon are published with their pacing rule and cadence verdicts, and pipeline latency has its own evidence with stated endpoints; a blocked measurement records its reason and keeps the acceptance item open. *Amended 2026-11-03:* no Radeon GPU is available; this term waits on the owner's SM-01 decision. *Decided 2026-11-03:* the owner re-enables it at the next reboot, and the term stands as written.
- A real iPhone has played the development page and the live demo, with the LAN-serve procedure written in that session; a pacing method exists and runs on the owner's displays are recorded
- PI-10 has decided each filed report, and only then is the engine staging helper built or declined. *Amended 2026-11-03:* PI-10 is closed; the helper (PI-11) is parked, unbuilt and undeclined, until a request is filed (T1), so this term's second half stays open until then
- Golden regenerations leave a review trace, the five-backend-plus-wasm sweep is one command per area, and site preview and rollback are written down
- LineSweeper's documented layer boundary fails the build when crossed, and a copyable animation example uses the public sprite-sheet API
- The hygiene batches remove verified comment debt, organise independent test/tool responsibilities and record ownership-based keep/split decisions for backend candidates
- Invalid camera scales and integer conversions fail before undefined or silent behaviour, atlas bounds are checked against queried texture dimensions, and invalid collider data has an observable boundary result
- Short mouse clicks survive a fixed-update gap, games can answer native close requests, normally visible windows first reveal a completed frame, and games can read the platform's reduced-motion preference
- Texture dimensions, checked hex colours, the engine release/development identity and actionable consumer-dependency diagnostics are public, with a scripted native pad backend and a replaceable diagnostic sink
- Consumer build inputs follow the change-list rule, and compiler-free lint detects omitted tracked C++ sources without rejecting conditional sources
- Native MSVC Release IPO has recorded qualification before its defaults change; an ASan lane consistently instruments its dependencies and retains allocation-failure coverage before scheduled execution is introduced
- A beginner can identify which guide passages need a newer engine, follow the starter's own source and setup vocabulary, and distinguish their game files from the engine's look-alike sample
- The starter offers verified optional Visual Studio configuration and command wrappers while preserving the manual route and vcpkg's expected default downloads; a bounded guide-compilation pilot records its upkeep before expansion
- Existing APIs have a random-number example, measured text alignment, a spawn-and-retire sample route, an honest one-shape collision limit and ISO extra-key support; Release symbols, browser debugging and build-time reporting have bounded documented procedures
- Copyable collision outlines and bounded camera following demonstrate the existing primitives, a deterministic grid-sheet tool emits the existing schema, and pages share hit-test arithmetic while owning their target geometry and pointer policy
- PCM WAV files and caller-supplied samples work through the three audio backends with owned lifetimes, XWB compatibility and separately recorded endpoint, browser and listening evidence
- Platform-window metadata records the nominal monitor refresh where available, a game can set its native title and explicitly request a diagnosed icon, and a selected bought controller layer is qualified with a real non-Xbox pad while retaining the four-slot contract
- Copied typed entry, keyboard rebinding and save recovery preserve game-owned policy, stable binding tokens and existing data; best-effort key labels follow the rebinding example without changing saved identities
- Native/canvas cursor choices and copyable touch controls have explicit page ownership, with real-device evidence separated from deterministic interaction tests; selected-device texture limits improve oversized-upload diagnostics
- Native memory/startup and manually requested CI reports state their measurement limits, extra weekly configurations follow native Release qualification, release counters are collected only when invoked, and tag-named rebuilds compare recorded assets without publishing or replacing them
- A verified starter can opt into documented browser build/test automation while source-repository visibility and public output remain separate choices; deployment automation waits for its hosting, visibility and credential decisions. Selected dependency alerts/action updates are qualified from current state, and a cross-origin iframe regression checks the supported embedding contract without selecting a hosting account or compression rollout
- Existing captures supply repository/link-preview images, a generated quick reference points to exact contracts, unverified external-platform routes are labelled honestly, browser Escape behaviour is recorded, and contribution/agent-use copy reflects the bounded owner decisions
- The actual v0.4.0 candidate has refreshed release evidence independent of newly queued stories, and an explicitly invoked iOS Simulator pilot records only its own results while the real-phone gate remains open
- Normal Release Direct3D refuses known software adapters by default while explicitly opted-in CI still rasterises truthfully; genuine startup render-device absence has a distinct runtime-error category, and mutable contact responses retain deterministic pair dispatch and deferred destruction

**Lands as**

1. L1 Page contract for an adopter module: OCA-26
2. L2 Browser troubleshooting and the gesture rule: OCA-24, OCA-25
3. L3 Browser notices: OCA-63
4. L4 Check my page loads and quits: OCA-31
5. L5 LineSweeper bundle factory contract for other hosts: OCA-74
6. L6 Verify a web bundle before deploying: SM-27
7. L7 Demo failure paths a player can act on: BDP-15, BDP-16, BDP-17
8. L8 Demo controls, focus and phone instructions: BDP-11, BDP-12, BDP-13, BDP-14
9. L9 Demo contrast, reduced motion and colour-vision-deficiency palettes: BDP-21, BDP-22, BDP-25
10. L10 Phone fallback data use: BDP-20 (closed; existing on-demand video accepted)
11. L11 Play again stays fast: BDP-18
12. L12 Host page fits a phone held upright: BDP-09
13. L13 Local bench procedure, lock verdict and four-core hold (PHILOSOPHY amendment E): SM-04, SM-05, SM-02
14. L14 Take and publish the low-tier per-claim measurements: SM-07
15. L15 Headless XInput translation test: SM-40
16. L16 Browser pacing and phone top-out method: SM-08
17. L17 Use the LAN-serve draft in the real iPhone session (SM-14 and SM-13), then lift the phone gate (BDP-10, also after BDP-09)
18. L18 Pacing on visitors displays: BDP-07
19. L19 Couch play: join screen: OCA-46
20. L20 Settings screen and pointer menus: OCA-51, OCA-50
21. L21 Text beyond ASCII: OCA-41, OCA-43, OCA-42, OCA-77
22. L22 Background music cost: OCA-40
23. L23 Debugging, recording renderer and DPI: OCA-18, OCA-32, OCA-66
24. L24 Answer the filed reports, then staging: PI-10, PI-19, PI-11
25. L25 Request status labels: PI-08
26. L26 Integrator edge contracts: PI-15, PI-16, PI-17, PI-18, PI-20, PI-21
27. L27 Backend rationale out of game-facing pages: SRL-09
28. L28 Golden review trace: SM-23
29. L29 Pin procedures and configuration sweeps: SM-24, SM-17, SM-18, SM-15
30. L30 Hosted demo lag and site operations: SM-26, SM-29, SM-30, SM-32
31. L31 Platform support links and the non-Windows configure refusal: NMS-03, NMS-04
32. L32 C++ introduction status (documented; no withdrawal), the learner audit, contract fixes and glossary: SRL-14, SRL-15, SRL-17, SRL-22, SRL-16
33. L33 LineSweeper design notes and the constants rule: SRL-18, SRL-06, SRL-07
34. L34 A per-user data directory from the engine, once a second caller asks: OCA-76
35. L35 Enforce the sample's layers and exercise sprite-strip animation: SRL-19, SRL-20
36. L36 Comment audits and their bounded correctness follow-up: public contracts, backend rules, implementation/build prose and sample teaching: SM-45, SM-46, SM-47, SM-48, SRL-21
37. L37 Split independent render and cloud-tool test responsibilities: SM-49, SM-51
38. L38 Extract Win32 input translation from window lifetime: SM-50
39. L39 Separate website reference indexing, links and page assembly: SM-52
40. L40 Review backend ownership, repair confirmed exceptional paths, then take the selected pipeline cut: SM-53, SM-54, SM-55, SM-56, SM-57, SM-58
41. L41 Preserve sound-group registration after allocation failure: SM-59
42. L42 Pin the shared byte reader's boundary and byte-order contract: SM-60
43. L43 Normalize the engine include wall and pin its boundaries: SM-61
44. L44 Reject a raw NUL instead of accepting only a JSON prefix: SM-62
45. L45 Refuse negative authored animation counts before container sizing: SM-63
46. L46 Keep a valid StepPosition fraction below one after rounding: SM-64
47. L47 Keep sound-bank lookup and volume notifications consistent on failure: SM-65
48. L48 Keep effect-group assignment and notification membership consistent on failure: SM-66
49. L49 State the existing geometric navigation tie rule: SM-67
50. L50 Align audio loader and test documentation with current content: SM-68
51. L51 Refuse unrepresentable sprite-font glyph extents before narrowing: SM-69
52. L52 Clarify resource presence and retained handle contracts: SM-70
53. L53 Preserve representable animation-strip origins through intermediate arithmetic: SM-71
54. L54 Refuse non-finite stored font metrics before layout: SM-72
55. L55 Start a project from a release ZIP without Git: OCA-78
56. L56 The starter project's first push runs green on GitHub: OCA-79 (added 2026-11-03 by the persona re-review)
57. L57 The Firefox runner covers LineSweeper and the bundle page and registers as ctest: SM-11 (moved from Won't this time on 2026-11-03 by the owner; its work is `WEB#10`)
58. L58 Collide a round body: OCA-80 (selected from `IDEA#7` on 2026-11-04 by the owner)
59. L59 Open the window at any size: OCA-81 (selected from `IDEA#10` on 2026-11-04 by the owner)
60. L60 Draw a PNG without converting it: OCA-82 (selected from `GAP#4` on 2026-11-04 by the owner)
61. L61 Click, tap and drag the components gallery: OCA-83 (selected from `IDEA#6` on 2026-11-04 by the owner)
62. L62 Make backends keep their seam contracts and refuse content loudly: SM-73 (hygiene review H1, selected 2026-11-05 by the owner)
63. L63 Bound untrusted content and keep exceptions out of C callbacks: SM-74 (hygiene review H2, selected 2026-11-05 by the owner)
64. L64 Close the rest of the 2026-11-05 hygiene review: SM-75 (themes H3 to H17 and H19 to H21, selected 2026-11-05 by the owner)
65. L65 Write a post-processing shader in my game: OCA-84 (selected from effects P6 on 2026-11-16 by the owner)
66. L66 Refuse unsupported negative camera scales: OCA-85 (`REV#124`)
67. L67 Guard integer geometry conversions and division: SM-76 (`REV#130`)
68. L68 Keep a short mouse click through the next fixed update: OCA-86 (`REV#38`)
69. L69 Reveal a normally visible window after its first completed frame: OCA-87 (`REV#158`)
70. L70 Query a loaded texture's dimensions: OCA-88 (`REV#31`)
71. L71 Validate sprite-sheet frames against their atlas: SM-77 (`REV#30`, after OCA-88)
72. L72 Parse a hex colour with an explicit failure result: OCA-89 (`REV#34`)
73. L73 Let a game answer native window-close requests: OCA-90 (`REV#39`)
74. L74 Construct scripted pad input alongside shipping input in the same library: SM-78 (`REV#40`, issue #122)
75. L75 Route non-fatal engine diagnostics to a caller's sink: OCA-91 (`REV#41`)
76. L76 Read the platform's reduced-motion preference: OCA-92 (`REV#60`)
77. L77 Read the engine's release and development identity: PI-22 (`REV#45`)
78. L78 Diagnose a missing consumer dependency at configure: PI-23 (`REV#46`)
79. L79 Apply the change-list rule to consumer build inputs: SM-79 (`REV#142`)
80. L80 Detect tracked C++ sources omitted from CMake: SM-80 (`REV#51`)
81. L81 Qualify native MSVC Release IPO before changing defaults: SM-81 (`REV#36`)
82. L82 Establish consistent ASan instrumentation before scheduling it: SM-82 (`REV#49`)
83. L83 Report invalid collider data at the collision/scene boundary: SM-83 (`REV#57`)
84. L84 Identify guide passages newer than the released starter: OCA-93 (`REV#62`)
85. L85 Explain the starter's source and setup vocabulary for beginners: OCA-94 (`REV#119`)
86. L86 Give the assembled starter its own game-facing comments and README: OCA-95 (`REV#118`)
87. L87 Offer optional Visual Studio configuration and explain default tool downloads: OCA-96 (`REV#63`, `REV#121`)
88. L88 Wrap the starter's documented commands without installing tools: OCA-97 (`REV#120`)
89. L89 Compile a three-guide pilot against the assembled starter: SM-84 (`REV#133`)
90. L90 Teach Random through an engine-linked state and plain rule inputs: OCA-98 (`REV#136`)
91. L91 Align a measured text line with an explicit snapping choice: OCA-99 (`REV#32`)
92. L92 Spawn and retire one object in the collision sample: SRL-23 (`REV#44`)
93. L93 State the one-shape-per-CollisionObject limit: SRL-24 (`REV#80`)
94. L94 Name and translate the ISO extra keyboard key: OCA-100 (`REV#82`)
95. L95 Keep matching symbols for an optimised Windows Release: PI-24 (`REV#91`)
96. L96 Document browser-only C++ debugging and console output: OCA-101 (`REV#92`)
97. L97 Report build costs without machine-dependent failure gates: SM-85 (`REV#147`)
98. L98 Draw copyable collision-shape outlines with sprite quads: OCA-102 (`GAP#6`)
99. L99 Follow a player through a bounded dead-zone camera component: OCA-103 (`IDEA#4`)
100. L100 Generate grid sprite-sheet JSON deterministically: OCA-104 (`IDEA#5`)
101. L101 Load PCM WAV files and in-memory banks on every audio backend: OCA-105 (`IDEA#11`)
102. L102 Share hit arithmetic over page-authored pointer targets: OCA-106 (`IDEA#13`)
103. L103 Record nominal monitor refresh through the window seam: SM-86 (`IDEA#15`)
104. L104 Set a native window title and explicitly request an icon: OCA-107 (`IDEA#16`)
105. L105 Qualify a bought non-Xbox controller layer with a real pad: OCA-108 (`GAP#1`, blocked on controller availability)
106. L106 Copy a bounded desktop typed-text field: OCA-109 (`IDEA#1`)
107. L107 Copy game-owned keyboard rebinding with duplicate refusal: OCA-110 (`IDEA#2`)
108. L108 Show best-effort keyboard-layout labels without changing binding tokens: OCA-111 (`REV#58`, after OCA-110)
109. L109 Preserve valid saves across write and migration failures: OCA-112 (`IDEA#3`)
110. L110 Select native and canvas cursor shapes through the app seam: OCA-113 (`IDEA#17`)
111. L111 Copy held touch buttons and a stick region: OCA-114 (`REV#64`)
112. L112 Report selected-device texture limits and name oversized requests: OCA-115 (`REV#33`)
113. L113 Report native memory and first-frame timing with explicit endpoints: SM-87 (`REV#42`)
114. L114 Summarise CI failures through a manually invoked read-only report: SM-88 (`REV#50`)
115. L115 Extend weekly non-required configurations after native Release qualification: SM-89 (`REV#52`, after SM-81)
116. L116 Record aggregate release counters only when the owner invokes collection: SM-90 (`REV#54`)
117. L117 Compare a tag-named release rebuild without publishing assets: SM-91 (`REV#70`)
118. L118 Offer an opt-in starter browser build/test workflow: OCA-116 (`REV#48`, after OCA-79)
119. L119 Audit dependency alerts and qualify selected action-runtime updates: SM-92 (`REV#69`)
120. L120 Exercise cross-origin iframe embedding as a regression: SM-93 (`REV#72`)
121. L121 Reuse existing captures for repository and link-preview images: OCA-117 (`REV#73`)
122. L122 Generate a curated common-task API quick reference: SRL-25 (`REV#88`)
123. L123 State the unverified external-platform boundary: OCA-118 (`REV#89`)
124. L124 Observe actual Escape behaviour in browser full screen: OCA-119 (`REV#93`)
125. L125 State a bounded outside-contribution policy: SM-94 (`REV#94`)
126. L126 Publish owner-supplied agent-use wording: SM-95 (`REV#76`, blocked on wording)
127. L127 Refresh the actual v0.4.0 candidate's release preparation: SM-96 (`REV#149`, independent release-preparation lane)
128. L128 Record a manually invoked iOS Simulator game pilot: SM-97 (`REV#152`)
129. L129 Refuse known software Direct3D by default and preserve explicit software CI: SM-98 (`REV#104`, issue #125)
130. L130 Distinguish genuine startup render-device unavailability: OCA-120 (issue #123)
131. L131 Expose mutable contact participants with a pinned dispatch contract: PI-25 (issue #124)

**Stories**

- [x] **[OCA-26](STORIES.md#oca-26)** Should · S · The Outside Adopter: One public statement of what my page owes the engine module — after OCA-20
- [x] **[OCA-24](STORIES.md#oca-24)** Should · S · The Outside Adopter: Troubleshoot my browser build — after OCA-20
- [x] **[OCA-25](STORIES.md#oca-25)** Could · XS · The Outside Adopter: Know that a one-shot sound before the first gesture is dropped in a browser
- [x] **[OCA-63](STORIES.md#oca-63)** Could · S · The Outside Adopter: Know the notices my browser build must ship — after OCA-62
- [x] **[OCA-31](STORIES.md#oca-31)** Could · S · The Outside Adopter: Check my game's page loads and quits — after OCA-20
- [x] **[OCA-74](STORIES.md#oca-74)** Could · S · The Outside Adopter: Embed the LineSweeper bundle on my own site from a published contract — after OCA-26, OCA-23
- [x] **[SM-27](STORIES.md#sm-27)** Could · S · The Sole Owner-Maintainer: Verify a web bundle before deploying it, from this repository — after PI-05
- [x] **[BDP-15](STORIES.md#bdp-15)** Should · S · The Browser and Phone Demo Player: Failure messages a player can act on — after BDP-04
- [x] **[BDP-16](STORIES.md#bdp-16)** Could · S · The Browser and Phone Demo Player: A graphics context that never comes back offers a way forward — after BDP-04
- [x] **[BDP-17](STORIES.md#bdp-17)** Could · S · The Browser and Phone Demo Player: Know before downloading that my browser cannot run the game — after BDP-04
- [x] **[BDP-11](STORIES.md#bdp-11)** Could · S · The Browser and Phone Demo Player: The game pauses when it loses my keys
- [x] **[BDP-12](STORIES.md#bdp-12)** Could · S · The Browser and Phone Demo Player: One complete, consistent list of controls on the page and in the game
- [x] **[BDP-13](STORIES.md#bdp-13)** Could · XS · The Browser and Phone Demo Player: A phone sees phone instructions, not keyboard ones — after BDP-12, BDP-03
- [x] **[BDP-14](STORIES.md#bdp-14)** Could · XS · The Browser and Phone Demo Player: A controller lifts the phone gate, as the page says it will
- [x] **[BDP-21](STORIES.md#bdp-21)** Could · S · The Browser and Phone Demo Player: A landing shadow I can see for every piece — after OCA-08
- [x] **[BDP-22](STORIES.md#bdp-22)** Could · S · The Browser and Phone Demo Player: Fewer sparks when I have asked my system for reduced motion — after BDP-23
- [x] **[BDP-25](#bdp-25)** Could · M · The Browser and Phone Demo Player: Select palettes intended for Protanomaly / Protanopia, Deuteranomaly / Deuteranopia and Tritanomaly / Tritanopia
- [x] **[BDP-20](STORIES.md#bdp-20)** Could · XS · The Browser and Phone Demo Player: Keep the existing 4.3 MB on-demand phone fallback video
- [x] **[BDP-18](STORIES.md#bdp-18)** Could · S · The Browser and Phone Demo Player: Playing again many times stays fast and keeps the graphics — after BDP-03
- [x] **[BDP-09](STORIES.md#bdp-09)** Could · S · The Browser and Phone Demo Player: The host page fits a phone held upright — after BDP-03
- [x] **[SM-04](STORIES.md#sm-04)** Should · S · The Sole Owner-Maintainer: A local run procedure for LineSweeperFrameBench
  Closed 2026-10-29: [the local procedure](../performance/local-frame-bench.md)
  lists the required and chosen arguments, presentation pacing and the
  `x64-release-d3d12`/`x64-release-vulkan` builds in one pasteable block that
  also records the adapter, driver, display mode and commit. Followed verbatim
  at `71b6af3` on the RTX 5080, it wrote complete 3,600-frame results for both
  backends with no other step. Desktop evidence only; SM-07's Radeon run stays open.
- [x] **[SM-05](STORIES.md#sm-05)** Should · S · The Sole Owner-Maintainer: Apply the ratchet's lock verdict to a non-NVIDIA local run — after SM-04
  Closed 2026-11-01: `python -m tools.cloud_performance analyze-local`, in
  [the local procedure](../performance/local-frame-bench.md#reading-a-run),
  applies the unchanged verdict function and pooled summaries to local
  results without the EC2 host attestation, checking each result against its
  own contract. In `tools/tests`, synthetic Radeon results with vendor
  `0x1002` and no `nvidia-smi` get `presentation_wait_candidate` and
  `work_limited` verdicts and pooled p99s, and the command prints a verdict
  and p99s; inside otherwise valid EC2 evidence, `analyze` still refuses the
  vendor and the missing `nvidia-smi`. Applied to the four 2026-10-29 RTX 5080
  results, every run is a `presentation_wait_candidate`. No Radeon run exists.
- [x] **[SM-02](STORIES.md#sm-02)** Should · S · The Sole Owner-Maintainer: Reproduce the four-core hold, and say what the bench's fan-out measures — after SM-03
  Closed 2026-10-29: [the local procedure](../performance/local-frame-bench.md)
  launches each run held to the first four physical cores and their SMT
  siblings, inherited at creation, and records the mask read back from the
  running bench. PHILOSOPHY's Performance section now says the bench measures
  the single-view path (one `Scene`, no pool). Followed verbatim at `fed37d1`,
  both runs were held at `0xFF`; Vulkan's frame starts came in strict pairs
  under the hold, recorded there without a claimed cause.
- [ ] **[SM-07](STORIES.md#sm-07)** Should · M · The Sole Owner-Maintainer · **Owner**: Take and publish low-tier CPU phase/cadence p99s and separate pipeline-latency evidence — after SM-04, SM-05, SM-02, SM-01, SM-03
- [x] **[SM-40](STORIES.md#sm-40)** Could · S · The Sole Owner-Maintainer: A headless test of the XInput translation
- [x] **[SM-08](STORIES.md#sm-08)** Should · S · The Sole Owner-Maintainer: A method for judging browser pacing (R5) and timing the phone top-out frame (R6) — after PI-19
- [ ] **[SM-14](STORIES.md#sm-14)** Should · S · The Sole Owner-Maintainer · **Owner**: Serve a development page to a phone on my network
  *Amended 2026-11-03 by the persona re-review:* the Mac for iOS Web Inspector
  is the owner's current MacBook Air, not the 2013 machine the dated story
  names.
  *Amended 2026-11-04:* [lan-serve.md](../port/lan-serve.md) and
  `tools/lan_serve.py` were drafted before the iPhone session. Try and correct
  the draft during SM-13's session, then tick this box. The Android Chrome
  remote-debugging steps await SM-44.
- [ ] **[SM-13](STORIES.md#sm-13)** Should · M · The Sole Owner-Maintainer · **Owner**: Record a real iPhone run of the development page and the live demo — after SM-08, using the SM-14 draft in the same session
- [ ] **[BDP-10](STORIES.md#bdp-10)** Could · XS · The Browser and Phone Demo Player: Lift the phone gate after the real iPhone and host layout pass — after SM-13, BDP-09
- [ ] **[BDP-07](STORIES.md#bdp-07)** Could · M · The Browser and Phone Demo Player · **Owner**: Smooth play on the displays visitors actually use — after SM-08
- [x] **[OCA-46](STORIES.md#oca-46)** Could · M · The Outside Adopter: See a join screen for couch play I can copy
- [x] **[OCA-51](STORIES.md#oca-51)** Could · M · The Outside Adopter: Wire a settings screen to what the engine can actually set — after OCA-53
  Source implemented 2026-10-29. The gallery offers Windowed/Full screen,
  requests the mode through Application and silently re-syncs from its report
  at initialization and before input each tick. Status text describes a
  request; difficulty/volume labels remain explicit callback examples with no
  sound bank. The settings guide quotes the compiling window code and takes
  the story's audio-guide alternative: existing SoundBank assignments,
  AudioResources groups and a percent-to-level slider callback, including
  retained-effect and one-shot behavior. Its two literal C++ fences compile
  together without executing them. Default/null native gallery/tests builds
  and all 25 ComponentsTests/262 assertions pass; the new case proves the real
  OptionRow's external-snapshot recipe, not GalleryState polling or a window.
  A separate source/API review found no defects. All seven standalone checks,
  website check, 160 website tests and the 143-page build pass; the built
  request/polling excerpts, audio snippets and section anchors were checked.
  Qualified 2026-10-29 at 1b5ecee. In headless Chrome 156 the wasm-release
  row entered canvas full screen. An external exitFullscreen re-synced it to
  Windowed while the status line kept the request, so no callback fired. The
  row's own Left left full screen, and Escape quit. ComponentsPageTests passes
  in wasm-release, wasm-debug and wasm-release-null. An untrusted request
  stayed deferred, so browser refusal is unobserved; it is not an acceptance
  term. Natively, the Win32 window replaced its style without `WS_VISIBLE`,
  so a shown window counted as hidden: GL drew white in full screen, and
  leaving full screen skipped the show and left a white client on every
  backend. Closed 2026-10-29: both style changes keep `WS_VISIBLE`. A new
  AppTests case takes a shown window through full screen and back and fails
  without the fix. The gallery was driven through full screen and back on
  x64-debug, -d3d12, -gl, -vulkan and x64-release, and every capture draws,
  with no white pixel, at 2560x1440 and back at 1280x720 inside a frame.
- [x] **[OCA-50](STORIES.md#oca-50)** Could · S · The Outside Adopter: Make a menu work with a click or a tap
  Closed 2026-10-29. The [pointer-menu section](../../website/src/content/docs/docs/guides/menus.mdx)
  quotes `tapped_row()` and its focus-before-activation branch with live
  SourceFile anchors. It explains pressed edges, matching camera/viewport
  coordinates, target geometry, input priority and disabled activation, and
  gives the mouse route using the actual integer-to-world API. T1 keeps
  pointer policy in the game; the quoted LineSweeper helper remains touch-only.
  Missing/ambiguous start selectors were checked to fail; body edits refresh
  the live quote rather than claiming a frozen semantic checksum. Standalone
  checks, website check/160 tests and the final corrected 143-page build pass.
  The built excerpts, mouse recipe and T1 link were checked. No engine or
  gallery pointer feature or device acceptance is added.
- [x] **[OCA-76](STORIES.md#oca-76)** Could · S · The Outside Adopter: Ask the engine where my game may write, on Windows and in the browser — after OCA-53
- [x] **[OCA-41](STORIES.md#oca-41)** Could · S · The Outside Adopter: My non-English literals draw the same on Windows and in the browser
- [x] **[OCA-43](STORIES.md#oca-43)** Could · S · The Outside Adopter: Know which languages the text path can draw
- [x] **[OCA-42](STORIES.md#oca-42)** Could · M · The Outside Adopter: Get my game's language from a string table to the screen — after OCA-41, OCA-43, OCA-34
- [x] **[OCA-77](STORIES.md#oca-77)** Could · S · The Outside Adopter: Wrap a translated string to a width — after OCA-43, OCA-42
- [x] **[OCA-40](STORIES.md#oca-40)** Could · S · The Outside Adopter: Know what background music costs and how to keep it out of the page download — after OCA-38
  Closed 2026-10-28. The [music section](../../website/src/content/docs/docs/guides/audio.mdx)
  states whole-bank memory on both platforms, a PCM/float size example and
  load-time overhead, embed versus preload at the existing roughly 1 MB
  content threshold, the `.data` release file and pre-startup fetch timing.
  It keeps streaming/async loading out of scope with T3; separating the download
  is not represented as on-demand playback. The sample README links the section.
  Website check, 160 tests and the 143-page build pass; the built heading/link
  and memory/preload text were checked. No backend or browser run is claimed.
- [x] **[OCA-18](STORIES.md#oca-18)** Could · S · The Outside Adopter: Debug my game in Visual Studio from the presets
  Source guide added 2026-10-29 under [Get Started](../../website/src/content/docs/docs/get-started/debug-your-game.mdx),
  with sidebar and follow-on links. It selects the copied project's x64-debug
  preset/MyGame target, quotes the actual init/update/manifest statements,
  follows executable-relative content and explains Graphics Tools and matching
  symbols. Stock Release does not request a game PDB; no new build flags or
  IDE configuration are added. On 2026-10-31 `GUIDE#9` rewrote the page as a
  step-by-step guide; an agent ran every step in a fresh starter in that
  Visual Studio, by keys, screenshots and Windows' accessibility interface,
  with the breakpoints hit and the content loaded, and a second agent
  followed the page as worded in another starter, whose corrections were
  applied and checked again; the page's *What was checked* records the runs.
  A person following the page at the IDE has not; that session was what
  remained until the owner's decision of 2026-11-03. The IDE to record is Visual Studio Community 2026 18.9.2 (installation
  18.9.12120.119), read with vswhere on 2026-10-29.
  Source review, all seven standalone checks, website check (zero diagnostics),
  160 website tests and the 144-page/433-file build pass. The generated page's
  three live excerpts, key instructions and sidebar/follow-on links were
  inspected with eight content and two navigation checks. No IDE or game ran.
  *Amended 2026-11-03 by the persona re-review:* the story's criterion asks
  for the page's steps followed once with the run recorded, not for a person,
  and the 2026-10-31 runs record that. Whether it closes on them under the
  2026-11-03 decision, with any person's use of the page becoming informal
  use, is the owner's call (TODO.md's `OCA-18` row).
  Closed 2026-11-03 by the owner's decision: the 2026-10-31 agent runs, which
  record the date, Visual Studio 18.9.2, the breakpoints hit and the content
  loaded, meet the criterion. A person following the page is informal use,
  not an acceptance term.
- [x] **[OCA-32](STORIES.md#oca-32)** Could · S · The Outside Adopter: Use the recording renderer in my own tests — after OCA-29
  Closed 2026-10-29. The [testing guide](../../website/src/content/docs/docs/guides/testing.mdx)
  adds a second consumer null-render/audio configure, matching build/test
  presets and a guarded draw-test target with the game include root. The
  inspector remains backend-internal/test-only at an engine pin; published.ts
  records that exclusion and Why links the narrowed claim to the guide.
  Its literal presets, CMake block and 79-line C++ example were extracted into
  a copied consumer. The regular configure has its original two tests and no
  draw target; null has three passing tests, including the new windowless draw
  case's 21 assertions of order, state, geometry and copied-record lifetime.
  Local dependencies were preinstalled and manifest installation disabled.
  Independent source review, standalone checks, website check/160 tests and
  the 143-page build pass; built API/source links were checked. This qualifies
  the native consumer example, not rasterization, browser or device output.
- [ ] **[OCA-66](STORIES.md#oca-66)** Could · S · The Outside Adopter: Declare per-monitor DPI awareness and review the template at 150% scaling
  *Amended 2026-11-03 by the persona re-review, under the 2026-11-03
  decision:* the reviewed 150% run is re-planned in two parts. (a) The
  declaration is checked automatically: a test or tool reads the embedded
  manifest of the built minimal executable, and of the installed game in
  `tools/consumer_check/check_release.py`, and asserts PerMonitorV2, so CI
  proves on every change that each sample and the Get Started project carry
  it (`CI#4` in TODO.md). *2026-11-05:* (a) landed: the windows jobs run
  `tools/check_dpi_manifest.py` over each build's samples, and
  `check_release.py` reads the installed game's manifest. (b) The look at 150% is
  the owner's informal play with one of the owned QHD screens set to 150%,
  with no checklist. The story closes when (a) lands and that play has
  happened, and the release guide's sentence that nobody has looked at the
  template at 150% is updated then. The dated story's trade-off cites the
  Radeon low tier, which is unavailable (owner facts).
- [x] **[PI-10](STORIES.md#pi-10)** Could · M · The Pinned Submodule Integrator · **Owner**: An upstream answer for each filed report — after PI-09
  - Each report's decision and the commit that answered it: [the reports table](../review/colourwars-reports/README.md#the-decisions).
  - *Amended 2026-11-03 by the persona re-review:* every report PI-09 dealt
    with has a recorded answer. The one loose end is F8's runtime-install and
    packaging half (PI-11), which the client parked rather than filed. The
    owner decides whether PI-10 closes, with PI-11 parked until an
    exhibit-backed request is filed (T1), or whether PI-11 is decided now; a
    decline cites T1 and ARCHITECTURE's *A game project* and drops PI-11.
  - Closed 2026-11-03 by the owner's decision: every filed report has its
    recorded answer in the reports table. PI-11 stays parked, unbuilt and
    undeclined, until an exhibit-backed packaging request is filed (T1).
  - *Noted 2026-11-10:* issues #122 to #125 were filed on 2026-11-05, after
    this closed. They are open and undecided, and
    [indexed in the reports table](../review/colourwars-reports/README.md#issues-filed-on-the-tracker-2026-11-05);
    none is a packaging request. Whether they are answered under this story
    or under rows of their own is the owner's call.
  - *Status 2026-11-20:* the four implementation scopes are complete. The
    public tracker responses are indexed separately in [TODO.md](../../TODO.md#client-tracker-responses).
- [x] **[PI-19](STORIES.md#pi-19)** Should · M · The Pinned Submodule Integrator: Read what the engine's last frame cost, phase by phase
- [ ] **[PI-11](STORIES.md#pi-11)** Could · M · The Pinned Submodule Integrator: Stage the runtime files the engine makes my game need, without hand-keeping that list — after PI-10, OCA-60
- [x] **[PI-08](STORIES.md#pi-08)** Could · S · The Pinned Submodule Integrator: See what happened to each request and which commit answered it — after OCA-72
  Source landed 2026-10-29: [CONTRIBUTING](../../CONTRIBUTING.md#how-a-request-is-closed)
  says a closed request is labelled `answered` with its commit or `declined`
  with its trade-off and what would reopen it, and gives the three searches;
  the request form says so and CHANGES.md's rule links an answering entry to
  its request. Closed 2026-10-29: both labels were created on the repository
  with the commands CONTRIBUTING gives.
- [x] **[PI-15](STORIES.md#pi-15)** Could · S · The Pinned Submodule Integrator: Launching my game hidden through STARTUPINFO is tested upstream
- [x] **[PI-16](STORIES.md#pi-16)** Could · S · The Pinned Submodule Integrator: Drive my game past its title screen with injected input in a smoke run — after OCA-30
  Closed 2026-10-29: the testing guide's "Drive the game with injected keys" states
  the once-per-frame poll, the hold-across-a-poll rule and the foreground/focus
  conditions, quotes `tools/input_drive/hold_key.ps1` (SendInput scan codes), and
  shows its before/after captures from the Release minimal sample, whose greeting
  moved about 200 pixels on a 500 ms right-arrow hold. It points at
  `tests/app/web/window_input.mjs` as the browser counterpart.
- [x] **[PI-17](STORIES.md#pi-17)** Could · XS · The Pinned Submodule Integrator: Know what JSON the engine reads for me and when my game must bring its own parser
- [x] **[PI-18](STORIES.md#pi-18)** Could · XS · The Pinned Submodule Integrator: The include wall says exactly what it protects in my build
- [x] **[PI-20](../review/colourwars-reports/content.md#12-json-from-memory-key-enumeration-source-spans)** Could · S · The Pinned Submodule Integrator: A misspelt key in a manifest or sprite sheet is refused, not read as its default
- [ ] **[PI-21](#pi-21)** Should · M · The Pinned Submodule Integrator: Send controller vibration through the engine's input seam — [scope and acceptance](../review/colourwars-reports/vibration.md)
- [x] **[SRL-09](STORIES.md#srl-09)** Could · S · The Sample-Reading Learner: Game-facing reference pages keep backend rationale out of my way — after SRL-08
  Closed 2026-10-29. RenderResources' device-release comment first says a game
  does not call it and identifies the shell callback. Its effects and actual
  device-loss precondition stay before an explicit renderer-writer marker;
  pimpl and lifetime rationale are also marked in place. The outlives and
  declaration-order contract remains visible. The allocator explanation now
  names both current reset sites instead of claiming creation is the only one.
  All 518 noncomment tokens are identical. All five native Debug RenderTests
  targets build and their headless tests pass, as do the seven standalone
  checks, website check, 160 website tests and 144-page/433-file build. The built
  reference's exact first method sentence, three markers, lifetime/precondition
  text and corrected rationale were inspected. No pixel, wasm, browser or device
  run is implied; existing qualification stops remain in force.
- [x] **[SM-23](STORIES.md#sm-23)** Should · S · The Sole Owner-Maintainer: Leave a trace that regenerated goldens were looked at
  Implemented 2026-10-29. AGENTS and its CLAUDE import require one exact
  `Golden-Reviewed: <path>` line per changed golden PNG in that commit's own
  message. The standard-library checker reads each introduced commit's actual
  parent diff/message, including root commits, deletion and rename paths;
  later aggregate declarations cannot cover earlier omissions. Missing/shallow
  history and merges fail explicitly. Nested invocation resolves the Git root,
  and Git reads disable implicit fetches, replacement refs, external diff and
  text conversion. The existing lint job gains full-history checkout and the
  check without changing jobs, matrix names or permissions. PRs use actual
  base/head SHAs; manual/scheduled/first-push single-head coverage is labeled.
  All 27 focused offline tests pass, including a replacement-ref regression.
  The cached comparison base `4d2f27f` through `c34e566` checks 30 commits with
  no changed goldens. All seven standalone checks, website check, 160 website
  tests and the 143-page build pass. Real golden files are unchanged.
  Hosted CI execution remains part of the owner's later PR; the
  checker establishes declarations, not visual judgment.
- [x] **[SM-24](STORIES.md#sm-24)** Could · S · The Sole Owner-Maintainer: A written procedure for moving dependency and toolchain pins — after SM-25
  Source implemented 2026-10-29 in the
  [dependency/toolchain procedure](../dependency-updates.md), linked from
  CONTRIBUTING. It inventories exact pins versus moving selectors, names
  the coupled manifest/notice/migration changes and all native/golden/wasm/
  consumer/website qualification, with provider/runtime evidence kept distinct.
  It waited only on SM-25's scheduled-run observation, which closed
  2026-11-03, and closes with it. No pin, installed toolchain, runner,
  action, provider setting or deployment changed.
  Independent source review found no issues. All 186 permitted Python cases
  pass without skips; the exact ten stopped PowerShell cases were excluded
  before execution from the 196-case inventory. Ninety offline Node cases,
  all seven standalone checks and the website's zero-diagnostic check,
  160 tests and 145-page/435-file build pass. The procedure's 31 local targets
  and CONTRIBUTING link were checked; no remote/provider response was tested.
- [x] **[SM-17](STORIES.md#sm-17)** Could · M · The Sole Owner-Maintainer: One command per area that runs every configuration a change must pass
  Planning slice implemented 2026-10-29. `tools/verify_changes.py` models the
  five native Debug selections, wasm-debug GL and CI's explicit wasm-release-null
  override without executing commands. Text/JSON output carries cwd/argv,
  runtime effects, required/forbidden registrations and unrun manual obligations.
  Optional preflight reads whitelisted tooling/environment/cache data, detects
  stale axes/compilers/emulators/browser selections, and leaves every phase
  `not-run`. Unsupported source/preset shapes and selectors fail explicitly.
  The [contract](../verification.md) then limited this mapping to render paths;
  audio, input and app areas were added on 2026-11-13 (`REV#139`).
  The real sweep and SM-18 remain open.
  All 31 focused synthetic tests pass and independent source review has no
  remaining findings. The actual checkout emits seven configurations/21 unrun
  phases. Read-only preflight exits 1 with eight missing current-shell tooling
  prerequisites; hashes of all seven existing caches remain unchanged. No
  compiler, SDK activation, CMake/CTest, generated module or browser was run
  by these CLI checks. This is planning evidence, not sweep qualification.
  All seven standalone checks, website check, 160 website tests and the
  143-page build pass.
  Executor source added 2026-10-29: explicit `--execute`, all-configuration
  preflight, required cache checks after configure and build, actual CTest JSON
  registrations, fresh logs/JUnit/report files and first-failure stopping.
  Disabled, skipped, missing, duplicate and failed suite results cannot become
  pass evidence from a zero exit code. The default remains a nonexecuting plan.
  All 59 focused tests pass (31 planner and 28 fake-command runner tests),
  including stale caches, interrupted commands and report-write failure.
  Independent review has no remaining findings. The actual default CLI still
  emits seven configurations/21 `not-run` phases. Closed 2026-10-29: the real
  `--execute` sweep passed all seven tracks (configure, build, test) with this
  machine's CTest JSON and JUnit accepted, and a shell without Emscripten
  failed at preflight naming the missing path before any build
  ([record](../verification.md#real-sweep-qualification-2026-10-29)). Manual
  device acceptance stays separate (SM-18).
  All seven standalone checks and website check/tests/143-page build pass.
- [x] **[SM-18](STORIES.md#sm-18)** Could · S · The Sole Owner-Maintainer: A record of the configurations CI cannot run, per merged change — after SM-17
  Source landed 2026-10-29: `.github/pull_request_template.md` prompts for
  the section, and `tools/ci_gap_report.py --execute` configures, builds and
  tests the GL/Vulkan pixel and smoke tests, the four release presets CI does
  not build and `wasm-debug`, then prints that section from ctest's JUnit.
  Its 12 offline tests include drift against `ci.yml` and `CMakePresets.json`
  and refuse a `wasm-debug` run whose browser tests were never registered.
  The first real run passed all seven after an environment fix
  ([record](../verification.md#configurations-ci-cannot-run)). Closed
  2026-10-29: PR #86, which touched `engine/render/` (SM-58), merged with the
  section from a clean run at its head: all seven configurations passed on
  the RTX 5080, with the device line naming the driver and fallbacks.
- [x] **[SM-15](STORIES.md#sm-15)** Could · XS · The Sole Owner-Maintainer: Observe the null-backend wasm step running after a failed page step, and the job going red
  Closed 2026-10-29: the null backends are now the separate `wasm-null` job.
  A throwaway `review-sm15-failing-page` branch logged a console error in the
  minimal page; [run 40868195679](https://github.com/matt439/Labrador/actions/runs/40868195679) failed the `wasm` page step on
  `MinimalPageTests` alone, `wasm-null` still ran all 28 tests (27 passing,
  the same page failing) and the run went red. The branch was deleted;
  [web-to-be-tested.md](../port/web-to-be-tested.md) holds the procedure.
- [x] **[SM-26](STORIES.md#sm-26)** Could · S · The Sole Owner-Maintainer: Notice when the hosted demo lags the engine — after PI-05
  Source implemented 2026-10-29. `tools/check_demo_lag.py` pins an explicit
  host checkout's HEAD and reads its committed BUILD.json, compares its clean
  full revision with local master (or an explicitly labeled ref), and counts
  only known ancestor history. Unknown/shallow/diverged history and malformed
  metadata fail explicitly. It performs no fetch, host write or deployment.
  [web.md section 7](../port/web.md#7-what-the-host-page-gets) states the re-sync
  trigger, committed-source command and distance/provenance limits.
  All 25 focused offline tests pass, including committed-versus-working data,
  real isolated histories, worktrees and Git routing/replacement isolation.
  Independent source review has no remaining findings. Closed 2026-10-29:
  `python tools/check_demo_lag.py --host-repository C:/Projects/PersonalWebsite`
  exited 0. It read host HEAD `d433560`'s committed
  `public/demo/linesweeper/BUILD.json` (clean bundle commit `1e60fb2`, v0.2.0),
  compared it with local master `b96bad6` and reported 182 commits behind. It
  says that it read committed metadata only: no live response or bundle bytes.
  All seven standalone checks, website check (zero diagnostics), 160 website
  tests and the 144-page/433-file build pass. No live request or deploy ran.
- [x] **[SM-29](STORIES.md#sm-29)** Could · S · The Sole Owner-Maintainer: A procedure for previewing and rolling back the site — after SM-31
  Source procedure added 2026-10-29 in [website/README.md](../../website/README.md#preview-and-recovery):
  select the matching successful workflow artifact, preserve its revision in
  a separate review checkout, serve its existing dist and record affected-page
  review, then check the intended production revision/routes/assets/search
  after deploy. The plan links that procedure and distinguishes a failed build
  preserving production from recovery after a regression has deployed.
  Cloudflare rollback steps were added 2026-10-29 from Cloudflare's versions,
  rollbacks and Wrangler command documentation: the dashboard Deployments
  route, `wrangler rollback <VERSION_ID> --message`, the 100-version limit and
  a version carrying its static assets. Closed 2026-10-29 with the owner's
  Cloudflare authorization. Wrangler 4.155.0 was signed in to the owner's
  account. `deployments list` and `versions list --name labrador` returned
  ten of each, and `deployments status` showed version `cedd5137` live from
  07:33 UTC. `rollback --help` and Cloudflare's command page confirm the
  documented syntax: `--message` skips the confirmation, and omitting the ID
  rolls back to the previous upload. The live footer named `b96bad6`, the
  master commit that deployment followed. An unknown route returned 404, and
  `sitemap-index.xml` named `labradorengine.com`. Website run 40836037018's
  artifact for `b96bad6` was downloaded into a fresh `b96bad6` review checkout
  and served with `npm run preview`: its footer named `b96bad6`, Home, Why,
  Docs and Versions answered 200, and an unknown route answered 404. No
  rollback was performed and the dashboard was not opened. The wrangler route
  and the version history it reads were confirmed against the real Worker.
  Independent source review, seven standalone checks, 90 offline Node tests,
  website check (zero diagnostics), 160 website tests and the 144-page/433-file
  build pass. Across two runs, all 182 permitted Python cases pass: the seven
  CMake fixtures received explicit installed tool paths after initially skipping.
  The exact ten stopped PowerShell worker/trace cases were never executed.
- [ ] **[SM-30](STORIES.md#sm-30)** Could · S · The Sole Owner-Maintainer: Converge the approved website build settings after reading current state — after SM-29
  Source landed 2026-11-05: `npm run gate` in website/package.json runs the
  check, the tests and the build, and website.yml's job runs it as one step
  after `versions:verify`. The tracked `website/.node-version` (24) feeds
  every setup-node step and is the file Cloudflare reads in the root
  directory. website/README.md records the build command as
  `npm ci && npm run gate` with no build variable. **Approved 2026-11-16:**
  read the actual Cloudflare project configuration first and change only
  differences from that build command and the absence of a `NODE_VERSION`
  override, so Node 24 comes from the tracked file. Do not force a deployment
  or alter unrelated settings. The next normal production build's log showing
  the file-selected Node and gate steps closes the remaining acceptance.
  **Access check, 2026-11-16:** the saved Wrangler OAuth credential can read
  the `labrador` Worker but the documented Workers Builds settings GET returns
  HTTP 403 with authentication error code 10000. The available browser is
  blocked by a browser-settings modal; no UI input was made. The actual build
  settings and production logs remain unread. Reconciliation is blocked on
  access, not on approval. No build setting or deployment was changed, and
  no new credential was created;
  [the operational record](../../website/README.md#sm-30-access-check-2026-11-16)
  retains the next step. This story remains unticked.
- [x] **[SM-32](STORIES.md#sm-32)** Could · S · The Sole Owner-Maintainer: Keep the site's LineSweeper footage in step with the sample
- [x] **[NMS-03](STORIES.md#nms-03)** Could · S · The Native Multi-Platform Shipper (anti-persona, for now): The Why page's Platform support section links the plans, their scope, and what would change the answer — after OCA-01
  Source added 2026-10-29. Why links the existing Android scoping record and
  states no Android build, iOS after Android, the engine-only endpoint without
  packaging/store work, and no Linux/macOS plan. Five future support conditions
  name client demand, CI preset, real-device run, measured p99 and packaging.
  Existing browser/Safari/phone qualifications remain. Tool-version advice
  links Get Started instead of repeating a year in the platform section.
  The same overview now describes the implemented multiplayer join/ready
  assignments and the full CI sweep, correcting its stale fixed-slot and
  every-change claims. No platform, support promise or schedule was added.
  Closed 2026-10-29: the built Why page links
  `https://github.com/matt439/Labrador/blob/b96bad6d1c25e4fb3d74199c76de4612f725b915/docs/port/android.md`,
  and an HTTPS HEAD request for it answered `200 OK`.
  Independent source review, all seven standalone checks, website check
  (zero diagnostics), 160 website tests and the 144-page/433-file build pass.
  The emitted section's five gates, six facts/qualification checks, local
  source target/URL and absence of schedule text were inspected, along with
  the three overview corrections. No HTTP, browser or device check ran.
- [x] **[NMS-04](STORIES.md#nms-04)** Could · S · The Native Multi-Platform Shipper (anti-persona, for now): Configuring on a non-Windows host refuses early and points at the platform statement — after OCA-01
  Source implemented 2026-10-29. The native base in the engine presets and
  copied-game walkthrough now requires hostSystemName Windows; all ten engine
  and two copied-game native choices inherit it. Wasm bases/choices stay
  unrestricted, with Linux/macOS-hosted wasm explicitly unverified. The existing
  post-toolchain fallback names Windows (Win32) and the browser (Emscripten)
  and links the platform statement. No platform implementation or pre-project
  EMSCRIPTEN guard was added. Copied projects have a minimal README migration
  note. Supported APIs, dependencies, compile options and runtime are unchanged.
  The planner models only this exact condition and validates all ten native
  and both wasm selections; default planning still emits seven tracks/21 unrun
  phases. All 63 focused planner/fake-runner tests pass. Actual Windows CMake
  listing shows all 12 engine and four copied-game presets; an isolated
  unsupported-target branch fixture checks the diagnostic. Neither is an Ubuntu
  observation. Closed 2026-10-29 on WSL 2 Ubuntu 26.04 LTS with CMake 4.2.3,
  against this checkout at `/mnt/c/Projects/Labrador`. `cmake --list-presets`
  lists only `wasm-debug` and `wasm-release`. The copied-game presets
  (`website/src/walkthrough/CMakePresets.json`, copied alone into a temporary
  folder) list the same two. `cmake --preset x64-debug` answers `Could not use
  disabled preset "x64-debug"` in both. A plain `cmake -S . -B <temp>` stops at
  `engine/CMakeLists.txt:100`, which names Windows (Win32) and the browser
  (Emscripten) and links the platform-support section. No Linux wasm configure
  was attempted, so Linux-hosted wasm stays unverified, as documented.
  All seven standalone checks and the website's zero-diagnostic check,
  160 tests and 144-page/433-file build pass. The built host note, platform
  link and copied-project condition/wasm entries were inspected. Final
  independent source review found no issues.
- [x] **[SRL-14](STORIES.md#srl-14)** Could · S · The Sample-Reading Learner: State the C++ introduction's substantial pre-production progress and unfinished status
- [x] **[SRL-15](STORIES.md#srl-15)** Could · XS · The Sample-Reading Learner: Get Started tells me where to go if I do not know C++ yet — after SRL-14
  Closed 2026-10-29. Get Started gives a small console-program preparation
  exercise, names pointers/references and object lifetime, and tells the reader
  when to return. It links the preserved companion-introduction status under
  its own heading. No external resource was selected. The adjacent CI claim
  now states the full sweep's scope rather than promising builds on docs-only
  changes. This is a preparation route, not evidence from a beginner session
  or completion of the companion series.
  All seven standalone checks and the website check, 160 tests and
  144-page/433-file build pass. The emitted preparation text, return route,
  status link/anchor and unfinished-status wording were inspected.
- [x] **[SRL-17](STORIES.md#srl-17)** Could · M · The Sample-Reading Learner: A recorded check that the game-facing API is teachable to a beginner — after SRL-14
  Closed 2026-10-29. The [interim source audit](../api-teachability.md) states
  a repeatable method and dated run over all 84 published game-code headers,
  with 29 screened declarations, language/term/loan evidence and the explicit
  eight-position draw_sprite verdict. A separate source review reconciles the
  inventory and signatures. All three failed contract facets are filed in
  SRL-22; positional API redesigns were declined for this audit with T1/T4
  reasons, rather than inferred from a count. The reference introduction links
  the run. This closes the source-audit story, not T10's unfinished series or
  acceptance with actual beginners.
  All seven standalone checks and the website's zero-diagnostic check,
  160 tests and 144-page/433-file build pass. The emitted revision-pinned
  audit link, scope and qualification were inspected. All 84 ledger paths,
  source hashes and 93 local Markdown targets reconcile.
- [x] **[SRL-22](#srl-22)** Should · S · The Outside Adopter, The Sample-Reading Learner: Complete the unit and retained-loan contracts found by the source audit — after SRL-17
- [x] **[SRL-16](STORIES.md#srl-16)** Could · M · The Sample-Reading Learner: A guide to the C++ and engine terms the minimal sample uses — after SRL-17
  Closed 2026-10-29. [Reading the C++ in minimal](../../website/src/content/docs/docs/concepts/reading-minimal.mdx)
  explains all nine requested language/rendering topics through 11 live
  SourceFile excerpts, linked from first-change and the game concept page.
  It distinguishes ownership/loans, shallow const, capture/result/view lifetimes
  and Windows/D3D11 terms from neutral engine interfaces. The sample was not
  simplified or changed. Independent source review found no issues. All seven
  standalone checks and the website's zero-diagnostic check, 160 tests and
  145-page/435-file build pass. Nine emitted sections, 11 revision-pinned
  source links and both editorial incoming links were inspected. No beginner
  session, compiler, device, browser or SDK qualification is claimed.
- [x] **[SRL-18](STORIES.md#srl-18)** Could · S · The Sample-Reading Learner: Run LineSweeper's rules tests knowing what I need and where it works
  Closed 2026-10-29. The sample README owns the root configure, targeted
  LineSweeperTests build and anchored one-entry CTest recipe; Examples links
  there. It states the root engine/vcpkg configure prerequisites, wasm
  chainload and dated host/preset evidence without claiming other hosts.
  Windows Debug-null reconfigure reused installed dependencies with manifest
  installation off; the rules target and exact CTest pass on Debug-null and
  default Debug at ae82fc0. No engine/sample target, device, wasm activation
  or fresh dependency install was qualified by that check.
- [x] **[SRL-06](STORIES.md#srl-06)** Could · S · The Sample-Reading Learner: LineSweeper's design notes give their reasons without sending me to internal records
  Verified 2026-10-29 in current source. No README rewrite was needed: zero
  CLAUDE.md citations remain; all five survey/review citations already state
  the UI-client, data-layout, wrong-row, arithmetic-budget or predeclared-
  threshold reason locally. The action-map paragraph names ARCHITECTURE's
  input entry and the public boundary/source-combination rationale, matching
  report 21's current disposition. Independent source review and root's
  paragraph reads agree; frozen review records were preserved.
  Both LineSweeper documentation closures pass all seven standalone checks
  and the website's zero-diagnostic check, 160 tests and 145-page/435-file
  build. The emitted revision-pinned rules-test link, unique README anchor,
  exact recipe and both one-entry native results were inspected.
- [x] **[SRL-07](STORIES.md#srl-07)** Could · S · The Sample-Reading Learner: Rename non-macro uppercase constants and migrate callers in both repositories
  Closed 2026-11-20. Labrador migrated its callers in [the rename and sample diff](https://github.com/matt439/Labrador/commit/e0536ccc1a42a31dc04e1e0f9ae01784909f913f).
  The audit found no uses of the retired public spellings in the tracked C++
  under `engine/`, `samples/`, `tests/` and `bench/` at `f7b717c4`.
  ColourWars migrated its callers at `0ef9454d` when adopting v0.3.0.
  Its public `master` at `3316edb6` pins v0.4.0 and has no remaining uses
  of those names.

  A public GitHub code search for `matt439/Labrador` in `.gitmodules` on
  2026-11-20 found two repositories, ColourWars and `matt439/labrador-mygame`.
  The latter still pins v0.2.0 at `c1976977` of the game. It has six uses of
  `Vector2F::ZERO` to change to `Vector2F::zero` if it upgrades, three each
  in [the starter state](https://github.com/matt439/labrador-mygame/blob/c19769776480ddf80ecee87c75b81de97cb16516/game/states/hello_state.cpp)
  and [the motion tests](https://github.com/matt439/labrador-mygame/blob/c19769776480ddf80ecee87c75b81de97cb16516/game/tests/motion_tests.cpp).
  The count covers Labrador and those two public pins. Private games and
  pins outside the search are unknown.
- [x] **[SRL-19](#srl-19)** Should · S · The Sample-Reading Learner: Make LineSweeper's layer boundary a build check
- [x] **[SRL-20](#srl-20)** Could · M · The Sample-Reading Learner: Copy a working sprite-strip animation example
- [x] **[SM-45](../code-hygiene.md#sm-45-public-header-contracts-and-rationale)** Should · M · The Sole Owner-Maintainer: Audit public-header contracts and oversized rationale
- [x] **[SM-46](../code-hygiene.md#sm-46-backend-recording-and-synchronization-comments)** Should · S · The Sole Owner-Maintainer: Audit backend recording and synchronization comments
- [x] **[SM-47](../code-hygiene.md#sm-47-implementation-and-build-comment-archaeology)** Should · S · The Sole Owner-Maintainer: Remove stale implementation and build-comment history
- [x] **[SM-48](../code-hygiene.md#sm-48-sample-teaching-comments)** Could · S · The Sole Owner-Maintainer: Refresh sample teaching comments against current code
- [x] **[SRL-21](#srl-21)** Should · S · The Sample-Reading Learner: Make the top-out banner's culling extent enclose its drawn text
- [x] **[SM-49](../code-hygiene.md#sm-49-pixel-test-organisation)** Should · M · The Sole Owner-Maintainer: Separate the pixel-test harness and independent contract cases
  Closed 2026-10-29: the sole harness owner and five case groups preserve 50
  complete cases, 12 subcases, 238 assertion sites and golden/content bytes.
  RenderPixelTests passes on the four rasterising Debug presets, and with and
  without S3TC on wasm-debug and wasm-release. The owner records the counts.
- [x] **[SM-51](../code-hygiene.md#sm-51-cloud-tooling-test-organisation)** Could · S · The Sole Owner-Maintainer: Split cloud tooling tests by production module
- [x] **[SM-50](../code-hygiene.md#sm-50-win32-input-translation)** Should · S · The Sole Owner-Maintainer: Extract backend-private Win32 input translation
- [x] **[SM-52](../code-hygiene.md#sm-52-website-reference-organisation)** Could · M · The Sole Owner-Maintainer: Separate reference indexing, prose linking and page assembly
- [x] **[SM-53](../code-hygiene.md#sm-53-vulkan-devicebuffer-ownership-review)** Could · M · The Sole Owner-Maintainer: Review Vulkan device/buffer ownership for a justified split
- [x] **[SM-54](../code-hygiene.md#sm-54-renderer-construction-review)** Could · M · The Sole Owner-Maintainer: Review D3D12/Vulkan pipeline construction ownership
- [x] **[SM-55](../code-hygiene.md#sm-55-web-audio-transport-review)** Could · S · The Sole Owner-Maintainer: Review the Web Audio transport and C++ lifetime boundary
- [x] **[SM-56](../code-hygiene.md#sm-56-vulkan-exceptional-cleanup)** Should · S · The Sole Owner-Maintainer: Preserve Vulkan temporary ownership through publication and recovery failures
- [x] **[SM-57](../code-hygiene.md#sm-57-d3d12-replacement-texture-publication)** Should · S · The Sole Owner-Maintainer: Keep a replacement texture's descriptor consistent if publication fails
- [x] **[SM-58](../code-hygiene.md#sm-58-d3d12-sprite-pipeline-value-owner)** Could · M · The Sole Owner-Maintainer: Extract the reviewed D3D12 root-signature/PSO value owner — after SM-57
- [x] **[SM-59](#sm-59)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Leave a failed new sound-group registration absent and retryable
- [x] **[SM-60](#sm-60)** Could · S · The Sole Owner-Maintainer: Pin ByteReader's boundary, cursor and byte-order behavior directly
- [x] **[SM-61](#sm-61)** Should · S · The Sole Owner-Maintainer: Enforce the existing include wall across normalized paths and backend subtrees
- [x] **[SM-62](#sm-62)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Refuse raw NUL bytes throughout a JSON input span
- [x] **[SM-63](#sm-63)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Name a negative authored animation count before constructing its strip
- [x] **[SM-64](#sm-64)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Preserve the stated StepPosition fraction range across valid periods
- [x] **[SM-65](#sm-65)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Leave a failed first sound-bank registration absent and retryable
- [x] **[SM-66](#sm-66)** Should · S · The Outside Adopter, The Sole Owner-Maintainer: Preserve an effect's previous group when first notification registration fails
- [x] **[SM-67](#sm-67)** Could · S · The Outside Adopter, The Sole Owner-Maintainer: Know which candidate wins an exact navigation tie

- [x] **[SM-68](#sm-68)** Could - S - The Outside Adopter, The Sole Owner-Maintainer: Read accurate audio content, loader and recording contracts

- [x] **[SM-69](#sm-69)** Should - S - The Outside Adopter, The Sole Owner-Maintainer: Receive a file-named error for an unrepresentable font glyph extent

- [x] **[SM-70](#sm-70)** Could - S - The Outside Adopter, The Sole Owner-Maintainer: Distinguish resource presence from retained names and handles

- [x] **[SM-72](#sm-72)** Should - S - The Outside Adopter, The Sole Owner-Maintainer: Refuse non-finite stored font metrics before layout

- [x] **[OCA-78](#oca-78)** Must - M - The Outside Adopter: Start my own game from a release download, without Git

- [x] **[OCA-79](#oca-79)** Should - S - The Outside Adopter: My approved dedicated public starter project's first push runs green on GitHub — after OCA-78

- [x] **[OCA-80](#oca-80)** Should - S - The Outside Adopter: Collide a round body without the narrow phase throwing

- [x] **[OCA-81](#oca-81)** Should - S - The Outside Adopter: Open the window at any client size, not only four presets

- [x] **[OCA-82](#oca-82)** Should - M - The Outside Adopter: Draw a PNG without converting it first

- [x] **[OCA-83](#oca-83)** Could - S - The Outside Adopter: Click, tap and drag the components gallery's rows

- [x] **[SM-73](#sm-73)** Should - L - The Outside Adopter, The Sole Owner-Maintainer: Backends keep their seam contracts, and content mistakes fail loudly

- [x] **[SM-74](#sm-74)** Should - M - The Outside Adopter, The Sole Owner-Maintainer: Hostile content and failing callbacks raise the documented exception

- [x] **[SM-75](#sm-75)** Should - L - The Sole Owner-Maintainer: The rest of the hygiene review is fixed, or set aside with its reason

- [x] **[OCA-84](#oca-84)** Could · L · The Outside Adopter: Write one HLSL post material and build it for Windows and the browser

- [x] **[OCA-85](#oca-85)** Should · S · The Outside Adopter: Refuse a camera scale the engine cannot render correctly
- [x] **[SM-76](#sm-76)** Should · S · The Sole Owner-Maintainer: Refuse undefined integer conversions and division
- [x] **[OCA-86](#oca-86)** Should · S · The Outside Adopter: A short mouse click reaches the next fixed update
- [x] **[OCA-87](#oca-87)** Should · M · The Outside Adopter: My normally visible game first shows a completed frame
- [x] **[OCA-88](#oca-88)** Should · S · The Outside Adopter: Read a loaded texture's dimensions
- [x] **[SM-77](#sm-77)** Should · S · The Sole Owner-Maintainer: Refuse sprite-sheet frames outside their atlas — after OCA-88
- [x] **[OCA-89](#oca-89)** Could · XS · The Outside Adopter: Know whether a hex colour parsed successfully
- [x] **[OCA-90](#oca-90)** Should · M · The Outside Adopter: Answer the player's request to close my native game
- [x] **[SM-78](#sm-78)** Should · M · The Sole Owner-Maintainer: Construct scripted pad input alongside configured shipping input in the same engine library
- [x] **[OCA-91](#oca-91)** Should · S · The Outside Adopter: Capture the engine's non-fatal diagnostics
- [x] **[OCA-92](#oca-92)** Should · M · The Outside Adopter: Read the player's reduced-motion preference on either platform
- [x] **[PI-22](#pi-22)** Should · S · The Pinned Submodule Integrator: Identify the engine release and a development build from code and CMake
- [x] **[PI-23](#pi-23)** Should · S · The Pinned Submodule Integrator: A missing engine dependency gives actionable configure advice
- [x] **[SM-79](#sm-79)** Could · XS · The Sole Owner-Maintainer: Consumer build inputs follow the change-list rule
- [x] **[SM-80](#sm-80)** Could · S · The Sole Owner-Maintainer: A tracked C++ source cannot silently miss its CMake list
- [x] **[SM-81](#sm-81)** Should · M · The Sole Owner-Maintainer: Qualify IPO for native MSVC Release builds before enabling it by default
- [x] **[SM-82](#sm-82)** Should · M · The Sole Owner-Maintainer: Establish a consistently instrumented ASan lane without dropping failure coverage
- [x] **[SM-83](#sm-83)** Should · S · The Sole Owner-Maintainer: Invalid collider data has an observable boundary result

- [x] **[OCA-93](#oca-93)** Should · S · The Outside Adopter: Know when a guide passage needs an engine newer than my starter
- [x] **[OCA-94](#oca-94)** Should · M · The Outside Adopter: Read my starter's files and setup vocabulary at beginner level
- [x] **[OCA-95](#oca-95)** Could · S · The Outside Adopter: My assembled game's README and comments describe my project
- [x] **[OCA-96](#oca-96)** Could · M · The Outside Adopter: Use an optional Visual Studio configuration and recognise expected vcpkg tool downloads
- [x] **[OCA-97](#oca-97)** Could · M · The Outside Adopter: Run the same build, test and play commands without finding a special prompt
- [x] **[SM-84](#sm-84)** Could · M · The Sole Owner-Maintainer: Keep three guide examples compiled against the assembled starter
- [x] **[OCA-98](#oca-98)** Could · S · The Outside Adopter: Hand reproducible random values from a state into a tested rule
- [x] **[OCA-99](#oca-99)** Should · S · The Outside Adopter: Align measured text without re-deriving its origin
- [x] **[SRL-23](#srl-23)** Could · M · The Sample-Reading Learner: Read a compiled example that spawns and retires a scene object during play
- [x] **[SRL-24](#srl-24)** Could · XS · The Sample-Reading Learner: Know that one CollisionObject carries one shape
- [x] **[OCA-100](#oca-100)** Could · S · The Outside Adopter: Receive the ISO extra key on Windows and in the browser
- [x] **[PI-24](#pi-24)** Could · S · The Pinned Submodule Integrator: Retain matching symbols for my optimised Windows release
- [x] **[OCA-101](#oca-101)** Could · S · The Outside Adopter: Find browser output and debug a browser-only C++ fault
- [x] **[SM-85](#sm-85)** Could · S · The Sole Owner-Maintainer: Read reproducible build-cost reports without a hard timing gate

- [x] **[OCA-102](#oca-102)** Could · S · The Outside Adopter: Copy collision-shape outline drawing built from existing sprites
- [x] **[OCA-103](#oca-103)** Could · S · The Outside Adopter: Copy a camera that follows through a dead zone and respects world bounds
- [x] **[OCA-104](#oca-104)** Could · S · The Outside Adopter: Generate grid sprite-sheet JSON without hand-calculating every rectangle
- [x] **[OCA-105](#oca-105)** Should · L · The Outside Adopter: Play a PCM WAV or caller-supplied samples through any audio backend
- [x] **[OCA-106](#oca-106)** Could · S · The Outside Adopter: Share pointer hit arithmetic without giving up page-owned target geometry
- [x] **[SM-86](#sm-86)** Could · M · The Sole Owner-Maintainer: Record the window monitor's nominal refresh without inferring achieved frame rate
- [x] **[OCA-107](#oca-107)** Should · M · The Outside Adopter: Change my native window title and give an explicitly requested icon a clear failure
- [ ] **[OCA-108](#oca-108)** Should · L · The Outside Adopter: Use a qualified non-Xbox controller layer on Windows — blocked until a real non-Xbox pad is available

- [x] **[OCA-109](#oca-109)** Could · M · The Outside Adopter: Copy a desktop typed-text field with explicit text and glyph limits
- [x] **[OCA-110](#oca-110)** Could · M · The Outside Adopter: Copy a game-owned keyboard rebinding screen that refuses duplicate bindings
- [x] **[OCA-111](#oca-111)** Could · M · The Outside Adopter: See best-effort layout labels while saved bindings keep stable tokens — after OCA-110
- [x] **[OCA-112](#oca-112)** Could · M · The Outside Adopter: Preserve existing settings when a write or migration fails
- [x] **[OCA-113](#oca-113)** Could · M · The Outside Adopter: Choose a native or canvas cursor shape for the current page interaction
- [x] **[OCA-114](#oca-114)** Could · M · The Outside Adopter: Copy held touch buttons and a virtual-stick region without adopting a game action map
- [x] **[OCA-115](#oca-115)** Could · S · The Outside Adopter: Read the selected device's texture limit and understand an oversized-texture refusal
- [x] **[SM-87](#sm-87)** Could · S · The Sole Owner-Maintainer: Read defined native memory and first-frame measurements without a hard gate
- [x] **[SM-88](#sm-88)** Could · S · The Sole Owner-Maintainer: Request a read-only report of CI failures by step, ref and attempt
- [x] **[SM-89](#sm-89)** Could · M · The Sole Owner-Maintainer: Exercise five extra configurations weekly as non-required checks — after SM-81
- [x] **[SM-90](#sm-90)** Should · XS · The Sole Owner-Maintainer: Invoke a small aggregate traffic/download snapshot when cutting a release
- [x] **[SM-91](#sm-91)** Could · M · The Sole Owner-Maintainer: Compare a release rebuild with its recorded digests without publishing or replacing assets

- [x] **[OCA-116](#oca-116)** Could · M · The Outside Adopter: Opt into a verified starter browser build/test workflow — after OCA-79
- [ ] **[SM-92](#sm-92)** Should · M · The Sole Owner-Maintainer: Audit current dependency alerts and qualify selected action-runtime updates
- [x] **[SM-93](#sm-93)** Could · M · The Sole Owner-Maintainer: Exercise the bundle's supported cross-origin iframe contract as a regression
- [x] **[OCA-117](#oca-117)** Could · S · The Outside Adopter: See the existing game capture in the repository and link previews
- [x] **[SRL-25](#srl-25)** Could · M · The Sample-Reading Learner: Read a curated quick reference generated from maintained API declarations and examples
- [x] **[OCA-118](#oca-118)** Could · XS · The Outside Adopter: Know that external platform/distribution routes are unverified and outside current support
- [ ] **[OCA-119](#oca-119)** Could · S · The Outside Adopter: Know what Escape does when the browser owns full screen
- [x] **[SM-94](#sm-94)** Could · XS · The Sole Owner-Maintainer: State the scope of welcome contributions without promising a response time
- [x] **[SM-95](#sm-95)** Could · XS · The Sole Owner-Maintainer: Publish accurate owner-supplied agent-use wording — published 2026-12-13
- [x] **[SM-96](#sm-96)** Should · M · The Sole Owner-Maintainer: Refresh preparation for the actual v0.4.0 candidate independently of queued feature stories
- [ ] **[SM-97](#sm-97)** Could · M · The Sole Owner-Maintainer: Invoke an iOS Simulator game pilot without adding a recurring acceptance lane

- [x] **[SM-98](#sm-98)** Should · M · The Sole Owner-Maintainer: Refuse known software Direct3D by default while preserving explicit, truthfully labelled software CI coverage
- [x] **[OCA-120](#oca-120)** Should · M · The Outside Adopter: Catch genuine startup render-device absence separately from other runtime errors
- [x] **[PI-25](#pi-25)** Should · M · The Pinned Submodule Integrator: Mutate the other contact participant under a deterministic dispatch and retirement contract

- [x] **[SM-11](STORIES.md#sm-11)** Should · M · The Sole Owner-Maintainer: Run the six sample pages in Firefox without hand-driving each
  Moved from Won't this time on 2026-11-03 by the owner's decision. Its
  remaining work was `WEB#10`: add LineSweeper and the bundle
  page's play, quit and replay to `tests/render/web/run_firefox.mjs`, and
  register its runs as ctest entries when configure finds a Firefox.
  *Closed 2026-11-05:* configure registers eight `Firefox*` entries where it
  finds a Firefox and the render backend rasterizes. CI runs the window's
  entry only, since the image's Firefox makes no WebGL2 context without a
  GPU; the record is
  [web-to-be-tested.md](../port/web-to-be-tested.md#firefox-sample-checks-web4).

The following eighteen stories were selected on 2026-11-16. Their acceptance
describes future work; selection is not an implementation or test result.

<a id="oca-85"></a>
### OCA-85. Refuse unsupported negative camera scales

Selected from [`REV#124`](../review/2026-11-12-work-audit/FINDINGS.md#rev124).
The supported camera scale is finite and positive; mirroring is not selected.

**Acceptance**

- Camera operations and render/scene boundaries that require a valid scale
  refuse zero, negative and non-finite values with a named
  `std::invalid_argument` before invalid draw/cull calculations. Validate a
  directly assigned public scale when consumed; valid positive-scale
  behaviour is preserved.
- The caller contract and CHANGES.md state the refusal; a mirrored view is
  not silently represented by a negative-extent visible rectangle.

**Boundaries and verification:** no camera mirroring or rotation feature.
Focused camera and Scene culling tests cover hand-built/mutated cameras,
framing, invalid-scale consumption and valid positive scales in native-null
and wasm configurations; follow the render verification owner for changed
render code, and run the website gate for published contracts.

**Closed 2026-11-16:** every consuming Camera transform refuses a zero,
negative or non-finite scale with a named `std::invalid_argument` before
calculating its result. Construction and the public field remain available;
directly assigned values are checked when consumed. The shared sprite/text
recording path and Scene's visible-rectangle cull use those transforms.
Camera tests cover all construction forms, direct mutation, unchanged
in-place rectangles on failure and valid positive scales; native-null and
wasm-release-null RenderTests and SceneTests pass, including invalid draw
and cull consumption. The caller contract, drawing guide and CHANGES.md
state the rule. The website gate checks the published contract.

<a id="sm-76"></a>
### SM-76. Guard integer geometry conversions and division

Selected from [`REV#130`](../review/2026-11-12-work-audit/FINDINGS.md#rev130).

**Completed 2026-11-16.** Float constructors check finite and truncated-range
values through Vector2I; RectangleI shares that path. Division validates both
components before mutation. LabradorMathTests passed in native Debug null
and wasm Debug with null render/audio; the integer suites cover 18 cases and
163 assertions, including each invalid field and unchanged division targets.
The website gate passed its check, 200 tests, build and release assembly.

**Acceptance**

- RectangleI and Vector2I float conversions refuse NaN, infinity and values
  whose truncated result cannot be represented as `int`. In-range values
  retain truncation toward zero.
- Vector2I division refuses zero divisors and `INT_MIN / -1`, including
  compound and component forms, before any component is mutated.
- Headers, CHANGES.md and affected callers state the checked contract.

**Boundaries and verification:** this is the selected conversion/division
repair, not a redesign of all integer rectangle arithmetic. LabradorMathTests
cover representable boundaries, fractional values, every invalid component
and unchanged compound-operation targets in native and wasm builds; the
website gate checks the published contract.

<a id="oca-86"></a>
### OCA-86. Retain a short mouse click until the next fixed update

Selected from [`REV#38`](../review/2026-11-10/FINDINGS.md#rev38).

**Acceptance**

- A press and release delivered between two mouse polls produce observable
  edges at the next fixed update, exactly once, with held state still matching
  the live button state. The snapshot and edge functions share one contract.
- Focus loss and capture cancellation discard pending gesture edges without
  synthesising a normal click or release on return.
- The published mouse contract and CHANGES.md explain the behaviour change.

**Boundaries and verification:** keyboard semantics remain unchanged; this
adds no general event queue or gesture policy. InputTests cover short,
held and repeated clicks, multiple buttons, focus and cancellation; native
and browser window tests cover the feeds under the input verification plan.
Synthetic coverage makes no claim about physical click frequency.

**Completed 2026-11-16.** Mouse snapshots retain coalesced down/up masks for
one poll while held state stays live. Focus loss or capture cancellation
clears those masks and ends the gesture epoch, including a loss and return
between polls. InputTests and native AppTests cover the contracts and real
Win32 message feed; WebWindowTests samples its real window-to-Mouse feed at
runner-selected boundaries. Native Debug default/null InputTests and
AppTests pass; wasm-debug InputTests, AppTests, ComponentsTests and
FirefoxWebWindowTests pass. The wasm-release-null InputTests, AppTests and
ComponentsTests pass. The copyable pointer
capture presents a short mouse click as a press then a release next tick,
retaining its sampled position and respecting intervening cancellation.
Component tests and the native-null gallery integration cover that consumer.
Both local Chromium window runs pass the new mouse checks and then fail
at the existing full-screen request with `TypeError: not granted`; they are not recorded as
passing suites. The published mouse contract, input guide and CHANGES.md
explain the coincident edges. Full combined matrix and physical input rates
are separate verification.

<a id="oca-87"></a>
### OCA-87. Reveal a normally visible window after its first completed frame

Selected from [`REV#158`](../review/2026-11-12-work-audit/FINDINGS.md#rev158)
and the recorded first-frame evidence in the client report's live ledger.

**Acceptance**

- The engine shows a normally visible native window only after its first
  frame has completed, without exposing the startup white brush. Failure
  before that frame reports through the existing error route.
- Explicitly hidden startup stays hidden; STARTUPINFO, normal activation,
  requested full screen, shutdown and sample smoke behaviour retain their
  documented contracts. The game needs no platform-specific show call.
- The report's disposition, window/application contracts, template change
  list and CHANGES.md describe the resulting visible behaviour.

**Boundaries and verification:** no splash screen or arbitrary delay. AppTests
and native-null lifecycle cases pin hidden and visible state transitions;
qualify first reveal, activation and full screen on all four native
rasterisers, retaining dated visual evidence separately from automated
results. Follow the app verification plan and required website checks.

**Implementation, 2026-11-16:** the shell defers the native initial show until
the first successful `end_frame`, sizes requested full screen while hidden,
and leaves explicitly hidden startup untouched. No public show API is added.
Native-null AppTests pass the lifecycle, first-draw failure, early-quit and
STARTUPINFO hide/normal/maximized/minimized cases, including a launcher's
visible request overridden by `visible=false`. The startup child also requires
the first drawn back-buffer dimensions to survive reveal, and a maximized
window to restore to the requested size. Maximized geometry is prepared while
hidden, with the launcher's command captured before placement preparation.
Initial-state full-screen transitions also retain the first draw's dimensions
through reveal; pending maximized geometry is settled before drawing.
**Native qualification, 2026-11-17:** the five native Debug CTest selections
pass 112/112 at `5cff44b9`. [The dated visual record](../review/colourwars-reports/window-19/2026-11-17/README.md)
retains eight inspected client-only window captures and engine redraws across
the four rasterisers, windowed and full screen, on the RTX 5080. All first draws
are logged hidden; later completed-frame observations are visible/foreground
with stable client and buffer sizes. The record retains source/library/executable
hashes, commands and snapshot limits; it makes no scan-out or sub-snapshot-flash
claim. The remaining browser/app-matrix and website checks passed in the
[combined checkpoint](../verification/2026-11-17-overnight-checkpoint.md);
the story is closed.

<a id="oca-88"></a>
### OCA-88. Query the dimensions of a loaded texture

Selected from [`REV#31`](../review/2026-11-10/FINDINGS.md#rev31).

**Acceptance**

- RenderResources exposes the dimensions in texels for a TextureHandle,
  with the same handle validation and retained-resource contract as its
  other queries. All five backends return the loaded texture's dimensions.
- The first-picture guide uses the query instead of hand-typed dimensions;
  the public header, reference and CHANGES.md publish the additive API.

**Boundaries and verification:** a whole-texture drawable and device maximum
dimensions are separate proposals. RenderTests cover known sizes, invalid
handles and retained handles, including null; check every render backend and
wasm under the render verification plan, plus the website gate. SM-77 uses
this query rather than adding a second source of texture dimensions.

**Implementation and qualification, 2026-11-16:**
`RenderResources::texture_size(TextureHandle)` returns exact integer texel
dimensions through each backend's validated resource lookup. The first-picture
guide derives its source rectangle and extent from that query, and marks the
development API's release boundary. Native-null RenderTests and D3D11
RenderTests, RenderPixelTests and RenderPixelTestsThroughPost passed, including
non-square replacement dimensions and retained handles. The public-header
reference parser, citation, include-wall and whitespace checks passed. All five
native Debug tracks, both browser tracks and the website gate subsequently
passed in the [combined checkpoint](../verification/2026-11-17-overnight-checkpoint.md).
The story is closed.

<a id="sm-77"></a>
### SM-77. Validate sprite-sheet frames against the atlas

Selected from [`REV#30`](../review/2026-11-10/FINDINGS.md#rev30), after OCA-88.

**Acceptance**

- The loader receives the loaded atlas dimensions and checks the sampled
  minimum/maximum endpoints of every frame and expanded strip with
  overflow-safe arithmetic. Refuse genuinely out-of-atlas regions with a
  diagnostic naming the sheet and offending frame or strip.
- Preserve valid signed rectangles, their sign-based mirroring and existing
  strip expansion, order and coordinates. Rejected content does not partially
  publish a sprite sheet.
- State and test an explicit zero-area policy after reviewing current callers
  and compatibility. Retain the signed-rectangle contract cases; document any
  changed accepted content and its migration in CHANGES.md and the authoring
  guides rather than banning negative dimensions indiscriminately.

**Boundaries and verification:** no implicit clamp, wrapping or atlas packing.
AssetsTests cover valid signed regions, the zero-area policy, sampled atlas
edges, strip expansion and arithmetic limits using the null resource path;
repeat portable cases under wasm and
check the website gate. This does not reopen the separate texture-limit API.

**Implementation and qualification, 2026-11-16:** the reader takes positive
atlas dimensions, supplied by `ResourceLoader` through `texture_size`, and
checks signed endpoints with 64-bit arithmetic for individual and expanded
strip frames. A strip's linear first/last bounds are checked before allocating
its cache; native Debug allocation observation verifies that refusal order.
Individual zero-area frames retain their in-bounds degenerate
definitions; nonempty zero-area strips remain refused, while zero-count strips
keep their unused geometry. No sample content needed correction. Portable
AssetsTests and the migrated ComponentsTests pass on native-null and
wasm-debug; an additional Debug wasm-null AssetsTests run passes the real
atlas-query, rejected-publication and signed-UV recording cases. Public
reference parsing, citation, include-wall and whitespace checks pass. The
website gate subsequently passed in the
[combined checkpoint](../verification/2026-11-17-overnight-checkpoint.md).
The public signature and content migrations are in CHANGES.md and the sprite
authoring guide; the story is closed.

<a id="oca-89"></a>
### OCA-89. Parse a hex colour with an explicit failure result

**Closed 2026-11-16:** parser, contract and native/wasm regressions are
implemented. The combined website gate at `f8108044` passed its type check,
200 tests, 177-page build, internal links and immutable release assembly.

Selected from [`REV#34`](../review/2026-11-10/FINDINGS.md#rev34).

**Acceptance**

- Add an optional-returning `colour_from_hex` beside `colour_from_name`;
  specify the accepted six/eight-digit syntax, prefix handling and alpha
  interpretation, and return absence for malformed input.
- Preserve the constructor and setter's existing documented black fallback.
  Publish the additive API and alpha contract in the header and CHANGES.md.

**Boundaries and verification:** no constructor break or broader colour-space
change. RenderTests cover valid case variants, alpha and malformed lengths,
digits and prefixes in native and wasm builds; run the website gate.

<a id="oca-90"></a>
### OCA-90. Let a game answer a native window-close request

Selected from [`REV#39`](../review/2026-11-10/FINDINGS.md#rev39).

**Acceptance**

- Route native X, Alt+F4 and equivalent close requests through an app/state
  hook so a game may defer or decline closure and show its own confirmation.
  A game with no handler retains immediate close.
- Separate a close request from final programmatic close, with repeated
  requests, state transitions, callback lifetime and teardown specified.
- The minimal template demonstrates its own confirmation policy; its change
  list, public contracts and CHANGES.md explain the new mechanism.

**Boundaries and verification:** the browser cannot promise a veto of tab
closure or arbitrary page navigation; document that limit rather than
simulating a cross-platform guarantee. AppTests and native-null state tests
cover allow, decline, defer, repeat and teardown; follow the app verification
plan, retain browser lifecycle checks, and run the website gate.

**Implemented 2026-11-16:** `State::on_close_requested` and
`StateContext::notify_close_requested` let the current top answer a native
request while retaining its lifetime across queued stack changes. The native
window asks through `WindowNotify`; final quit, close and teardown bypass the
hook. The minimal template reuses its quit question and declines repeat close
requests while it is open. Browser unload behavior is unchanged.

Focused verification in an isolated worktree passed native-null CoreTests,
AppTests, MinimalStateTests and MinimalSmokeTests (4/4); wasm-debug with null
render/audio passed CoreTests and AppTests under Node (2/2), and compiled the
minimal sample and browser window page. The website gate passed. The story's
combined app verification matrix and browser lifecycle runs subsequently
passed in the [combined checkpoint](../verification/2026-11-17-overnight-checkpoint.md).
Those later complete runs close the story; the earlier focused results alone
did not qualify other renderers or page execution.

<a id="sm-78"></a>
### SM-78. Construct scripted pad input alongside the shipping reader

Selected from [`REV#40`](../review/2026-11-10/FINDINGS.md#rev40) and amended
2026-11-16 to answer [issue #122](../review/colourwars-reports/scripted-pad.md).
This supersedes the earlier build-selected-null-only sketch. The constructed
source and local qualification are recorded in the client ledger.

**Acceptance**

- Construction selects either the normal configured XInput/web source or a
  scripted/recording source available alongside it in the same built engine
  library. Preserve ordinary defaults; no global source override, symbol
  replacement or rebuild into a null-only library is required for a fixture.
- State ownership and lifetime of supplied snapshots, source/record storage
  and vibration records. Scripts drive the real Gamepads and Application
  path through connection changes, slot reuse, button edges, suspension and
  vibration expiry/stop/teardown without polling physical pads.
- Tests link the shipping engine library and assert that independently
  constructed readers/sources do not contaminate one another. Publish the
  construction contract, reconcile relevant presets/inventories and update
  CHANGES.md, architecture/seam guidance and public reference together.

**Boundaries and verification:** no game action map, recording file format or
replay system. Deterministic native and wasm tests cover the selected source,
data lifetime, output recording, suspension and ordinary shipping defaults;
XInput and web retain their backend-specific coverage. Physical pad and rumble
acceptance remains separate. Follow the input/app verification owners and
consumer checks; new ctest entries update the inventory in the same commit.

<a id="oca-91"></a>
### OCA-91. Capture non-fatal engine diagnostics

Selected from [`REV#41`](../review/2026-11-10/FINDINGS.md#rev41).

**Acceptance**

- One replaceable diagnostic callback receives existing non-fatal engine
  messages, with stderr as the default and explicit lifetime, threading and
  non-throwing callback requirements. Existing fatal-error propagation and
  the browser's Module.onError contract remain intact.
- Route the current backend and optional-resource messages through it;
  publish the contract and an adopter example, with CHANGES.md updated.

**Boundaries and verification:** no logging framework, channels, macros or
shared fatal-error UI. Focused core/assets tests capture actual messages and
default routing, with relevant backend checks for the moved sites; verify
native and wasm paths, teardown safety and the website gate. A sink is not
a reason to log once per object per frame.

**Closed 2026-11-16:** `engine/core/diagnostic.h` provides one non-owning,
replaceable `noexcept` callback/context pair, synchronous reporting and
stderr default routing. Its contract requires quiescent registration,
context/code lifetime through all engine callbacks, and callback-owned
synchronisation. Trivial constant-initialised state has no teardown
destructor. Current Direct3D/Vulkan, optional-bank and browser post-close
notices use it; fatal exceptions and browser `Module.onError` remain separate.
CoreTests check exact borrowed bytes, replacement, actual stderr defaults,
reset before context destruction and synchronous worker calls on native-null
and wasm Debug null-render/Web Audio builds. AssetsTests captures the actual
missing optional Web Audio bank reason and preserves the required-bank throw;
the D3D11 Debug pixel suite captures a real adapter notice and passes. The
published contract, adopter file-output example and website gate are complete.
The integrated render/app sweep remains the branch's combined validation.

<a id="oca-92"></a>
### OCA-92. Read the platform's reduced-motion preference

Selected from [`REV#60`](../review/2026-11-10/FINDINGS.md#rev60).

**Scope amendment, 2026-11-16.** This extends BDP-22's browser-only startup
selection to Windows and moves the platform query into the app seam. The
sample still samples once at startup; its existing particle counts, heat and
explicit Motion arguments remain game policy. The engine query itself is
fresh on each call and has no listener or window lifetime dependency.

**Implementation and focused verification, 2026-11-16.**
`engine/app/motion_preference.h` exposes the fresh query. Native-null AppTests
cover the real Win32 request with both values and failed reads; wasm AppTests
cover Node's unavailable API. The shared browser fixture in
`tests/app/web/motion_preference_input.mjs` exercises the actual wasm call
with both values, repeated reads and unavailable/throwing queries, and its
standalone run through `run_page.mjs` passed in Chrome 157.0.8103.78.
LineSweeper full/reduced browser pages passed, as did native-null and wasm GL
view tests; the native state case checks explicit effects choice through pause,
resume and menu restart. The website gate passed its check, 200 tests, build
and release assembly. Standard x64-release D3D11 captures on RTX 5080 were
regenerated and all four were byte-identical.

**Combined qualification, 2026-11-17:** all seven app tracks and the website
gate passed in the [checkpoint](../verification/2026-11-17-overnight-checkpoint.md).
The earlier full window fixture stopped at a fullscreen denial; bringing the
headless page to the foreground and correcting Window-owned Promise handling
now let the complete lifecycle sequence pass. The original failure is retained
in the checkpoint receipts.
These automated results do not claim an informal real-device accessibility
session or change a host setting.

**Acceptance**

- Expose the platform preference as a read-only fact through the app seam,
  from Windows' client-area animation setting and the browser media query,
  with a stated refresh/lifetime and unavailable-setting fallback.
- LineSweeper is the first native caller and uses the same preference path
  in its browser build. Its own options/effects remain game policy.
- Public contracts, the reduced-motion guide and CHANGES.md state the
  mechanism and its limits; amend the earlier browser-only scope explicitly.

**Boundaries and verification:** no engine-wide automatic animation changes.
AppTests and browser page fixtures cover both preference values and refresh
semantics without changing the host's settings; LineSweeper view/state tests
pin the game's response. Follow the app verification plan and regenerate
and review captures only if presentation changes, plus the website gate.

<a id="pi-22"></a>
### PI-22. Publish release and development identity to code and CMake

Selected from [`REV#45`](../review/2026-11-10/FINDINGS.md#rev45).

**Acceptance**

- One canonical release value feeds a public version header and CMake;
  a documented development distinction prevents an arbitrary between-tag
  checkout from claiming to be the tagged release. Source revision remains
  a separate identity and works for archives as its contract states.
- The release procedure and release checker hold the header, CMake,
  manifest and release/tag convention to that value and distinction.
- Consumer examples, public reference and CHANGES.md show the supported
  release check without promising compatibility before 1.0.

**Boundaries and verification:** no alias/deprecation policy change or
automatic tag/publication. Offline release-check fixtures exercise agreement,
drift and development states; compile a consumer's header check and inspect
its CMake value, including a source archive, then run the website gate.

**Closure, 2026-11-17:** the combined website gate and complete lint suite
passed at `ad711c05`; the [checkpoint](../verification/2026-11-17-overnight-checkpoint.md)
records the source-specific native/browser checks and consumer fixtures.

<a id="pi-23"></a>
### PI-23. Diagnose a missing consumer dependency at configure

Selected from [`REV#46`](../review/2026-11-10/FINDINGS.md#rev46).

**Acceptance**

- A missing selected engine dependency gives a configure failure naming
  the package, the consumer's manifest obligation and the engine manifest
  to compare, while retaining CMake's useful discovery/error detail.
- Diagnostics respect selected backends and optional material tools;
  a different working consumer baseline is not rejected just for differing.
- The pin-move/consumer guidance and CHANGES.md describe the advice.

**Boundaries and verification:** no manifest rewriting, dependency installation
or runtime staging helper; PI-11 retains its own gate. Configure-only consumer
fixtures omit each applicable package and preserve a successful normal
configuration, with failing-toolchain cases distinguished from missing
manifest entries. Run affected CMake fixtures and the website gate.

**Closure, 2026-11-17:** the combined website gate and complete lint suite
passed at `ad711c05`; the [checkpoint](../verification/2026-11-17-overnight-checkpoint.md)
records the source-specific native/browser checks and consumer fixtures.

<a id="sm-79"></a>
### SM-79. Cover consumer build inputs in the change-list rule

Selected from [`REV#142`](../review/2026-11-12-work-audit/FINDINGS.md#rev142).

**Acceptance**

- Extend the rule's explicit paths to the root CMakeLists.txt,
  engine/math/CMakeLists.txt and the actual consumer-executed CMake scripts,
  alongside the existing governed paths. Inventory execution before choosing
  paths; do not silently govern all tooling or all cmake files.
- The existing `not consumer-visible` opt-out remains. CHANGES.md,
  CONTRIBUTING, AGENTS.md and checker help describe the same policy.

**Boundaries and verification:** this changes policy coverage, not the
judgment of whether an entry is right. Offline checker fixtures prove each
new path fails without an entry/opt-out, passes with either and excludes
unrelated files; run the focused tooling suite, local lint and website gate.

**Implemented 2026-11-16:** the rule inventories the root, engine and math
build files and the six consumer-executed scripts in
[CHANGES.md](../../CHANGES.md#the-rule), including the optional authored-material
embedding command. Original paths retain whole-history checks; additional
paths are strict after the frozen approved-scope baseline `f5c17f32`.
The historical audit distinguishes standalone test wiring and comments from
the consumer include-wall behaviour change in `9bec49e3`; it does not assign
blanket non-visible exceptions. Fixtures prove every added path's missing,
entry and opt-out cases, the old/new boundary, original-path enforcement
before it, and strict coverage in an unrelated repository without that base.

<a id="sm-80"></a>
### SM-80. Detect tracked C++ sources omitted from CMake

Selected from [`REV#51`](../review/2026-11-10/FINDINGS.md#rev51).

**Acceptance**

- A compiler-free check compares tracked .cpp paths under engine, tests,
  samples and bench with their explicit CMake source declarations using
  directory-aware paths, not basename matches.
- Conditional/backend sources count as declared even when not built in the
  host configuration. Unsupported declaration forms and real omissions have
  actionable diagnostics and narrow explicit handling.
- Add the check to the existing lint contract and document its lexical
  limits without claiming every declared source is compiled or tested.

**Boundaries and verification:** no glob-based build enumeration or doctest
case-count floor. Offline fixtures include orphans, duplicate basenames,
relative paths, target_sources and conditional sources; run local lint and
the website gate. No compiler or new CI job is required by this check.

**Implemented 2026-11-16:** `tools/check_source_enumeration.py` compares the
tracked source paths with directory-aware source declarations in tracked
CMake lists. It counts conditional/backend alternatives without configuring,
handles local lists and the existing suite wrapper, and refuses unsupported
source expressions with file/line guidance. The existing lint job and local
runner share its command. [The lexical contract](../source-enumeration.md)
states the supported forms and separates enumeration from compilation/test
execution. Fixtures exercise orphan paths, duplicate basenames, comments,
relative paths, target_sources, conditional lists, assignment/removal,
unknown expressions, caller-relative helpers and CLI failure statuses.

<a id="sm-81"></a>
### SM-81. Qualify native MSVC Release IPO before enabling it

Selected from [`REV#36`](../review/2026-11-10/FINDINGS.md#rev36), using the
[measured IPO record](../performance/2026-11-13-ipo-update-phase.md) as the
starting evidence, not qualification of every build.

**Acceptance**

- Provide explicit native MSVC Release IPO selection and qualify clean,
  incremental and consumer builds plus affected Release test suites before
  enabling it by default in the repository's selected native Release builds.
- Retain precise floating-point rules; record CPU phases, link/rebuild cost
  and executable size against the same source without IPO. Preserve a
  supported opt-out and document any qualification gaps.
- Build policy, consumer guidance and CHANGES.md describe the selected scope.

**Boundaries and verification:** do not set a consumer's global IPO policy or
change wasm/clang defaults. No Vector2F header move is selected. Run affected
native MSVC Release configurations and consumer checks, plus lint and the
website gate; CPU-phase evidence does not establish FPS, display pacing or
the unmeasured Radeon tier. Measurement/runtime authorisation remains explicit.

Closed 2026-11-17: [the qualification](../performance/2026-11-16-native-release-ipo.md)
records all five native Release IPO suites, the same-source OFF baseline,
clean/incremental/no-op/link costs, executable sizes, three consumer policy
and link modes, installed startup and four bounded CPU-phase runs. Fresh
standalone native MSVC Release builds enable the guarded default; explicit
OFF remains supported, with consumer parent policy and browser/clang defaults
unchanged. [The policy](../performance/native-release-ipo.md) states existing
cache behaviour and the dated evidence's source, compiler and hardware limits.

<a id="sm-82"></a>
### SM-82. Establish consistent ASan instrumentation before scheduling it

Selected from [`REV#49`](../review/2026-11-10/FINDINGS.md#rev49).

**Acceptance**

- Define an opt-in native-null ASan configuration with consistently
  instrumented engine, tests and applicable dependencies, including lodepng;
  resolve annotation/link conflicts rather than treating an opt-out as the
  completed instrumentation story.
- Repair the allocation-failure test seam so its intended failure paths
  remain covered under instrumentation. Establish a green full configured
  suite without excluding, bypassing or weakening those tests.
- Only after that qualification, add the planned scheduled lane, its exact
  inventory and the truthful SECURITY/verification documentation together.
  Preserve ordinary builds and keep schedule/settings changes explicit.

**Boundaries and verification:** no fuzzing framework, TSan/UBSan claim or
sanitizer default for consumers. Retain a deterministic sanitizer-detection
probe plus allocation-failure regressions, native-null suite results and a
dependency/instrumentation record; run affected tooling/lint and website
checks. This planning selection runs no job and changes no live setting.

**Local implementation, 2026-11-16:** the isolated native-null MSVC ASan
configuration passes all 24 entries with instrumented lodepng and DirectXTK,
retained STL annotations, unchanged audio failpoint assertions and positive
heap/container detection probes. The [qualification record](../verification-asan.md)
owns exact source/toolchain, dependency hashes and allocator limits. The
separate non-required scheduled/manual workflow was prepared after that local
green result. The local implementation and qualification closed this scope.
As of 2026-11-20 the workflow is published and awaits its first
[hosted run](../verification-asan.md#scheduled-execution).

<a id="sm-83"></a>
### SM-83. Report invalid collider data at the collision/scene boundary

Selected from [`REV#57`](../review/2026-11-10/FINDINGS.md#rev57).

**Acceptance**

- Invalid non-finite collider data has a named, observable result at the
  collision/scene boundary instead of becoming silently uncollidable or
  retired only as a side effect of scene bounds. State the result, timing
  and rejected-object behaviour in the caller contract and CHANGES.md.
- Preserve the documented total behaviour of low-level intersection
  predicates and the valid-shape contact/culling path.

**Boundaries and verification:** no general logging policy, per-object
per-frame log or new shape feature. CollisionTests and SceneTests cover
non-finite coordinates/extents with and without scene bounds, signal timing
and valid controls; run native and wasm portable cases, relevant null scene
integration checks and the website gate. A diagnostic sink does not replace
the boundary's explicit result.

**Completed 2026-11-16.** `CollisionObject::validate_finite_shape()` throws
`std::invalid_argument` naming the collider tag, shape kind and field. The
contact sweep validates every active object before emitting any pair, even
for lone or masked objects; dispatch validates again before each live pair's
remeasurement. A dispatch failure retains earlier callback effects.
`Scene::in_bounds` checks with or without world bounds. `end_tick` expires
contacts, then validates live and pending colliders before bounds retirement
or admission. Rejection keeps ownership, pending additions and removal
requests without new deletion flags; repair the data or explicitly remove
it, then retry. Already flagged and requested removals are excluded.
The low-level predicates and direct broad-phase NaN/infinity oracle remain
unchanged, and finite huge circles with overflowing derived boxes remain
supported. Native Debug default/null CollisionTests and SceneTests pass,
including null culling/fan-out and allocation checks. The same portable
suites pass under wasm-debug and wasm-release-null; the website gate checks
the published caller contracts.

The following fourteen stories are the second decision batch selected on
2026-11-16. Their acceptance describes future work; implementation and
qualification remain open.

<a id="oca-93"></a>
### OCA-93. Identify guide passages newer than the released starter

Selected from [`REV#62`](../review/2026-11-10/FINDINGS.md#rev62) and the
[released-starter run](../review/2026-11-10-first-run/FINDINGS.md#rev62).

**Acceptance**

- Development guide passages that require a feature absent from the current
  starter release carry a note at the point of use, with the first release
  that supplies it or an explicit development-build requirement until then.
- Each affected passage gives the reader a working route: its release's
  documentation or the documented engine/starter update procedure. Preserve
  the development site's default and the immutable release snapshots.
- Review the recorded five mismatches against the current tree and released
  starter; mark verified applicability rather than inventing a future tag.

**Boundaries and verification:** no site-version default change or archive
rewrite. Check the notes against actual API availability and follow the
affected passages with the named starter/version; run focused website
checks and the website gate. Record any procedure not executed explicitly.

**Closed 2026-11-17:** twenty-one point-of-use `GuideVersionNote` instances cover
the five original mismatch themes and the accepted camera, mouse, atlas,
motion-preference, scripted-pad, native-close and diagnostic changes present
in the worktree based on `5cff44b9`. Each identifies the absent `v0.3.0`
feature, explicitly requires development source while no released starter
contains it, and links a related page in the actual immutable `v0.3.0`
snapshot plus the existing release update routes. Template notes distinguish
copied game files from an engine pin. `firstRelease` remains unset rather
than predicting a tag; the component refuses an unpublished first-release
claim, and the versioning owner explains its update after publication.
The current release was re-read from GitHub as `v0.3.0` during qualification.

The same published starter ZIP used by OCA-79 was freshly extracted to
`C:\dev\oca93-release\mygame`. Its initial native build and both ctest
entries passed. These checks used that release's engine throughout:

| Original mismatch | Current correction and observed release result |
|---|---|
| PNG and missing-file wording | The guides name PNG as newer and retain the DDS route. A manifest texture with only `hero.png` failed with one `hero.dds` path; the supported checked-in DDS loaded and the startup smoke passed. The full picture/texconv procedure was not repeated. |
| Arbitrary client size | The note precedes `ApplicationOptions::client_size` and keeps the four presets available. Adding its documented line to the release's main.cpp produced C2039; the original source was restored. No physical window-size judgment is claimed. |
| Pad-combination source | Both source forms now replace the comment through the block immediately before `if (quit_requested)`. Following the first seven two-player steps from the actual code blocks built, passed both native entries, built under `wasm-debug`, passed its Node entry and drew/quit after 60 Chrome frames. No pad was required or qualified. |
| Rule test totals | The current example retains 6/27 and gives release totals 5/19, with relative +3-case/+10-assertion checks. The rule's three files, CMake additions and state call were applied to the release: both entries passed at 5/19; the deliberate wrong check gave one failure at 5/19, and the one-case filter reported four skipped. |
| Browser shell | Instructions allow adding missing canvas/status attributes and explain the old loading line. A real release page with `.wasm` answered 404 stayed at `Loading...` and retained the loader's `Aborted` console report. Adding the documented attributes and current loader handlers, without changing its engine, rebuilt and passed DOM attribute checks and the current 404/failure-line protocol. |

Browser checks used Emscripten 6.0.12 and Chrome 157.0.8103.78,
ANGLE/D3D11/RTX 5080. These are automated page and source-compatibility checks,
not spoken screen-reader, listening, real-pad, phone or informal-play evidence.
New API examples were compared against actual released headers; their runtime
qualification remains with their implementation owners. The current window
guide's sky `Picture` call was also repaired to match the development picture
class's three-argument constructor, with the older five-argument class explained.

The website gate passed with 200 tests, 180 pages and valid internal links.
All twenty-one archive links resolved to actual output files from the frozen
release asset. The default version, published manifest and immutable snapshot
were unchanged. The component hides comparison notes for a tagged snapshot;
no future tag or new release snapshot was created to claim that qualification.

<a id="oca-94"></a>
### OCA-94. Explain the starter's source and setup vocabulary for beginners

Selected from
[`REV#119`](../review/2026-11-10-first-run/FINDINGS.md#rev119).

**Completed 2026-11-17.** *Read your starter's C++* follows `game/main.cpp`,
then `game/states/hello_state.h` and `.cpp` in order, explaining their syntax
and jobs at the recorded beginner floor. Seventeen maintained source excerpts
avoid relying on expert comment blocks. The existing programmer companion is
optional, with its rendering terms grouped for skipping. First-change, the
concepts index and Get Started distinguish those audiences and next steps.
*Setup words* is a lookup glossary, with terms introduced beside the existing
setup steps; it is not a prerequisite assignment. The unavailable companion
introduction is not part of that route.

The reading page names the current source and marks the `v0.3.0` pad-helper,
touch-marker and native-close differences. A newly made development starter
ZIP was extracted and all seventeen excerpt endpoints and their order checked
against its actual three game files. `starter-reading.test.mjs` holds the same
check against the placed-source model, whose existing Python fixture was run
against the real assembler. A deliberate excerpt-order reversal failed that
regression and passed after restoration. The excerpt/guide-anchor checks and
full website gate passed: check, 201 tests, 182 pages, valid links and release
snapshot assembly.

No installation, original first-change command sequence, new C++ build, GUI
session or first-time learner session was run for this reading-only story.
The existing executable commands were unchanged. The broad local lint run
passed its first eleven steps, then hit the separate scripted-pad CI retry
inventory mismatch; that integration repair remains outside this story.

**Acceptance**

- Add a beginner-level reading route through the assembled game's main.cpp
  and hello_state header/source in file order, explaining the syntax and
  responsibilities needed to follow those files. Keep advanced rendering
  discussion and the existing programmer-focused reading route optional.
- A short setup glossary explains the vocabulary on the main Get Started
  route. Introduce necessary terms where used and link the glossary without
  making it a prerequisite reading assignment.
- Make first-change, the concepts index and the reading page agree on their
  audience and next step; avoid sending a beginner first to expert comments.

**Boundaries and verification:** no general C++ course, new learner floor or
promise about the unfinished companion introduction. Quote maintained source
excerpts where possible, check the walkthrough against the assembled starter,
and run website checks, excerpt/anchor tests and the full website gate.

<a id="oca-95"></a>
### OCA-95. Give the assembled starter its own README and comments

Selected from
[`REV#118`](../review/2026-11-10-first-run/FINDINGS.md#rev118).

**Acceptance**

- Keep the full engine source in external/labrador. The starter's root
  instructions explain that it includes a look-alike samples/minimal and
  that the reader edits game/, with full paths where confusion is likely.
- Give the assembled game a concise README describing its actual files,
  targets and guide links. Rewrite stale minimal-sample target names and
  copy instructions in game-owned comments during assembly, while keeping
  the engine's original source unchanged.
- Keep the template's useful change list available and explain any difference
  between its source form and the assembled project's instructions.

**Boundaries and verification:** no engine packaging allowlist or binary-only
starter. Assembly/ZIP fixtures check the resulting paths, target names and
copy, and consumer/rename checks still build, test and install the project.
Update affected walkthrough text and run lint and the website gate.

**Closed 2026-11-17:** assembled starters receive the maintained
`game-README.md`, root ZIP instructions distinguish `game/` from
`external/labrador/samples/minimal/`, and bounded comment-line edits adapt
target names, paths and copy instructions. The complete engine copy keeps
its original sources, README and template change list. Executable game
lines and display-name placeholders are unchanged. Fixtures cover code-string
and line-ending preservation, copied README/ZIP contents and every current
comment rule; the website's source-anchor model is compared with the real
assembler. A real assembled starter builds and passes exactly two native
Debug tests, installs the expected 20 Release files and passes its installed
smoke test. The guide's own rename line builds and passes both SkyHopper
tests. The browser build passes its Node rules test and quits in Chromium
after Escape/Enter. The guide anchors and website gate pass. A manual copy
keeps the template README/comments until its owner changes them, as both
walkthrough routes explain.

<a id="oca-96"></a>
### OCA-96. Offer optional Visual Studio configuration and explain tool downloads

Selected from [`REV#63`](../review/2026-11-10/FINDINGS.md#rev63), with
[`REV#121`](../review/2026-11-10-first-run/FINDINGS.md#rev121)'s decision to
keep vcpkg's default tool-download behaviour.

**Acceptance**

- Offer a maintained .vsconfig and one documented Visual Studio installer
  command as an optional alternative to manually selecting the prerequisites.
  Keep the existing manual route; explain that the file alone does not
  configure a CMake project or install components.
- Validate the component selection and command in an isolated clean-machine
  run before claiming that route works. Identify the Visual Studio version
  and measured install/download costs; do not generalise an earlier record
  to an untested installer version.
- Explain the first configure's normal CMake and PowerShell downloads and
  expected messages. Keep vcpkg's defaults; do not force system binaries or
  add PowerShell 7 as a new prerequisite merely to avoid those downloads.

**Boundaries and verification:** no bundled installer, automatic host install
or prebuilt dependency cache. Check configuration contents, starter assembly
and guide commands together; retain the isolated install/build evidence and
run affected tooling tests, lint and the website gate. REV#121 has no separate
implementation story: its documentation follow-up is owned here.

**Completed 2026-11-16.** The canonical
`website/src/walkthrough/labrador.vsconfig` uses the same five-entry selection
qualified in the [13 November isolated install](../review/2026-11-10-first-run/2026-11-13-visual-studio-install.md)
on Visual Studio Community 2026 18.12.0. Assembly places it at the project
root, and the website downloads those same bytes. The optional prerequisite
route retains manual selection and uses the recorded bootstrapper arguments
inside `start "" /wait`, matching
[Microsoft's wait guidance](https://learn.microsoft.com/en-us/visualstudio/install/command-line-parameter-examples#using---wait).
A GUI stand-in verifies shell waiting, argument forwarding and exit status
without executing an installer. The guide states the measured download,
disk/time costs and the limits of that dated qualification; later installer
versions, a real PC's timing, UAC and restart behaviour are not claimed.
The component IDs were rechecked in Microsoft's current component/config
references and the installed 18.9 catalog without changing the installation.
A shared first-configure explanation shows the recorded normal CMake and
PowerShell messages and explains differing minimum/downloaded versions while
keeping vcpkg defaults. It adds no PowerShell prerequisite.
Starter/rename tooling tests pass. Real assembly, a development ZIP extracted
with Windows tar, and the built website endpoint have identical configuration
bytes, while presets and manifests remain ordinary. The website gate passes.
No install, update, system setting or deployment was performed.

<a id="oca-97"></a>
### OCA-97. Wrap the starter's documented build, test and play commands

Selected from
[`REV#120`](../review/2026-11-10-first-run/FINDINGS.md#rev120).

**Acceptance**

- Provide optional starter build/test/play wrappers that find a suitable
  Visual Studio through vswhere, enter its x64 tools environment and print
  the same commands the manual guide teaches before running them.
- Keep Visual Studio discovery shared between wrappers. Handle missing
  tools, non-default installation paths, project paths with spaces and a
  failed configure/build/test with actionable output and the real exit code.
- The manual prompt-and-command route remains available. The wrappers
  install nothing and do not conceal a failed prerequisite behind a retry.

**Boundaries and verification:** no new build system or bootstrap downloader.
Use isolated fixtures for discovery and failure handling, including non-default
Visual Studio paths, and qualify the assembled wrappers from an ordinary prompt
and by the advertised launch route with the installed tools. Run consumer
checks, tooling/lint and the website gate; retain the tested tool versions.

**Implementation 2026-11-17:** the assembled native launchers share one
PowerShell discovery/environment runner, print the manual commands, preserve
stdout/stderr and real failure codes, and use CMake's cached game name for
play. Isolated native-process fixtures and the ordinary-prompt host consumer
proof are in [the qualification record](../review/2026-11-10-first-run/2026-11-17-starter-helpers.md).
The existing consumer job exercises the optional helpers. The November 20
installed-tool desktop run passed build, both tests and visible launch from
the documented ordinary prompt. Clicking the game's window close control
opened its in-game confirmation. The process later exited and `play.cmd`
returned zero. The final input was unobserved. [Desktop evidence](../review/2026-11-10-first-run/2026-11-17-starter-helpers.md#ordinary-prompt-desktop-run-2026-11-20).

**Owner amendment, 2026-11-17:** installing Visual Studio inside Sandbox takes
too long to be a useful regular test. Retire that installation gate and stop
the current attempt. Existing installer receipts are observations of setup,
not helper acceptance. Use installed-tool execution and focused discovery/path
fixtures; a fresh-machine install is a separate one-off investigation only
when explicitly requested.

<a id="sm-84"></a>
### SM-84. Compile a three-guide pilot against the assembled starter

Selected from
[`REV#133`](../review/2026-11-12-work-audit/FINDINGS.md#rev133).

**Acceptance**

- Start with three finished guide examples, for rules, screens and collision,
  checked against an extracted starter through the existing consumer check.
  Build and run their relevant rules/state/smoke checks rather than merely
  checking that their source text occurs in a page.
- Tie the maintained final examples to the corresponding guide excerpts or
  checks so a changed final declaration or recipe cannot silently drift.
  Intermediate edit steps may have separate snapshots; they need not all
  occur simultaneously in one final source file.
- Record additional build time and maintenance cost before proposing wider
  coverage. Retain the baseline starter, rename and material consumer checks.

**Boundaries and verification:** this selects a pilot, not automatic rollout
to every inline code block or a new required CI job. Verify a deliberately
broken example fails and the three working examples pass from consumer-relative
paths; run affected tooling, local lint and the website gate. Respect OCA-93's
version applicability without changing the site's default documentation.

**Closed 2026-11-17:** `guide_check.py` reads the numbered main procedures in
`your-rule.mdx`, `your-screen.mdx` and `your-collision.mdx`, applies them
independently to a copy of the extracted development starter and runs native-
null consumer rules/state/smoke checks. Complete new files come from the
guide's titled blocks; recipe selectors bind build lists and edits to the
same procedure. The existing consumer job runs the pilot without adding a
job or changing the baseline, rename, release or material checks.

The [dated cost record](../review/2026-11-12-work-audit/2026-11-17-guide-pilot.md)
and its receipt retain the clean ZIP identity, guide/tool/source hashes,
19 command exits and times: baseline 2/2, rule 2/2, screen 3/3 and collision
3/3, plus an intentional compiler typo that failed before exact-byte
restoration and a passing rebuild/retest. The command sum was 49.298 s with
installed packages; the implementation maintains 39 selectors. Wider rollout
is not selected. Hosted timing, the released v0.3.0 starter, browser builds/
pages, optional/intermediate edits and visual acceptance remain unmeasured
by this pilot, as the pages and procedure state.

<a id="oca-98"></a>
### OCA-98. Hand random values from a state into a tested rule

Selected from
[`REV#136`](../review/2026-11-12-work-audit/FINDINGS.md#rev136).

**Acceptance**

- A short starter guide seeds the existing engine Random in an engine-linked
  state, draws the values its example needs and passes those plain values to
  a rules function. The rules target keeps its existing dependency boundary.
- Show deterministic tests of the rule using supplied values and explain
  reproducible seeds, game-owned time seeding and the documented reason that
  standard-library distributions need not match across platforms.
- Use the current Random API and name its supported-version requirement
  consistently with OCA-93.

**Boundaries and verification:** Random's move, shuffle and stream expansion
remain deferred under REV#35; this guide does not require them. Build and test
the assembled example natively and under wasm/Node, check its snippets and
run the website gate. The example makes no cryptographic or replay-format
promise.

**Closed 2026-11-17:** *Roll a die in your game* keeps `Random` in
`HelloState`, draws on a new Space press and passes an integer into a
math-only rules function. Three deterministic cases add six assertions;
neither the rule nor its tests needs Random or another engine library.
The guide explains fixed seeds, call order, the standard-distribution
portability distinction and an optional game-owned clock seed, without
changing the existing API or REV#35's deferral.

The [verification record](../review/2026-11-12-work-audit/2026-11-17-random-guide.md)
retains the released v0.3.0 and development ZIP identities and command exits.
Both fixed/clock variants pass native rules/smoke 2/2, wasm/Node 1/1 and
Chrome Space/quit runs on each starter. Supplemental native-null glyph
recording verifies the actual state's documented fixed sequence and held-key
behaviour on both versions. The v0.3.0 applicability is therefore checked;
the selected three-guide CI pilot has not been expanded.

<a id="oca-99"></a>
### OCA-99. Align a measured line of text with an explicit snapping choice

Selected from [`REV#32`](../review/2026-11-10/FINDINGS.md#rev32).

**Acceptance**

- Add a small pure helper that derives a text origin from measured line
  bounds, an anchor and a stated alignment. Make whole-pixel snapping an
  explicit choice rather than silently rounding every scale or caller.
- Use it at the existing LineSweeper alignment sites so equivalent layout
  choices follow the same measured arithmetic. Publish the additive contract
  and any changed presentation in CHANGES.md and affected guides.

**Boundaries and verification:** layout stays manual; no automatic widget
layout or text engine redesign. Behavioural tests cover odd/fractional sizes,
non-unit scale, alignment choices and snapping. Follow the render verification
owner for changed engine/render code; regenerate and review any changed
LineSweeper captures or goldens under their owners, and run the website gate.

Closed 2026-11-17: `text_alignment.h` publishes a pure `aligned_text_position`
for point and manually supplied rectangle anchors, nine alignment choices,
explicit none/floor snapping and scale. Layout, glyph bearings and renderer
policy remain separate. The three LineSweeper sites retain their snapping
choices and exact placement arithmetic. Native-null and wasm-null RenderTests
and LineSweeperViewTests pass, including a loaded font, empty/multiline,
fractional/non-unit and invalid-input cases, plus the sample's actual recorded
glyph geometry across ten arrangements. All four D3D11 Release website
captures were regenerated before/after and match both each other and the
tracked PNGs byte for byte. The public reference and guide document the helper;
the website gate passes. No image or golden changed.

<a id="srl-23"></a>
### SRL-23. Spawn and retire an object in the collision sample

Selected from [`REV#44`](../review/2026-11-10/FINDINGS.md#rev44).

**Acceptance**

- Extend the existing collision sample with one small object that is spawned
  during play and retires through the documented Scene lifetime mechanism.
  Keep the example's ownership and the tick at which changes become visible
  clear enough to copy.
- Quote compiled sample code in the collision guide in place of the uncompiled
  lifetime snippet. Explain the game-owned spawn/retirement condition and
  what must not retain an object after retirement.
- Retain the collision sample's existing teaching and scripted smoke route,
  adapting its assertions to cover the new lifecycle rather than creating
  a seventh sample.

**Boundaries and verification:** no new engine lifetime API or object pool.
Headless/null sample tests pin spawn, deferred visibility and retirement;
native smoke and browser page checks still quit through their bounded routes.
Run affected sample/tooling checks and the website gate.

**Implemented, 2026-11-17:** trigger entry creates a scene-owned EntryMarker
with a half-second timer and a recorded retirement flag. The guide quotes its
compiled spawn, update and flag methods. Portable cases pin pending admission,
timer/bounds retirement and reset; null drawing records the admission and
retirement boundaries. The original 315-step native smoke route is followed
by 60 stationary steps and checks one spawn and completed retirement.
Native Debug and null sample/smoke checks, wasm Debug Node cases and the Chrome
and Firefox collision pages pass; the website gate passes. The route-end
native capture was inspected, separately from the null recording assertions.

<a id="srl-24"></a>
### SRL-24. State the one-shape-per-CollisionObject limit

Selected from [`REV#80`](../review/2026-11-10/FINDINGS.md#rev80).

**Acceptance**

- State in the design and public scene/collision explanation that one
  registered CollisionObject supplies one Shape. Distinguish the supported
  GameObject containing many ordinary values from a batched collidable API.
- Keep the already implemented churn benchmark's scope and measured evidence
  intact; do not imply that it establishes an unsupported batched collision
  feature or a hardware performance guarantee.

**Boundaries and verification:** no new collision batching or benchmark run.
Check the wording against current signatures and sample use, update quoting
reference pages in the same change, and run local lint and the website gate.

**Documented, 2026-11-17:** the design, public collision/scene contracts,
game concept and collision guide state the one-shape registration boundary,
Scene ownership and the distinct span, object-pointer and contact lifetimes.
The generated reference pages publish the clarified header comments.
The existing churn benchmark and its historical 712–871 ns/object record
are retained; this clarification adds no API or benchmark run.

<a id="oca-100"></a>
### OCA-100. Name and translate the ISO extra keyboard key

Selected from [`REV#82`](../review/2026-11-10/FINDINGS.md#rev82).

**Acceptance**

- Give the ISO extra position a public Key value and stable key_name token,
  translating Win32's OEM extra key and the browser's IntlBackslash code
  to the same logical key.
- Preserve existing key meanings and documented combined-modifier behaviour.
  State the new spelling and supported mapping in the public header, input
  guide and CHANGES.md.

**Boundaries and verification:** no modifier split, OS-owned Windows-key
policy or layout-dependent glyph-label API. Translation fixtures and InputTests
cover both feeds, edges and the fallback for unknown keys; follow the input
verification plan and website gate. Synthetic mapping tests do not establish
physical ISO-keyboard acceptance.

**Implemented 2026-11-17:** `Key::international_backslash` and its same-spelled
token append after the 97 existing valid keys. Win32 non-extended set-1 scan
`0x56` and DOM `IntlBackslash` feed that position; existing Backslash, modifier
combining and unknown-key handling retain their meanings. The Windows SDK
10.0.26100.0 `kbd.h` enhanced-keyboard `T56` table and
[Microsoft's OEM extra-key description](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)
were checked alongside the
[UI Events position definition](https://www.w3.org/TR/uievents-code/#code-IntlBackslash).
The token/ordinal compatibility snapshot, native message feed and portable
DOM mapping/edge tests pass in native-null and wasm-debug-null InputTests and
AppTests (2/2 in each). A bounded Chrome 157.0.8103.78 page probe also passes
synthetic ISO and unknown-code dispatch through the real Window listener,
including default prevention and independent typed text. The committed full
window sequence contains those same checks. No physical ISO keyboard was
used. The nine standalone CMake lint checks, 56 browser-protocol tests and the website gate (200 tests, 180 pages) pass. The combined input/app sweep and
current website gate subsequently passed in the
[November 17 checkpoint](../verification/2026-11-17-overnight-checkpoint.md),
closing this story with the physical-hardware limitation unchanged.

<a id="pi-24"></a>
### PI-24. Retain matching symbols for an optimised Windows Release

Selected from [`REV#91`](../review/2026-11-10/FINDINGS.md#rev91).

**Acceptance**

- Provide an opt-in documented build setting or recipe that emits matching
  PDBs for the actual optimised Windows Release configuration while retaining
  its optimisation, floating-point and runtime choices.
- Explain which executable and symbols belong together, how to retain their
  identities privately and how to use them for a reported failure. Keep PDBs
  out of the normal installed/distributed game folder by default.
- Update the release/debugging guidance and CHANGES.md for any build contract
  added; keep the ordinary Release path unchanged unless opted in.

**Boundaries and verification:** no minidump writer, crash upload or signing
policy. Build a consumer with the recipe, verify debugger symbol loading and
optimised build flags, and check install contents with the existing release
procedure. Run affected configuration/tooling checks and the website gate.

Closed 2026-11-17: the optional copied `release-symbols.cmake` and
[release-symbols guide](../../website/src/content/docs/docs/guides/release-symbols.mdx)
preserve optimization, floating-point, runtime and IPO choices while adding
full native MSVC Release PDBs. The default starter/Release path does not
enable or place the recipe. [Qualification](../performance/2026-11-17-release-symbols.md)
records two real consumer policies, actual compile/link flags, matching
executable/PDB GUID-age and source-checksum loading, real one-shot source
breakpoints and smoke exit zero. The installed game retained exactly its
twenty files and no PDB. Local tooling preserves exact working-tree source
bytes and hashes privately, with relocation, mismatch, timeout and
nonreplacement checks. No dump writer, upload, signing, publication or host
debugger setting change was added; optimized-local and other-platform limits
remain explicit.

<a id="oca-101"></a>
### OCA-101. Explain browser output and browser-only C++ debugging

Selected from [`REV#92`](../review/2026-11-10/FINDINGS.md#rev92).

**Acceptance**

- Add a short browser-debugging section that first directs portable rules
  defects to native debugging, then shows where stdout, stderr and loader
  failures appear for a browser-only problem.
- Document one verified Debug build/source-information route and its browser
  tools, with exact commands, supported tool versions and a small C++ fault
  whose source can actually be inspected or stepped through.
- State what differs from the Release bundle and keep source/debug artifacts
  out of the normal distributable unless the reader explicitly opts in.

**Boundaries and verification:** no debugger framework or default Release
flag change. Follow the documented route on the named browser/toolchain,
retain that evidence and check the guide's commands, snippets and links;
run the website gate. This adds no cross-browser debugging-support claim.

**Completed 2026-11-17.** The browser guide directs portable defects to native
debugging first, explains stdout/stderr and pre-C++ loader failures, then links
the isolated DWARF probe and exact recipe in `tools/browser_debug/`. On
Emscripten 6.0.12, Chrome for Testing 151.0.7922.34 and official DWARF extension
0.2.5854.1, the actual Sources UI paused at `browser_fault.cpp:7`, showed named
parameters/locals, and stepped to line 8 with `total_points: 12`. Correcting the
operator and rebuilding produced 20 at the same C++ step. Console output and a
missing-wasm HTTP 404/abort were also observed. [The dated evidence](../browser-debugging/2026-11-17/README.md)
retains inspected images, accessibility text and source/module/tool hashes.
The helper prepares only the pinned official extension in an empty requested
folder; the verification browser used a separate disposable profile. No default
Release or bundle input changes. The website gate passes its type check, all
200 tests, internal links and 180-page build.

<a id="sm-85"></a>
### SM-85. Report build costs without a hard timing gate

Selected from
[`REV#147`](../review/2026-11-12-work-audit/FINDINGS.md#rev147).

**Acceptance**

- Provide an offline report over recorded Ninja logs and dependency data for
  slow translation units, per-folder work and header fan-out, with an optional
  comparison against a named capture.
- Distinguish elapsed build span from overlapping task-time sums, and label
  any phases or dependency information the input did not record. Retain
  source revision, toolchain, configuration, parallelism and cache context
  for comparisons.
- Document how a maintainer captures and reads a baseline, keeping measurement
  evidence separate from a promise about other machines or clean builds.

**Boundaries and verification:** no hard timing threshold, automatic CI warning
policy or scheduled benchmark. Offline fixtures exercise log/dependency
parsing, missing information, parallel tasks and comparisons; check the report
against an existing real capture, then run local lint and the website gate.

**Closed 2026-11-17:** `tools/build_cost.py` reports an isolated recorded
Ninja window, explicit-output compilation database and dependency snapshot:
slow units, overlapping folder sums, header fan-out and link/archive groups.
Build wall, edge span and summed compiler-edge elapsed remain distinct;
process CPU time and cache-hit counts are unmeasured. Opt-in recording retains
source snapshots, actual options/environment, tool identities, machine facts,
parallelism, declared cache context and input hashes. Comparisons suppress
deltas when recorded context or workload differs. Thirteen offline fixtures
and [the bounded local qualification](../performance/2026-11-17-build-cost.md)
cover malformed/missing inputs and real 29-object captures with 29/29 valid
dependency coverage, plus no-op handling. Existing IPO wall/link receipts
are reused only in their original scope. [The procedure](../performance/build-cost.md)
adds no profiling default, timing threshold or recurring CI policy.

The following eight stories are the third decision batch selected on
2026-11-16. Their implementation and qualification remain open; OCA-108 also
waits for its physical-controller prerequisite.

<a id="oca-102"></a>
### OCA-102. Draw copyable collision-shape outlines with sprite quads

Selected from `GAP#6` in
[the engine comparison](../survey/2026-10-27.md).

**Acceptance**

- Provide a small copyable outline component for the supported collision
  shapes, drawing through the existing white texture and sprite quads.
  Circles use an explicit segment count; the caller chooses thickness,
  colour and which shapes to show.
- Demonstrate it in an existing sample and document copying its source and
  tests. Drawing is const and receives the shape and presentation inputs;
  it does not mutate collision state or advance a simulation.
- Preserve the existing sprite pipeline and normal sample behaviour, with
  changed sample screenshots or guide excerpts updated where applicable.

**Boundaries and verification:** no filled non-quad geometry, new renderer
primitive or automatic engine debug overlay. Headless geometry and null-draw
tests cover each supported shape, segment counts, degenerate inputs and
submitted quads; verify the sample natively and in its browser page, state
visual acceptance separately, and run the website gate.

Closed 2026-11-17: the copyable `shape_outline` source and tests cover the
five collision shape types, explicit 3..1024 circle chords, finite degenerate
boundaries, checked failure before drawing, and const independent-view draws
using fixed geometry storage and existing white-texture quads. The collision
sample owns an O toggle, off by default, and an outline-enabled smoke option;
its guide quotes the compiled caller and documents copying the source/tests.
Native-null component/model/smoke entries and the wasm Node/Chrome page route
pass 3/3 each, including the real native-null toggle binding. An outline-enabled
D3D11 smoke capture on RTX 5080 was inspected and is included in the guide.
Integration regenerated it with the Release sample after composing SRL-23: the
375-tick check still passes, capture occurs at route tick315, and the inspected
image includes one entry marker and its HUD count. Its SHA-256 is
`9df07550df7a8afe3962b1ddb16527985dcdfc01f660c1d44d06a7b02adf3639`.
That visual observation covers the sample's rectangle scene; other shapes
and devices retain separate visual acceptance. No engine primitive, filled
non-quad path or collision-state mutation is introduced.

<a id="oca-103"></a>
### OCA-103. Follow a player through a bounded dead-zone camera component

Selected from
[`IDEA#4`](../feature-candidates.md#idea4-a-bounded-dead-zone-camera-follow-component).

**Acceptance**

- Add a copyable follow component to the local-multiplayer sample, keeping a
  target inside an explicit dead zone and clamping the view to world bounds.
  Define how a world smaller than the viewport is positioned and how resize
  affects the follow state.
- Each player owns independent tracking state. Update changes that state;
  camera queries and draw remain const and safe for the existing view fan-out.
- The camera guide explains the component as game-owned behaviour and quotes
  the maintained example instead of presenting its selection as undecided.

**Boundaries and verification:** no engine follow-camera policy, smoothing
system or camera rotation. Headless tests cover stationary targets, all dead
zone edges, world clamps, small worlds, resizing and independent players;
run affected native/null and browser sample checks, review the presentation
and run the website gate.

**Closed 2026-11-17:** the local-multiplayer sample's copyable `FollowCamera`
keeps one tracking value per player in PlayState. Updates start from a centred
view, then apply the explicit inclusive dead zone and world bounds; subsequent
updates pan only by the excess. World bounds win at edges, smaller axes are
centred and resize preserves the old world-space view centre before constraints.
Queries and draw remain const. The sample reserves its HUD outside each world
view; player movement is unchanged. Guides quote the maintained code and state
its development-sample availability without adding an engine follow policy.

The [dated record](../review/2026-11-12-work-audit/2026-11-17-camera-follow.md)
and receipt retain source/PNG hashes and results: 14 component cases/299
assertions; native D3D11 tests/capture, native-null 2/2, wasm-debug and
wasm-release-null Node checks, Chrome/Firefox pages 2/2, and three reviewed
native/browser captures. A copied-helper target also passes against v0.3.0's
existing Camera API. Physical pad, display/pacing, phone and listening gates
are not supplied by these checks.

<a id="oca-104"></a>
### OCA-104. Generate grid sprite-sheet JSON deterministically

Selected from
[`IDEA#5`](../feature-candidates.md#idea5-a-grid-sprite-sheet-authoring-command).

**Completed 2026-11-17.** `tools/grid_sheet.py` uses only the standard library
to generate the existing unrotated JSON from image/grid dimensions, named
cells and horizontal strips. Output has fixed key/table order, UTF-8/LF and
no machine or time fields. Validation uses unbounded integer arithmetic,
checks emitted signed-int fields and the loader's strip-count limit, and
replaces output only after the definition and temporary write succeed.
Empty-strip geometry and finite timing retain the loader's semantics; the
tool's positive cells and per-table duplicate refusal leave hand-authored
signed rectangles and the runtime schema unchanged.

Sixteen offline fixtures passed, including actual CLI output, deterministic
bytes, refusals preserving existing output and a standalone copy with no
checkout or extra package. The documented command reproduced the delivered
`animation_preview.json` exactly after checkout-newline normalization.
`AssetsTests` and `ComponentsTests` passed in native Debug null and wasm
Debug null, using installed dependencies: the generated fixture traverses
the real reader, the existing atlas traverses ResourceLoader/null resources
and recorded UVs, and the copied example checks looping/one-shot playback.
No image was generated or edited, no new ctest entry was added and no visual
acceptance claim is made.

The authoring contract is [Grid sheets](../grid-sheets.md); the animation
guide has the copyable generation route and keeps manual JSON for released
starters without the new tool. The website gate passed check, 200 tests,
build and release assembly. The broad lint run at the requested `5cff44b9`
base passed its first eleven steps; its 412-test Python suite retained only
the previously identified scripted-pad CI retry-inventory failure, with one
skip. That integration repair remains separate from this authoring story.

**Acceptance**

- A standard-library command generates the existing unrotated sheet schema
  from explicit image/grid dimensions, frame names and strip definitions.
  Identical inputs produce identical JSON and ordering.
- Refuse invalid dimensions, duplicate names, out-of-atlas frames and invalid
  strip extents with useful diagnostics, using overflow-safe arithmetic.
  Preserve existing authored schemas and loader semantics.
- Reproduce the delivered animation example through the command, with guide
  commands that remove manual rectangle arithmetic and name their inputs.

**Boundaries and verification:** no image packing, new runtime schema or
mandatory image decoder. Offline fixtures cover deterministic output and
refusals; round-trip generated fixtures through the actual loader and check
the copied example in native and wasm configurations. Run affected tooling,
lint and the website gate; no tool is installed by this selection.

<a id="oca-105"></a>
### OCA-105. Load PCM WAV files and in-memory banks on every audio backend

Selected from
[`IDEA#11`](../feature-candidates.md#idea11-sounds-from-wav-files-and-from-memory).

**Acceptance**

- Add a shared headless RIFF/PCM reader with explicit supported sample
  formats, channels and rates, producing the engine's checked wave data.
  Truncated chunks, inconsistent sizes and unsupported encodings fail by
  name before publication.
- Add an owned in-memory-bank route through the shipping audio seam on
  XAudio2, Web Audio and null. State data ownership, bank/voice lifetimes,
  memory cost and loop-region behaviour, and verify that caller storage can
  be released after the documented transfer without invalidating playback.
- Expose the WAV asset path and a first-sound guide that needs no XWBTool.
  Preserve existing XWB loading and playback, and update public contracts,
  CHANGES.md, sample/template guidance and notices where dependencies change.

**Completed 2026-11-17.** Shared checked PCM WAV input, device-owned memory
banks on all three backends, the `wave` asset kind and a compiled first-sound
guide preserve the existing XWB route. The full four-track audio plan,
actual XAudio2 endpoint lifecycle and real Chrome WAV pipeline passed;
the copied starter, tooling and website were also checked. The
[input contract and dated qualification](../audio-input.md) record formats,
ownership, limits and evidence. Listening remains open under WEB#3, and
endpoint recovery under REV#8.

**Boundaries and verification:** compressed codecs and streamed music remain
with GAP#2. Reader fixtures compare supported source WAVs with their existing
bank data and cover malformed files. Null and Node recording tests assert
the memory-built bank's actual samples, levels, ordering and lifecycle;
XAudio2 also receives the real backend implementation rather than a silent
stand-in. Follow the audio verification plan and qualify native-endpoint and
browser playback explicitly. Record listening acceptance separately under
WEB#3, keeping any unrun endpoint, browser or listening checks open. Run
affected consumers, tooling/lint and the website gate.

<a id="oca-106"></a>
### OCA-106. Share hit arithmetic over page-authored pointer targets

Selected as the narrowed scope of
[`IDEA#13`](../feature-candidates.md#idea13-a-pointer-hit-test-over-a-focus-groups-bounds).

**Acceptance**

- Provide one pure query over explicit page-authored target rectangles and
  enabled state. Preserve first-enabled-match ordering and half-open edges;
  state the treatment of empty or otherwise invalid target geometry.
- Both the components gallery and LineSweeper pause menu use the shared
  arithmetic while retaining their current expanded row bands, minimum
  widths and coordinate transforms. Raw widget bounds do not replace those
  page-defined targets.
- Focus selection, capture, pointer precedence, gesture completion and target
  expansion remain page policy. Publish the small mechanism and update its
  callers, tests and menu guide without introducing automatic UI layout.

**Boundaries and verification:** no general pointer router or implicit
FocusGroup bounds hit test. Behavioural tests cover edges, overlapping order,
disabled targets, degenerate geometry and misses; null/sample and browser
pointer tests preserve both pages' existing interactions. Follow the owners
for any public UI contract and run lint and the website gate.

**Implemented and qualified, 2026-11-17:** `PointerTarget` and
`hit_pointer_target` provide the pure query without widget lookup, expansion,
capture or activation. Disabled and invalid targets cannot hide later matches;
indices stay in the original span. Both pages retain their authored bands,
minimum widths and coordinate conversion. Native-null UiTests, ComponentsTests
and LineSweeperViewTests passed 3/3, including real pause-state press/hold,
contact order, integral edge sampling, portrait transforms and input priority.
The portable suites, both pointer pages and the existing keyboard-palette route
passed 6/6 under wasm-debug GL and 6/6 under wasm-release-null. The development
page's two observation exports are absent from the packaged module. The menu
guide, reference and CHANGES publish the query, and the website gate passes.
Browser touch is emulated; real-glass acceptance remains in its existing owner.

<a id="sm-86"></a>
### SM-86. Record nominal monitor refresh through the window seam

Selected from
[`IDEA#15`](../feature-candidates.md#idea15-display-refresh-rate-in-the-device-report).

**Acceptance**

- Query the native window's current monitor through the platform-window
  seam and expose optional nominal configured refresh metadata in neutral
  terms, updating it when the window moves to another monitor or the mode
  changes. An unavailable result remains explicitly unknown.
- Keep browser and null configurations unknown where no supported monitor
  fact exists; do not infer a monitor rate from animation-frame intervals.
  Keep platform access behind the seam rather than introducing cross-folder
  backend includes.
- Retain the value and its meaning beside device/display identity in frame
  benchmark records and update the pacing method's collection procedure.
  Publish any added contract and CHANGES.md entry together.

**Boundaries and verification:** this is nominal display metadata, not
achieved FPS, VRR cadence or measured scan-out. Deterministic tests cover
known/unknown records and monitor/mode updates; compare the native result
with the selected desktop display mode in a dated session, keeping that
qualification separate from synthetic checks. Follow the app/render owners
for affected paths, keep unrun hardware checks explicit, and run tooling,
lint and the website gate.

**Implementation and focused qualification, 2026-11-17:** `WindowDisplayInfo` and the Window/Application
`display_info()` getters expose on-demand native monitor/current-mode facts,
with explicit unknown fields, documented whole-Hz meaning and no guessed
rate. A native null renderer retains its real window's supported OS fact;
browser/windowless/closed states stay unknown. Frame results add labeled
before/after display snapshots, collected outside retained frame timings.
Analysis validates and retains optional metadata without changing targets,
measured summaries, verdicts or existing pooling rules. Platform/portable,
serialization and 39 analysis fixtures pass; [the dated session](../performance/2026-11-17-window-display.md)
records a hidden current-mode query matching direct Windows/CIM metadata at
2560 × 1440 / 59 on its selected logical display. Synthetic mode/monitor
updates remain distinct from unrun physical transfer/change and pacing
acceptance. The contract is published, CHANGES.md and collection procedures
state the limits. The combined seven-track app qualification, complete local
lint and website gate subsequently passed at `fadd1a63`, closing the story;
[the PR record](../verification/2026-11-17-pr-current.md) retains the exact
source and receipts. This supplies no new physical monitor-transfer, mode-change
or pacing acceptance.

<a id="oca-107"></a>
### OCA-107. Set a native window title and explicitly request an icon

Selected from
[`IDEA#16`](../feature-candidates.md#idea16-window-title-at-run-time-and-a-diagnosed-window-icon).

**Implementation and focused verification, 2026-11-17.**
`Window::set_title` and `Application::set_window_title` update native text;
the app keeps pre-initialization text for startup. Native startup and runtime
updates refuse embedded NUL, while empty captions remain valid. App/window
options append a defaulted `window_icon_resource` without moving the prior
aggregate fields, including the scripted pad source. Explicit executable
resource lookup fails by name before class registration; class icons borrow
shared LoadIconW handles, which the window does not destroy. Unset keeps the
optional `IDI_ICON` lookup. Browser operations preserve the host title/favicon.

Hidden native tests cover title readback, Unicode/empty/invalid text, unchanged
visibility and size, explicit/default/missing icons, duplicate-class and
later constructor-failure cleanup, shared-handle liveness and app forwarding.
Native-null AppTests/MinimalSmokeTests and wasm GL AppTests/MinimalPageTests
passed. The dedicated browser metadata fixture passed through the actual wasm
constructor and setter, with an unavailable native icon and NUL text ignored.

The template's opt-in `GAME_ICON_FILE` recipe embeds artwork supplied by its
owner; no branding is supplied by default. The test-only one-pixel fixture
proved spaced/multi-dot paths, missing-file diagnostics and installed lookup.
An assembled Release game was configured with the opt-in flag on its actual
native entry, built, passed both tests and installed exactly the existing
twenty-file list. Its named icon group and referenced data passed the portable
PE check, and its hidden installed startup exited zero from outside the source
tree while the original ICO was unavailable. The existing consumer CI job
automates that separate opt-in build/install/metadata/startup path; it adds no
job or required-check name. All seven native build invocations use the existing
retry wrapper.

Compiler-free recipe checks and icon/DPI/release/rename fixtures passed.
The website gate passed check, 200 tests, build, links and release assembly.
Local lint passed all twelve steps, with 414 Python tests and one skip.
The starter counts distinguish the 16-file released copy from the 17-file
development copy, and the rename guide keeps release/history count 27 while
checking development count 29. [Window icons](../window-icons.md) owns the
optional build/install contract.

**Closed 2026-11-17:** the combined seven-track app sweep, complete local
lint and website gate passed at `fadd1a63`; [the PR record](../verification/2026-11-17-pr-current.md)
retains source-specific results. Explorer/taskbar appearance with user artwork and
display scaling were not observed; these automated resource checks do not
claim physical scaling acceptance or introduce an additional owner-DPI gate.
The existing OCA-66 observation remains separate.

**Acceptance**

- A game can update its native window title through the app/window seam.
  An explicit optional icon-resource choice has a stated lookup contract
  and fails clearly when the named resource cannot be loaded.
- Preserve documented default icon behaviour when no explicit icon is
  requested. The minimal template demonstrates an icon resource and the
  release guide explains replacing and packaging it in an assembled game.
- A browser host page retains ownership of its document title and favicon;
  state that boundary for the native operations. Public contracts,
  CHANGES.md and the template change list describe the addition.

**Boundaries and verification:** no window manager or dynamic image-icon
system. Hidden-window tests read back changed titles and cover explicit-icon
success/failure and the default path; consumer packaging verifies the
resource survives installation. Review Explorer/taskbar presentation on the
native desktop separately from automated tests, retain browser lifecycle
checks, and run the app verification plan, lint and website gate.

<a id="oca-108"></a>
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
### OCA-109. Copy a bounded desktop typed-text field

Selected from [`IDEA#1`](../feature-candidates.md#idea1-a-single-line-typed-text-component).

**Acceptance**

- Add a copyable single-line name/label field demonstrated in the components
  gallery, with append, code-point backspace, confirm, cancel, length/width
  limits and focus-loss behaviour stated. The page feeds input and owns the
  editing/focus policy rather than the component polling devices itself.
- Retain UTF-8 input/storage and use the existing `widen` boundary when text
  changes, outside draw. Validate the selected font's renderability and show
  the supported character scope and refusal/fallback policy explicitly.
- Keep the renderer's wide text API and current language limitations; the
  example does not depend on REV#56's declined broad text migration.

**Boundaries and verification:** this is desktop code-point editing, not a
grapheme editor, selection/clipboard system, IME-composition API or mobile
soft-keyboard promise. Headless tests cover multi-byte deletion, limits,
confirm/cancel, unfocused input and unsupported glyphs; native/browser gallery
checks exercise the documented path. Update copied-test instructions and
run affected sample checks, lint and the website gate.

**Completed 2026-11-17:** the copyable `TextField` in `samples/components`
stores UTF-8 and caches wide text on edits. The gallery owns its modal keys,
focus-loss cancellation and input priority, and states its ASCII/font and
12-character limit on screen. Portable cases cover multi-byte deletion,
transactional refusal, length/width/caret bounds, confirm/cancel and inactive
input; native-null cases exercise the real gallery and repeated const draws.
Native D3D11, native-null and wasm component checks, desktop Chrome text and
existing pointer routes, visible native/browser layout inspection and the
website gate passed. [The dated record](../verification/desktop-text-field/2026-11-17/README.md)
retains source/output identities, images, commands and the desktop/font limits.

<a id="oca-110"></a>
### OCA-110. Copy game-owned keyboard rebinding with duplicate refusal

Selected from [`IDEA#2`](../feature-candidates.md#idea2-a-game-owned-keyboard-rebinding-screen).

**Acceptance**

- Demonstrate a copyable capture row and game-owned keyboard action table in
  an existing sample. Refuse a duplicate binding with a clear message, leaving
  the prior table unchanged; provide cancel and reset without silently
  changing another action.
- Ignore the opener until released, cancel capture on focus loss and retain
  a protected route for menu navigation/cancellation after every refusal.
  The page owns which keys/actions can be rebound and when capture begins.
- Use the existing stable `key_name`/`key_from_name` tokens wherever bindings
  are represented as data; display labels are separate from saved identities.

**Boundaries and verification:** no engine action map or controller rebinding
framework. Persistence is a separate example-owned choice. Tests cover capture,
opener release, duplicate refusal, invalid tokens, reset, cancellation and
usable navigation afterwards; exercise native/browser sample flows and run
affected sample checks, lint and the website gate.

**Completed 2026-11-17:** the components gallery's copied `BindingRow` emits
keyboard candidates; its game-owned `GalleryBindings` table refuses duplicate
or protected positions without changing another action. Capture waits for
held keys and the Enter/Space/A opener, cancels on focus loss, and keeps menu
cancel/reset and the original navigation/quit routes usable. The table uses
exact stable tokens and validates a complete loaded pair before mutation;
the gallery persists nothing. Portable policy/capture tests, real native-null
gallery cases with synthetic input and scripted pad snapshots, D3D11 component
checks and visible capture/cancellation, desktop Chrome rebinding plus existing
text/pointer routes, and the website gate passed. [The dated record](../verification/keyboard-rebinding/2026-11-17/README.md)
retains identities, screenshots, commands and the native input qualification
limits. The [public guide](../../website/src/content/docs/docs/guides/rebinding.mdx)
explains how to copy and adapt the page-owned policy.

<a id="oca-111"></a>
### OCA-111. Show best-effort keyboard-layout labels for rebinding

Selected from [`REV#58`](../review/2026-11-10/FINDINGS.md#rev58), after OCA-110.

**Acceptance**

- Expose a best-effort human-readable label for a physical key through the
  input/platform boundary, with an explicit unavailable result or documented
  stable-token fallback on unsupported browsers/platforms.
- Use it in OCA-110's rebinding display, updating or invalidating cached
  labels when supported layout information changes. Keep saved bindings and
  key identity on existing stable tokens, independent of the displayed text.
- The displaying page uses the documented stable-token fallback when its
  selected font cannot render an otherwise available label; font policy does
  not move into the input query.
- State the layout/browser limits and preserve the current key mapping,
  including the separately selected ISO extra-key position.

**Boundaries and verification:** no public text-representation migration,
automatic binding remap or promise that every browser reveals the active
layout. Deterministic tests cover labels, unknown values, unrenderable labels
and the displaying page's fallback; verify
the documented native/browser routes and keep physical-layout evidence
separate. Follow input/app verification owners and run the website gate.

**Integrated 2026-11-20.** The rebinding page displays optional layout labels
and keeps saved bindings on their stable tokens. The [isolated qualification](../verification/keyboard-labels/2026-11-17/README.md)
records native translation, browser cache invalidation and glyph fallback.
The [combined qualification](../verification/2026-11-20-todo-integration.md)
passed the full input/application matrix, lint and the website gate. The
optimized Chromium rebinding route also passed.

<a id="oca-112"></a>
### OCA-112. Preserve valid saves across write and migration failures

Selected from [`IDEA#3`](../feature-candidates.md#idea3-versioned-saves-with-recovery).

**Acceptance**

- Extend the game-owned settings example with one explicit file version and
  migration, temporary-write/replacement on Windows and a reported browser
  flush result. State each platform's actual durability limits.
- Preserve prior valid data when writing, replacing, flushing or migrating
  fails. Keep malformed or future-version data intact until the documented
  recovery policy permits replacement, and offer an explicit retry route.
- Keep schema, serialization and recovery decisions in the example. The
  engine still supplies checked reading rather than a new JSON writer or
  serializer, and this work does not wait for OCA-76's deferred second caller.

**Boundaries and verification:** no universal filesystem transaction promise.
Fixtures cover missing/current/old/future versions, malformed/out-of-range
data, interrupted and failed writes and retry. Browser reload checks exercise
both sync success and failure in an isolated profile; tests use disposable
directories rather than real user saves. Follow the guide in an assembled
project and run affected tooling, lint and the website gate.

**Closed, 2026-11-17:** [Recover a failed save](../../website/src/content/docs/docs/guides/save-recovery.mdx)
copies a separate game-owned store into an assembled starter. Version 1
migrates in memory only; version 2 alternates two complete generations via
an exclusive draft. Checked native writes/flush/close and inactive
ReplaceFileW/MoveFileExW publication retain the acknowledged slot. Explicit
browser flush failure keeps that slot and the pending attempt; retry does
not rotate the previous-copy role. Rejected sync may have persisted new
bytes and is not promised to roll back. Unknown/duplicate keys, bad kinds,
range errors, partial drafts, future versions and conflicting generations
block ordinary saving. Fresh-copy recovery chooses validated previous
values or defaults without changing any originals. One writer per directory
is required; no power-loss, eviction or universal transaction guarantee.

MSVC native-null assembled tests passed (save, ordinary rules and smoke,
3/3); Emscripten 6.0.12 compiled and passed the same save rules under Node.
Real Windows locks denied draft-flush and inactive replacement operations;
both retained the valid generation and succeeded on explicit retry after
unlocking. Chrome 157.0.8103.78 in an isolated profile passed acknowledged
reload, a real aborted IndexedDB write transaction with old-value reload,
retry/new-value reload, future-data refusal and fresh-profile recovery with
original bytes retained. The page checks that abort case, not every storage
failure. Existing consumer jobs now retain optional compiled checks after
baseline/material checks, without changing ordinary starter test counts.
Offline fixture/JavaScript tests and the website gate passed. No live saves
or storage settings changed.

<a id="oca-113"></a>
### OCA-113. Select native and canvas cursor shapes through the app seam

Selected from [`IDEA#17`](../feature-candidates.md#idea17-cursor-shapes).

**Acceptance**

- Add a small native-system/canvas-CSS cursor choice through the app/window
  seam for arrow, hand, text, crosshair, move and not-allowed, with a stated
  default and read-back contract.
- The components gallery is the first caller and chooses its shape from
  page-owned hover/capture state. Canvas changes remain local to the canvas;
  visibility and confinement keep their existing semantics, including the
  selected shape when the cursor is shown again.
- Publish the additive contract, guide example and CHANGES.md entry together.

**Boundaries and verification:** no custom-image cursor subsystem or automatic
widget pointer policy. Hidden-window and page tests cover selection, default,
hide/show and gallery transitions; distinguish platform read-back from
visual inspection. Follow the app verification plan, preserve browser focus
behaviour, and run affected samples, lint and the website gate.

**Implemented 2026-11-17:** the window/application seam now exposes six
`CursorShape` choices with optional requested-state read-back. No explicit
choice retains the native arrow or authored canvas CSS, and visibility and
confinement remain independent. Win32 borrows the predefined
[shared system handles](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroycursor);
the browser temporarily leases only the canvas cursor value/priority using
[CSS cursor keywords](https://www.w3.org/TR/css-ui-4/#cursor). Reset and
teardown restore a still-owned override without overwriting a later page
value/priority change. The gallery chooses hover/captured-drag cues without
new rows or automatic engine widget policy.

Native-null AppTests/ComponentsTests and wasm-debug-null equivalents pass 2/2
each. Chrome 157.0.8103.78 passes the bounded cursor probe's nine lifecycle
fixtures and 24 live CSS checks, plus the gallery hover/Name/drag/quit page
checks. The full window script passes 47 steps before this desktop's known
fullscreen permission denial; the focused probe uses the same committed
cursor checks. These are API/handle/CSS observations, not visual theme or
physical-cursor inspection. The nine standalone CMake checks, 85 browser-protocol tests, source enumeration and website gate (200 tests, 180 pages) pass. The combined seven-track app sweep, complete local lint and website gate
subsequently passed at `fadd1a63`, closing the story. [The PR record](../verification/2026-11-17-pr-current.md)
retains that later qualification; it adds no physical-cursor/theme inspection.

<a id="oca-114"></a>
### OCA-114. Copy held touch buttons and a virtual-stick region

Selected from [`REV#64`](../review/2026-11-10/FINDINGS.md#rev64).

**Acceptance**

- Provide copyable button rectangles answering held state and a stick region
  answering a bounded vector, driven by page-supplied TouchPoints. Demonstrate
  them in an existing sample and document coordinate conversion and copying
  their tests.
- Define multiple-contact ownership, movement outside a region, release,
  cancellation and focus loss. The page selects target geometry, overlapping
  target precedence, action bindings and whether a gesture is accepted.
- Preserve the engine's input mechanism boundary and the existing game's
  controls; the components do not become an engine action map.

**Boundaries and verification:** synthetic fixtures cover simultaneous fingers,
distinct ids, bounded sticks, held buttons and cancellation without starting
another contact. Native/browser sample checks exercise their feeds, while
real-glass, pen and phone acceptance remain under WEB#5 and SM-13 and stay
explicitly open until observed. Run sample checks, lint and the website gate.

**Qualified 2026-11-20.** The [touch record](../2026-11-17-held-touch-controls.md#integration-checks-2026-11-20)
retains native and browser checks of simultaneous contacts, drag, release
and cancellation. The integrated Chromium pointer route passed in Debug and
Release, along with [the combined matrix and local gates](../verification/2026-11-20-todo-integration.md).

<a id="oca-115"></a>
### OCA-115. Report selected-device texture limits and oversized requests

Selected from [`REV#33`](../review/2026-11-10/FINDINGS.md#rev33).

**Acceptance**

- Report the selected device's maximum supported texture dimension through
  a narrow capability contract, with explicit unavailable/non-device meaning
  where appropriate. Keep it distinct from OCA-88's loaded-texture size query
  and D3D12's separate texture-name capacity.
- Oversized-upload refusals name the requested texture, its dimensions and
  the relevant device limit without weakening existing format/size checks.
- Update the public reference, texture guide and CHANGES.md for the contract
  and refusal changes, preserving the already documented D3D12 name cap.

**Boundaries and verification:** no general capability framework or new
allocation policy. Focused tests cover known/unknown limits and diagnostics;
qualify the actual selected-device facts and upload behaviour across affected
render backends and wasm under the render verification owner, then run lint
and the website gate. Software-driver evidence is labelled as such.

**Implementation, 2026-11-17:** the renderer query reports the selected API's
2D dimension bound, with absence before successful device creation, during
loss or recreation, and on null. The shared oversized-request check names the
texture, requested dimensions and known bound before allocation; existing
format and data checks remain. The texture guide separates that device fact
from loaded texture dimensions, PNG admission and D3D12 texture-name capacity.
Common boundary/diagnostic tests and null CPU-texture tests are added, with
native backend notification-cycle cases and a browser restoration fixture.

**Focused checks:** all five native Debug `RenderTests` pass, as do wasm GL
and wasm-null `RenderTests`. All four native `RenderPixelTests` targets and
the wasm pixel/context-loss targets compile. The CMake and offline Node lint
phases, source enumeration and website check, 200 tests and production build
pass. Chrome 157.0.8103.78 on ANGLE/RTX 5080 passes the normal/no-S3TC pixel
and both context-loss entries. The pixel pages report an actual API bound
of 16384; the separate context-loss fixture advertises synthetic 1024 then
512 bounds to prove refresh, with absence during the loss/restoration gap.
The subsequent complete seven-track sweep includes all native pixel entries;
current Vulkan `validate_sync`, complete local lint and the website gate also
passed at `fadd1a63`, closing the story. [The PR record](../verification/2026-11-17-pr-current.md)
retains source, device and receipt identities. API-reported bounds and
synthetic callbacks do not measure a physical device ceiling or hardware loss.

<a id="sm-87"></a>
### SM-87. Report native memory and first-frame timing with defined endpoints

Selected from [`REV#42`](../review/2026-11-10/FINDINGS.md#rev42).

**Acceptance**

- Add report-only native peak working set, private bytes at the stated exit
  endpoint and process-start-to-first-completed-frame timing to the frame
  benchmark and relevant smoke output. Define each clock origin, sampling
  point, unit and unavailable value rather than relabelling an entry-point
  timer as complete process startup.
- Retain source/build/configuration and device identity with the report so
  before/after comparisons use the same workload and endpoints. Memory and
  startup results do not become a device-performance or leak verdict.

**Boundaries and verification:** no hard CI memory/startup thresholds or
unrequested benchmark execution. Deterministic serialization/endpoint fixtures
cover known/unknown records; compare one explicitly invoked native capture
with the measurement sources and retain its limits. Update the measurement
procedure and run affected tooling, lint and the website gate.

**Closed 2026-11-17:** the combined seven-track app sweep, complete local
lint and website gate passed at `fadd1a63`. [The PR record](../verification/2026-11-17-pr-current.md)
closes the integration gate for the defined observation mechanism. The
[bounded collection](../performance/native-process-observations.md#bounded-collection-2026-11-17)
retains its own earlier source, build, device and workload; no new startup,
memory, leak, low-tier or pacing measurement is claimed.

<a id="sm-88"></a>
### SM-88. Request a read-only CI failure report

Selected from [`REV#50`](../review/2026-11-10/FINDINGS.md#rev50).

**Acceptance**

- A manually invoked read-only report groups failed job steps by workflow,
  ref and run attempt over an explicit scope, preserving cancellations,
  retries and incomplete/missing data rather than merging them into failure
  counts or labelling them flakes.
- Support offline captured responses and retain the queried repository,
  time/range and source run identifiers. State aggregation limits and expose
  API/authentication failures without changing remote runs or issues.

**Boundaries and verification:** no scheduled polling, automatic reruns,
notifications or write access. Offline fixtures cover attempts, pagination,
missing steps, cancelled runs and query failures; an explicitly invoked
read-only comparison may qualify the live path. Run tooling/lint and the
website gate; this planning selection queries no account.

**Completed 2026-11-17.**
[`tools/ci_failure_report.py`](../../tools/ci_failure_report.py) is a manually
invoked GET-only report with explicit repository, original-run creation
window and latest/all attempt scope. Attempt-specific metadata/job queries
retain retries separately; cancellation, incomplete observations and missing
steps stay explicit. Bounded pagination, request/run/attempt caps, identity
mismatches, duplicate sources and auth/API failures are reported rather than
silently becoming zero failures. Captured response sets replay offline with
no network fallback. It changes no workflow, schedule, run, issue or setting.
[The command contract and qualification](../ci-failure-report.md) record
limits, exit codes and the public single-run comparison: three report GETs
selected run 43694319140 attempt 1, with one observed failed Firefox-page
step on a work-in-progress ref. Independent source metadata and offline
replay agreed. This is not a flakiness or whole-history finding. Offline
fixtures, tooling/lint and the website gate accompany the local commit.

<a id="sm-89"></a>
### SM-89. Extend weekly configurations after native Release qualification

Selected from [`REV#52`](../review/2026-11-10/FINDINGS.md#rev52), after SM-81.

**Prerequisite satisfied, 2026-11-17:** SM-81's native MSVC Release
qualification and standalone build policy have landed.

**Acceptance**

- Add the four other native Release configurations and wasm-debug to the
  existing weekly schedule as non-required checks, with their exact intended
  inventory and clear selection apart from ordinary pull-request builds.
- Coordinate workflow scope, inventory, required-check documentation and the
  ci_gap_report definition together. Preserve the real-driver and release
  checks that scheduled software execution cannot replace.
- Coordinate the scheduled lane with SM-82's separately gated ASan work so
  their configuration choices, names and qualification records agree without
  weakening either suite or adding an implicit required check.

**Boundaries and verification:** no additional platform-support or hardware
claim. Offline workflow/planner fixtures prove schedule and registration
selection; retain the first qualified hosted results after publication.
Changing scheduling is explicit implementation scope, not an execution made
by this planning record. Run relevant tooling, lint and the website gate.

**Implementation, 2026-11-17:** the separate schedule/manual-only
`weekly-configurations.yml` selects the four additional native Release
presets and `wasm-debug` on the existing Monday 03:17 UTC timing. It checks
their unchanged exact inventories, retains complete test/device output and
uses explicit native Release IPO plus the existing software-driver/material
tool setup. The twenty required PR contexts, the independent ASan preset
and its instrumentation/detection checks, and all seven local release/driver
obligations remain.

**Hosted qualification, checked 2026-11-20.** The workflow is published and
GitHub reported zero runs. SM-89 remains open until the first five hosted
results and their cost evidence are retained in the
[qualification record](../verification-weekly.md).

**Closed, 2026-12-15:** hosted scheduled runs qualified all five pre-`v0.5.0`
configurations on 2026-11-30 and 2026-12-07 (`46347201637`, `47742434020`) and
all four current post-`v0.5.0` configurations (119/119 CTest entries) in
[run 49205954310](https://github.com/matt439/Labrador/actions/runs/49205954310)
on 2026-12-14. Per-job results, software-device evidence, cache states and step
timings are recorded in [verification-weekly.md](../verification-weekly.md#hosted-qualification-2026-12-15).

<a id="sm-90"></a>
### SM-90. Invoke an aggregate counter snapshot when cutting a release

Selected from [`REV#54`](../review/2026-11-10/FINDINGS.md#rev54).

**Acceptance**

- Add an owner-invoked release-procedure step for a small dated aggregate
  snapshot of GitHub views, unique visitors and starter-download counts,
  naming the repository/release, available reporting window and access limits.
- Keep observations separate from inferred demand: automation-driven clones,
  documentation downloads and views do not establish individual adopters.
  Preserve the already recorded v0.3.0 counter evidence.

**Boundaries and verification:** no automatic tracking, scheduled collection,
new analytics service or personal-event data. Verify parsing/formatting on
offline fixtures and qualify account reads only when the owner explicitly
invokes collection. Update the release procedure and run focused tooling,
lint and the website gate; this planning record collects nothing.

**Implementation, 2026-11-17:** `tools/release_counters.py` plans by default
and requires explicit repository, release and latest-fourteen-day window
arguments. Manual `--collect` reads public release/asset metadata;
`--include-traffic` separately requests owner-private aggregate views/uniques.
Sanitized replay inputs and public/private reports stay in separate local
files under ignored `out/`; no workflow or publication hook is added.
Seventeen offline API/replay fixtures cover metric, availability, identity
and privacy boundaries, including the real CLI with `gh` absent from PATH.
The November 12 record remains unchanged. [The manual procedure](../release-counters.md)
retains cumulative-asset and rolling-window limits and makes no adoption
inference. No live collection was invoked; account qualification remains
conditional on an explicit owner invocation. The combined website gate and
complete local lint subsequently passed at `fadd1a63`, closing the story.
[The PR record](../verification/2026-11-17-pr-current.md) retains those results;
closure does not invoke live public or private collection.

<a id="sm-91"></a>
### SM-91. Compare a tag-named release rebuild without publishing assets

Selected from [`REV#70`](../review/2026-11-10/FINDINGS.md#rev70).

**Acceptance**

- An explicitly invoked compare-only procedure takes a named release tag,
  records its source, toolchain and checkout/line-ending convention, rebuilds
  the starter and documentation assets and compares their digests against
  the recorded release identities.
- Preserve both the original asset identity and any mismatching rebuilt
  evidence. Explain missing prerequisites and reproducibility limits instead
  of uploading a replacement or changing the accepted digest.
- Keep the earlier successful v0.3.0 comparison and its CRLF/LF caveat as
  dated evidence, without generalising it to other tags or toolchains.

**Boundaries and verification:** no publication, asset replacement, release
creation, signing, attestation, key management or automatic scheduling.
Offline fixtures prove match, mismatch and missing-input handling; qualify
an explicitly requested tag rebuild separately. Update the release/rebuild
guide and run affected tooling, lint and the website gate.

**Completed 2026-11-17:** the explicitly invoked
[compare-only tool and recipe](../release-rebuild.md) verify a named immutable
release's remote/local tag and source, preserve downloaded originals and
rebuilt starter/docs assets, and report exact matches, mismatches or incomplete
runs with source, toolchain, EOL and command evidence. Twenty offline fixtures
cover the refusal/failure and comparison boundaries. The
[fresh v0.3.0 CRLF run](../verification/release-rebuild/2026-11-17/README.md)
matched both immutable originals by full SHA-256. The earlier 2026-11-13
comparison remains unchanged; signing, publication and replacement are outside
this procedure.

The following eleven stories are the fifth decision batch selected on
2026-11-16. Their entries track implementation and qualification; SM-95
waits for owner-supplied wording. SM-96 uses the independent
release-preparation lane above rather than waiting for the product queue.

<a id="oca-116"></a>
### OCA-116. Offer an opt-in starter browser build/test workflow

Selected from [`REV#48`](../review/2026-11-10/FINDINGS.md#rev48), after OCA-79.

**Prerequisite:** OCA-79's current-release starter repository has completed its
first-push/CI proof, met by the
[2026-11-16 run](https://github.com/matt439/labrador-starter-proof/actions/runs/43874327329).

**Acceptance**

- Provide an optional copyable workflow that builds the assembled starter's
  wasm output and runs its browser smoke/quit checks, with the runtime files,
  artifact paths and necessary CI permissions stated.
- Preserve the ordinary starter's native workflow and manual publication
  guide. Keep source-repository visibility and publicly hosted output as
  separate choices; build/test automation must not imply that source has
  to become public.
- Qualify the assembled consumer project, packaged runtime files and browser
  test protocol, updating guide excerpts and starter change notes together.

**Boundaries and verification:** deployment automation is deferred until the
hosting destination, repository visibility and credential choices are made.
This story adds no deploy job, credentials, account settings or publication.
Offline workflow and packaging fixtures cover paths, permissions and missing
output; the consumer browser check loads the built output, draws and quits
through its bounded protocol, preserving loader and runtime failures. Run
affected consumer/tooling checks, lint and the website gate.

**Closed 2026-11-16:** `website/src/walkthrough/browser-ci.yml` is an optional
second workflow a game copies to `.github/workflows/browser.yml`; neither the
assembler nor the ordinary starter installs it. The guide quotes that file
directly. It requests only `contents: read`, builds `wasm-release`, runs the
game's rules under Node and uses the embedded engine's bundler to gather
`index.html`, `MyGame.js`, `MyGame.wasm`, `NOTICE.txt` and `BUILD.json`.
The mandatory browser check drives that package through the starter's
`Escape,Enter` quit route before a seven-day download artifact is uploaded.
The preparatory Chrome load remains distinct from that required check.

An assembled consumer at `C:\dev\oca116`, from the worktree based on
`102a81c7` with this optional recipe, configured and built with Emscripten
6.0.12. Its one Node rules entry passed. The workflow's command body was also
run directly with only its local SDK path substituted. Its actual bundle
arguments produced the five-file package with full notices, then both Chrome
loads passed: Chrome 157.0.8103.78, ANGLE/D3D11 on the RTX 5080, 60 animation
frames and `Module.onQuit` after `Escape,Enter`. The heap was 17,956,864 bytes
at warm-up and quit; this is no pacing, listening, phone or informal-play claim.
The assembled copy has no Git repository, so its BUILD record honestly names
an unknown commit rather than borrowing the surrounding checkout's identity.

Four offline tests check the permissions, optional installation and artifact
paths and execute the workflow's actual bundler command against fixtures.
They check the five runtime/notice/record outputs, hashes and every licence,
and require failure without a completed BUILD record when each runtime,
notice, licence or SDK-version input is removed. The default native workflow,
manual publication and repository-visibility choices are unchanged. This
recipe's hosted SDK/cache and upload steps remain unrun; no new hosted push,
deployment, credential or publication was performed. The guide, starter
change notes and consumer procedure retain those limits.

<a id="sm-92"></a>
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
The selected alerts-only setting is in place. The [November 17 handoff](../2026-11-17-overnight-handoff.md#completed-isolated-scopes-awaiting-integration)
identifies the prepared Action updates (`455d7be4`) and website dependency
repair (`7d8d1272`). Both are integrated. The local website gate passed its
219 tests and 196-page build, the two Chromium diagram checks passed, and the
lockfile audit reported zero advisories. The [Action record](../action-runtime-updates.md)
holds the pinned revisions. The [hosted qualification](../action-runtime-updates.md#hosted-qualification-2026-11-20)
records the passing required build and website workflows, cache restore and
save, artifact handoffs and master watch. On 2026-12-15 the weekly workflow's
passing run (`49205954310`) was added to that record, and on 2026-12-16 the
sanitizer workflow's passing run (`49733616593`) was added as well; retain a
hosted run of the optional starter browser recipe before closing this story.

<a id="sm-93"></a>
### SM-93. Exercise cross-origin iframe embedding as a regression

Selected as the bounded regression part of
[`REV#72`](../review/2026-11-10/FINDINGS.md#rev72).

**Closed 2026-11-17:** complete combined-root lint and the website gate passed
at `fadd1a63`; the complete browser tracks also pass, including the current
iframe entry. [The PR record](../verification/2026-11-17-pr-current.md) retains
that combined qualification.
`LineSweeperIframePageTests` retains the packaged page's cross-site iframe
route, with independent loopback origins, actual host/frame input routing,
blur pause, quit/replay, default/delegated fullscreen policy and an injected
loader failure. Child renderer diagnostics join the runner's strict failure
path. [The dated record](../port/2026-11-17-cross-origin-iframe.md) names the
clean bundle, browser, renderer, negative control and explicit unrun paths.

**Acceptance**

- Extend the existing bundle/page harness with a cross-origin iframe case
  that exercises click-to-start, focus transfer, play/quit/replay and the
  documented permission-dependent full-screen behaviour.
- Assert the iframe and host's observable states and failures through the
  real bundle route; preserve the earlier one-off evidence as dated evidence,
  not a promise that every browser or external host behaves identically.
- Keep the embed contract and regression registration/inventory in agreement,
  with unsupported or unrun paths named rather than silently omitted.

**Boundaries and verification:** this selects the iframe regression only.
An itch.io account/guide and precompressed .br output remain deferred; no
external-host publication or account setup is included. Use independent
loopback origins for the regression, preserve storage/focus boundaries, and
record browser/device evidence under the web owners. Run runner fixtures,
affected browser checks, lint and the website gate.

<a id="oca-117"></a>
### OCA-117. Reuse existing captures for repository and link-preview images

Selected as the image/metadata part of
[`REV#73`](../review/2026-11-10/FINDINGS.md#rev73).

**Acceptance**

- Choose an existing reviewed LineSweeper capture for the repository README
  and site link-preview metadata, with meaningful alternative text, stable
  asset paths and dimensions appropriate to each published use.
- Keep the image's actual game/revision context and existing licences intact;
  use the existing asset pipeline rather than inventing new game presentation
  or generating an unrelated promotional image.
- Verify the built metadata resolves to the intended image and the README's
  public link/path is valid.

**Boundaries and verification:** announcements, project listings and outreach
remain deferred. This story selects repository/site assets only, with no
messages to third parties or live publication in this planning record.
Review any derived crop or resize visually and run website checks, link/asset
tests, lint and the full website gate.

**Closed 2026-11-17:** the README and site preview metadata use the existing
`linesweeper-play.png`, with its original bytes, 1280x720 dimensions and
meaningful alternative text. The README caption and metadata identify the
scripted October 2026 LineSweeper frame, preserving the D3D11 Release capture
context recorded in [website-plan.md](../website-plan.md). The frame was
inspected again; no crop, resize, replacement artwork or licence change was
made. The selected PNG's SHA-256 remains
`C41960FBD185214D0D4A1624F39EC2D37DDE3D8236BE5836D68A2E5B242186CD`.

The thin Starlight Head override retains the existing title, canonical,
description and card tags, adding image URL/type/dimensions/alt fields through
Astro's current asset pipeline. The postbuild check validates the README path
and every development page against the original PNG bytes. Immutable release
snapshots keep their original metadata. Ten new fixtures cover release-base
routing, missing/duplicate fields, dimensions, altered/missing assets and the
current release-list page. All 211 website tests pass; the type check,
186-page build, internal links and archived snapshot assembly pass. Final
postbuild qualification validates all 186 development pages. All ten focused
CMake/source-enumeration and Node lint phases pass; unchanged Python tooling
had passed the full 13-phase run before this website-only scope.

The README's existing public raw-image path returned HTTP 200 with identical
PNG bytes on this date. Built Open Graph/Twitter fields resolve to the same
1280x720 asset. Independent read-only review found no issue. No announcement,
account change or publication was performed.

<a id="srl-25"></a>
### SRL-25. Generate a curated common-task API quick reference

Selected from [`REV#88`](../review/2026-11-10/FINDINGS.md#rev88).

**Acceptance**

- Add one curated common-task reference page covering the game-facing
  operations an adopter uses first, with declarations generated from the
  existing header reader or maintained compiled sample excerpts.
- Link every entry to its full contract and relevant example/guide. Curate
  the task/name selection, not a separate hand-written copy of signatures
  or default values that can drift from the published headers.
- Keep audience, version identity and the distinction between a quick lookup
  and a complete contract clear; the page does not replace existing module
  and header reference navigation.

**Boundaries and verification:** no second API parser or exhaustive compressed
reference. Website fixtures verify selected names, generated declarations,
source drift and destinations; inspect the emitted page and keyboard links,
then run local lint and the website gate.

**Completed 2026-11-17.** The common-task page selects nineteen public
operations across eight first-game tasks. The existing header reader supplies
all overloads and default values, sharing the full reference's signature
formatter and contract-anchor resolver. Each task links its guide/example,
full contracts and commit-bound header lines. Published game-code audience,
renamed/private selections, changed defaults, overloads and destinations have
fixtures; no second parser or signature list is maintained. The page keeps
version identity and the full reference's ownership explicit.

The website gate passes 205 tests, type checks and a 187-page build with valid
internal links. Chrome 157 inspected the emitted page through the website's
actual directory-index server at 1280 by 900 in both themes and at 390 CSS
pixels wide, with no document overflow. Tab reached all seventeen distinct
contract destinations (nineteen selected names share those destinations), and
Enter opened Application's generated run anchor. All three screenshots were
reviewed. This is desktop-browser layout and keyboard evidence, not physical
phone acceptance. Full local lint passes as recorded in the implementation
commit. The existing module/header navigation remains available.


<a id="oca-118"></a>
### OCA-118. State the unverified external-platform support boundary

Selected from [`REV#89`](../review/2026-11-10/FINDINGS.md#rev89).

**Acceptance**

- Add a brief support-boundary note for Proton, Steam Deck and game/store
  streaming features such as Remote Play Together, identifying them as
  external routes that this engine has not qualified.
- Preserve the current Windows/browser support statement and distinguish
  a game's distribution/service choice from engine online-play support.
  Avoid implying a tested route, automatic compatibility or a native port.

**Boundaries and verification:** no Steam account integration, store setup,
Deck/Linux test run or platform-support expansion. Check any factual external
description against its primary source before publishing the note, verify
its placement/links and run local lint and the website gate.

**Closed 2026-11-17:** the README links to the public Why page's *External
platforms and streaming* section. It names Proton, Steam Deck and Remote Play
Together as unqualified and outside current engine support, separates game
service choices from engine networking, and makes no native-port or
compatibility claim. The brief descriptions link to Valve's primary
[Proton](https://partner.steamgames.com/doc/store/application/platforms/linux/proton)
and [Remote Play](https://partner.steamgames.com/doc/features/remoteplay)
documentation, checked on this date. No platform run, account integration or
store setting was selected or performed.

Verification: the website gate passes its type check, 201 tests, 186-page
build, internal links and archived snapshot assembly. The emitted support
heading and links were inspected. All 13 local lint phases pass (497 Python
tests, two Ninja-dependent skips); a follow-up with Ninja on PATH passes
both skipped fixtures. Independent wording review found no scope issue.

<a id="oca-119"></a>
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
### SM-94. State a bounded outside-contribution policy

Selected from [`REV#94`](../review/2026-11-10/FINDINGS.md#rev94).

**Acceptance**

- State in CONTRIBUTING that scoped bug fixes, documentation corrections
  and tests are welcome, while larger API/features and design changes should
  be discussed before substantial implementation.
- Keep the existing review, validation and landing rules, with no promised
  response time, support service level or compatibility promise added.

**Boundaries and verification:** no new community settings, Discussions,
funding configuration or separately invented policy document. Check the
wording against existing contribution/intake rules and the design trade-offs,
then run local lint and the website gate.

**Closed 2026-11-17:** CONTRIBUTING now welcomes scoped bug fixes,
documentation corrections and tests before its intake procedure. Larger
API, feature and design changes go through discussion before substantial
implementation; engine requests retain the existing client-exhibit and
trade-off rules. Every pull request keeps the review, validation and landing
procedure. No response or review time is promised, and no repository or
community setting changed.

Independent wording review found no conflict with the existing intake,
security or design rules. All 13 local lint phases pass (497 Python tests,
two Ninja-dependent skips followed by both fixtures passing with Ninja on
PATH). The website gate passes its type check, 201 tests, 186-page build,
internal links and archived snapshot assembly.

<a id="sm-95"></a>
### SM-95. Publish owner-supplied agent-use wording

Selected from [`REV#76`](../review/2026-11-10/FINDINGS.md#rev76).

**Prerequisite:** the owner supplies the factual public AI-use disclosure and
any personal assurances they intend to make. This story remains blocked until
that text is available.

**Acceptance**

- Place only the owner's supplied factual description of agent use in the
  chosen public entry points, preserving the intended scope and voice.
- Check its factual statements against the owner-approved process. Do not
  invent personal-review, provenance, quality or authorship assurances on
  the owner's behalf.

**Boundaries and verification:** this selects no additional contributor AI
policy, ban or acceptance rule; those require a separate choice. This record
supplies no public statement. Review the final text with its source wording,
check links and consistency across entry points, and run local lint and the
website gate.

<a id="sm-96"></a>
### SM-96. Refresh preparation for the actual v0.4.0 candidate

Selected from [`REV#149`](../review/2026-11-12-work-audit/FINDINGS.md#rev149).

**Scheduling:** this is an independent release-preparation lane. It may run on
the actual selected candidate while product stories remain unimplemented;
L66 to L128 are not collective prerequisites for cutting the release.

**Acceptance**

- Identify the actual candidate revision and refresh its release checks,
  source/change-list audit and required qualification, including the authored
  material changes introduced at `2b0116cd`. The older November 13 gap report
  remains historical evidence rather than qualifying that newer source.
- Retain exact source/build/device identities, passed results, failures and
  unrun acceptance separately. Reconcile the current test inventory, consumer
  material paths, documentation snapshot and release-note claims with the
  selected candidate and the current release procedure.
- Prepare the reviewable version/change-list/release-note updates and the
  evidence handoff up to the owner-cut release steps. Do not turn every newly
  queued feature into a release blocker or claim that unimplemented stories
  are part of the candidate.

**Boundaries and verification:** the owner still cuts the release commit/tag
and publishes it separately; no tag, asset upload, deployment or release
execution occurs in this planning selection. Use the release checker,
ci_gap_report and required candidate checks under their execution contracts,
keeping real-driver, browser, full-screen and human acceptance limits clear.
Run relevant tooling/lint and the website gate and retain the refreshed packet
against the exact final candidate.

**Done 2026-11-17:** [v0.4.0 qualification](../verification/releases/v0.4.0.md)
records the actual release source,
`f525bc6cac7029e3e4575308620a9b6126f95af9`, its source/change-list audit,
required CI, the 183-entry real-driver sweep and custom-material consumer
coverage. [The immutable release](https://github.com/matt439/Labrador/releases/tag/v0.4.0)
was published at `2026-11-17T03:09:08Z` with verified starter and documentation
assets. The record retains the failed CI attempt, interactive-review block and
unrun human/device acceptance separately. The November 13 preparation remains
historical and does not qualify later materials. Unimplemented stories remain
open; the published-version manifest/deployment follow-up belongs to the
publication PR, and no live deployment observation is claimed here.

<a id="sm-97"></a>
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
[November 17 handoff](../2026-11-17-overnight-handoff.md#completed-isolated-scopes-awaiting-integration)
identifies the retained backend mappings, mutable-contact commits and
Direct3D software-selection draft. The
[November 20 integration](../verification/2026-11-20-todo-integration.md)
records the combined local qualification and the remaining hosted evidence.

<a id="sm-98"></a>
### SM-98. Refuse known software Direct3D by default and preserve explicit CI

Selected from `REV#104` and
[issue #125](../review/colourwars-reports/device-kind.md).

**Acceptance**

- Normal Release Direct3D startup refuses a known software adapter by default,
  consistently with the adapter classification reported to callers. Cover an
  unflagged Basic Render Driver as well as the ordinary software flag, without
  disguising either as hardware or changing the supported hardware floor.
- Provide an explicit supported opt-in for software CI execution and label
  its device/results truthfully. Preserve the rasterising Direct3D test and
  installed-consumer coverage rather than skipping them or silently selecting
  a non-rasterising backend.
- Keep default-refusal tests and explicit opt-in coverage together. State the
  selection/refusal contract, configuration scope and consumer-visible change
  in the implementation's public/build documentation and CHANGES.md.

**Boundaries and verification:** no implicit software fallback for ordinary
Release consumers and no emulation-as-hardware claim. Deterministic selection
fixtures cover flagged/unflagged software and hardware controls; real CI runs
exercise the intended software rasteriser and installed game with explicit
configuration. Follow all affected render/app configurations and consumer
checks, update inventories/required-check records if needed, and run lint and
the website gate. This planning record changes no selection or CI behaviour.

**Qualified 2026-11-20.** Both Direct3D backends passed the local and hosted
default Release refusal fixtures and explicit WARP drawing. The installed
starter reported Microsoft's software rasterizer and completed its hidden
startup check. [Hosted record](../render-software-tests.md#hosted-qualification-2026-11-20).

<a id="oca-120"></a>
### OCA-120. Distinguish genuine startup render-device unavailability

Selected from [issue #123](../review/colourwars-reports/device-unavailable.md).

**Acceptance**

- Add a public exception category derived from `std::runtime_error` for
  genuine startup absence of a usable render device, so a caller can catch
  that condition without treating every runtime error as optional graphics.
- Define and test exactly which startup failures belong to that category.
  Asset/content failures, programming/state errors, shader failures and audio
  failures retain their own meaning rather than being relabelled as a missing
  graphics device.
- Publish its inheritance, message/context and caller handling contract with
  representative consumer usage. Update affected backend errors, tests,
  public-header publication and CHANGES.md together.

**Boundaries and verification:** no universal catch-and-ignore wrapper or
automatic null-render fallback. Error-path fixtures distinguish genuine
device absence from every excluded class, and consumer checks exercise the
specific catch while ordinary `std::runtime_error` handling still works.
Follow affected render/app verification and the website gate; no unavailable
device or platform-support result is claimed by this planning selection.

**Qualified 2026-11-20.** The actual startup paths and typed catches passed
with the native diagnostics and unrelated-error controls. The
[combined qualification](../verification/2026-11-20-todo-integration.md)
records the render/application matrix, the consumer evidence and Vulkan
synchronization check. The public tracker response remains due.

<a id="pi-25"></a>
### PI-25. Expose mutable contact participants with a pinned dispatch contract

Selected from [issue #124](../review/colourwars-reports/contact.md).

**Acceptance**

- Change the callback's other participant from `const CollisionObject&` to
  `CollisionObject&`, allowing a game to mutate/retire it without a const cast.
  Name the old/new signature, update every in-tree override and provide the
  sample migration diff and CHANGES.md entry for this source break.
- Measure each surviving pair once immediately before its dispatch, then
  deliver both callback halves once using that same pre-callback manifold
  with opposite normals. Earlier responses may affect the measurement of
  later pairs; do not measure the second half again after the first mutates.
- Pin deterministic input/registration-order dispatch, including agreement
  between exhaustive and broad-phase enumeration. Retirement during a pair
  does not suppress its already-started other half; later pairs involving a
  retired object are skipped, and destruction stays deferred to `end_tick`.
- State reference/geometry lifetime and mutation limits in the public
  collision/scene contracts and amend design/reference guidance alongside
  implementation and tests.

**Boundaries and verification:** no contact-point addition, event bus or
immediate destruction. Behavioural tests cover mutation from both halves,
pre-measurement reuse, pair order, separation by an earlier pair, retirement
and later-pair suppression with destruction deferred; verify representative
sample/client migration and native/wasm portable cases. Run relevant collision
and scene checks, lint and the website gate.

**Qualified 2026-11-20.** The [integration record](../review/colourwars-reports/contact.md#integration-qualification-2026-11-20)
retains native and wasm pair-dispatch and retirement tests, the assembled
collision guide's three passing tests, and the old/new signature controls
under MSVC and Emscripten. The reviewed Release capture matched the published
outline image byte for byte. The public tracker response remains due.

<a id="oca-84"></a>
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
### SM-75. Close the rest of the 2026-11-05 hygiene review

Selected 2026-11-05 by the owner, who asked for every remaining theme of the
[hygiene review](../review/2026-11-05-hygiene/README.md) to be fixed: H3 to
H17 and H19 to H21, 574 findings from render error handling to comment truth.
They were taken in three waves so that moves land before the comments that
describe them: behaviour, tests, tools and documents; then engine and render
mechanical cleanup; then the comment passes.

**Acceptance**

- Every finding is fixed, or set aside in the review's
  [STATUS.md](../review/2026-11-05-hygiene/STATUS.md) with its reason. A
  symbol ColourWars uses is not renamed for hygiene alone.
- Behaviour changes carry tests and CHANGES.md entries; mechanical commits
  change no behaviour and no golden image.
- The five native Debug presets, `x64-release`, `wasm-debug` and
  `wasm-release-null` pass, with the probes outside the default target built,
  and the Vulkan review's `validate_sync` run reports no hazard.

<a id="sm-73"></a>
### SM-73. Keep backends to their seam contracts and refuse content loudly

Selected 2026-11-05 by the owner from theme H1 of the
[hygiene review](../review/2026-11-05-hygiene/README.md#h1-engine-behaviour-and-contract-fixes-outside-render).
Its 27 findings are source readings at `5cbc6b3`: audio and input backends
that disagree with each other and with their seam headers, calls before
initialisation or after close that crash instead of doing nothing, content
mistakes accepted silently, and `const` on members that write.

**Acceptance**

- Each finding is fixed, or rejected in the review's
  [STATUS.md](../review/2026-11-05-hygiene/STATUS.md) with its reason.
- Each behaviour change carries a test that fails without it, and every
  consumer-visible change a CHANGES.md entry.
- Where backends disagreed, the seam header states the one rule they now
  share. A one-shot asked for while the audio device is suspended is dropped.
- The affected native presets, native null and a wasm build pass.

<a id="sm-74"></a>
### SM-74. Bound untrusted content and keep exceptions out of C callbacks

Selected 2026-11-05 by the owner from theme H2 of the
[hygiene review](../review/2026-11-05-hygiene/README.md#h2-untrusted-input-and-exception-safety).
Deeply nested JSON overflows the stack, an animation count or PNG header can
ask for gigabytes before any check, duplicate JSON keys pass silently, and a
Win32 window procedure lets exceptions unwind through user32 against
`window.h`'s promise.

**Acceptance**

- JSON parses without recursion, and refuses duplicate keys in fixed-schema
  files. Authored frame counts and PNG dimensions are bounded before
  allocation. Each refusal throws the documented exception naming the file.
- An exception thrown while Win32 dispatches a message comes out of
  `pump_until_quit`, and a constructor that throws leaves no live window.
- Each hostile input the review names has a test, including the untested
  `.xwb`, `.dds` and `.spritefont` header refusals.
- The affected native presets, native null and a wasm build pass.

<a id="oca-83"></a>
### OCA-83. Click, tap and drag the components gallery's rows

Selected 2026-11-04 by the owner from `IDEA#6` in
[Feature candidates](../feature-candidates.md), against the
[recommendations of 2026-11-04](../2026-11-04-decision-recommendations.md#idea6-pointer-interaction-in-the-components-gallery),
which advised deferring it for want of a caller. It is OCA-50's optional
follow-up: the gallery wired keys and pads only, and the slider had no
pointer interaction. Pointer policy stays in the page and in copyable
component code, not in `engine/ui/`.

**Acceptance**

- A click or a tap focuses a row and completes only over the row it began
  on; an option row's value steps left or right by the half it lands on;
  a slider's track is dragged and clamps past its ends; Quit quits.
- One contact at a time: the first finger, or the mouse with no finger
  near; a cancelled contact or lost focus completes nothing; keys and the
  pad take precedence within a tick.
- Headless tests cover the slider's endpoint, midpoint and clamped values,
  disabled targets, cancellation on lost focus, release outside the row,
  one active touch id and the mouse after a touch.
- A browser page test drives the gallery through the canvas's CSS geometry
  with a real mouse and Chromium's emulated touch. A real touchscreen stays
  an open check in web-to-be-tested.md.

<a id="oca-82"></a>
### OCA-82. Draw a PNG without converting it first

Selected 2026-11-04 by the owner from `GAP#4` in
[the engine comparison](../survey/2026-10-27.md), taking option A of the
[recommendations of 2026-11-04](../2026-11-04-decision-recommendations.md#gap4-png-and-other-common-image-formats).
A beginner installed `texconv` and ran it with six options before their first
picture appeared, the most expensive step of the first hour at the
2026-10-30 adopter floor. lodepng was already in `vcpkg.json` for the golden
images; it becomes a run-time dependency. Other image formats are not taken.

**Acceptance**

- A `texture` or `sprite_sheet` loads `name.png` when there is no
  `name.dds`, through the same load path and device restore; both files is a
  refusal naming both, and neither names both paths.
- Any PNG colour type decodes to 8-bit RGBA, premultiplied and rounded to
  nearest; headless tests cover opaque, translucent, RGB, grey, 16-bit,
  palette-with-transparency, corrupt and missing files, and null-render tests
  cover the load path's choices.
- The starter's and the website's consumer manifests carry `lodepng`, the
  release notices name it, and CHANGES.md and the minimal template's change
  list give the `vcpkg.json` migration.
- The picture guide offers keeping the PNG, and the texture references name
  both extensions.

<a id="oca-81"></a>
### OCA-81. Open the window at any client size, not only four presets

Selected 2026-11-04 by the owner from `IDEA#10` in
[Feature candidates](../feature-candidates.md), taking option A of the
[recommendations of 2026-11-04](../2026-11-04-decision-recommendations.md#idea10-arbitrary-client-sizes).
A game could ask only for the four 16:9 presets, so it could not open at
1366x768 or 1600x900, choose a 16:10 shape, or fill a laptop's own screen,
while `ResolutionManager` and `Window::resize_client` already took any size.
Monitor-mode enumeration waits for a menu that lists modes.

**Acceptance**

- `ApplicationOptions::client_size` and `Application::set_resolution(const
  Vector2I&)` take any client size; an extent below the minimum window size
  is refused by name, and a refused call changes nothing.
- Hidden-window tests read back the client size at startup and for several
  arbitrary sizes, one below the minimum refused, one past the monitor
  clamped with the layout following, and full screen left back to the size.
- `ResolutionManager::resolution()` keeps meaning the preset last asked for;
  the hidden-window and browser size reports are unchanged.
- The window guide's size section shows a custom size, and CHANGES.md
  records the addition.

<a id="oca-80"></a>
### OCA-80. Collide a round body without the narrow phase throwing

Selected 2026-11-04 by the owner from `IDEA#7` in
[Feature candidates](../feature-candidates.md), taking option A of the
[recommendations of 2026-11-04](../2026-11-04-decision-recommendations.md#idea7-circle-collision-in-the-narrow-phase).
A `CollisionObject` whose shape was a `Circle` compiled and then threw
`std::invalid_argument` from the sweep at the first pair whose bounds
overlapped: the type system accepted what the engine refused, and a beginner
met it mid-game. Balls, round bodies and radial triggers are a common first
shape.

**Acceptance**

- `narrow_phase` measures a circle against a circle and against each polygon
  type, in both argument orders, under the existing `Manifold` contract: a
  unit normal from `a` towards `b`, a positive penetration, touching is no
  contact, and nonfinite input reports none. A circle against a polygon adds
  the centre-to-closest-vertex axis to the polygon's edge normals.
- Narrow-phase tests cover containment, grazing, nonfinite and non-positive
  radii, each polygon type, and agreement with `intersects.h`'s predicates on
  randomised pairs near the origin and at level magnitudes, including that
  the manifold is the least translation.
- `find_contacts` tests pass with circles and polygons in one sweep, and the
  collision sample's tests hold a round post the player meets head on and off
  centre.
- The collision guide and `narrow_phase.h` state the supported pairs, and
  CHANGES.md records the behaviour change.
- The broad phase is unchanged; a shape whose type is `none` still throws.

<a id="oca-79"></a>
### OCA-79. My starter project's first push runs green on GitHub

Added 2026-11-03 by the persona re-review. The near-beginner floor's own
route is the starter ZIP, then *Put your project on GitHub*, then the copied
`ci.yml`, with the engine committed as plain files. That route has never run
its workflow on GitHub: OCA-33 closed on the submodule walkthrough project,
and `GUIDE#8` wrote the sign-in, repository, first-push and Actions steps
from GitHub's documentation without running them
([Beginner guides](../beginner-guides.md)). No story covered closing it.

**Acceptance**

- A starter ZIP of the current release is extracted and committed as plain
  files exactly as *Put your project on GitHub* says. The owner's
  2026-11-16 approval covers its dedicated public starter-proof repository
  and first push under the current owner account; read the actual account
  and review the precise outgoing payload before that external write.
  Its `ci.yml` runs green on `windows-latest`.
- The run's URL replaces the sentence in the CI guide (`ci.mdx`) saying such
  a project has not yet run the workflow on GitHub, and the steps seen for
  real (push output, the Actions pages) replace *Put your project on
  GitHub*'s steps written from GitHub's documentation. The Beginner guides' `GUIDE#8` limitation is updated.
- Automating this at each release (a CI job that pushes the release's ZIP to
  a test repository with a scoped token and waits for its run) needs a
  secret, so whether to do it is recorded as the owner's decision.
- The walkthrough project's own pin moves on its own cadence and is not
  part of this story.

**Approved boundary, 2026-11-16:** the first-push proof is ready work. It
authorises neither this Labrador work branch's push nor publication of new
engine changes, unrelated repositories or recurring starter-push automation.
The current-release payload and the selected account/target are reviewed
before writing; this planning record creates or pushes nothing.

**Closed 2026-11-16:** the live account was `matt439`, and the selected
dedicated public target, `matt439/labrador-starter-proof`, did not yet exist.
The latest release was `v0.3.0`; its 9,265,469-byte starter ZIP matched the
published SHA-256
`25db98b280e50648831ca896dad5bbd7b51788a8051dd29089ce3faa410f5869`.
The outgoing payload was reviewed before repository creation and first push:
1,145 unchanged release files, engine included as plain files, no gitlinks,
build folders, credentials or machine-local files. Its copied workflow is
byte-for-byte today's walkthrough file. The new root commit,
`9d004a4ce2d6cda8d402e94752ed23d8c4aca488`, uses the account's public
GitHub noreply address. The guide's `git init`, add, commit, branch, remote
and first-push commands completed in its order with a clean tree; GitHub CLI
supplied step 4's empty repository.

The push-triggered [run 43874327329](https://github.com/matt439/labrador-starter-proof/actions/runs/43874327329)
passed on `windows-latest` (Windows Server 2025, MSVC 19.51.36260). The
`windows` job took 108 seconds, with configure 71 seconds and build 20
seconds; both `MyGameTests` and `MyGameSmokeTests` passed. It found no cache,
restored zero packages and saved the new vcpkg cache. The repository and
public Actions summary were read directly, and `gh run view` supplied the
job steps, complete logs and final success. The CI and GitHub guides and
GUIDE#8's limitation now retain this real hosted evidence.

This proof used existing credentials: account sign-up, the browser's
new-repository form, Credential Manager's sign-in window, interactive Actions
controls and private billing remain unverified. Browser automation was
unavailable; these limits remain explicit rather than becoming UI acceptance.
Recurring release-push automation remains deferred: no secret, release bot,
deployment or Labrador work-branch push was added, and the separate
walkthrough repository's pin did not move.

<a id="oca-78"></a>
### OCA-78. Start a project from a release ZIP without Git

Selected 2026-10-30 by the owner's decision on the adopter floor. The reader
has very little programming experience and wants to play around; many such
readers stop when the first step is cloning with Git. Get Started's only
routes today are Git ones: Build Labrador clones the engine, and Start your
own project makes a repository, adds the engine as a submodule at a tag,
copies the template and edits it by hand. tools/consumer_check/assemble.py
already makes that project's files for CI's consumer jobs, from one engine
tree and without Git.

**Acceptance**

- Each release offers a starter ZIP. Extracted, it is the project Start your
  own project produces, with the engine at that release inside it, so the
  reader downloads, extracts, configures, builds, tests and plays without
  running a Git command.
- Whether configure needs Git for Windows installed is found by a run with
  Git absent, and Install the tools states the result.
- Get Started leads with the ZIP route. Every step is a copyable block with
  what it prints and what to do when it prints something else. The Git routes
  stay, signposted for readers who use Git.
- CI makes the ZIP from the change under test, then configures, builds and
  tests the extracted project.
- Moving a ZIP project to a newer release, and making it a Git repository
  later, each have a written procedure.

**Implemented 2026-10-30** by *Ship a starter ZIP with each release*.
tools/consumer_check/starter_zip.py writes labrador-starter-vX.Y.Z.zip
(assemble.py's project under one mygame/ folder, the engine tree included,
and a README.txt), deterministically; CONTRIBUTING.md's Cutting a release
attaches it to each release from v0.3.0. Configure needs no Git for
Windows: with Git hidden and vcpkg's caches empty, VS's vcpkg downloaded its
own PortableGit, and the extracted project configured, built and passed its
tests; in Windows Sandbox, with no Git ever installed, vcpkg did the same up
to the missing Visual Studio. Install the tools now marks Git as the Git
route's. Get Started leads with Get the starter project; the Git route's
three pages stay under *With Git instead*. CI's consumer and wasm-consumer
jobs build the extracted ZIP, and consumer keeps it as an artifact. The
guides Move a starter project to a newer Labrador and Put your project in
Git hold the two procedures, run as written between two projects from one
ZIP. `versions:verify` requires each listed release to carry its starter
ZIP beside the documentation asset. Until the site lists such a release,
Get Started sends the reader to the Git route, unless the newest release
has a ZIP, which the reader then downloads with the browser.

CI's half was met by the scheduled
[run](https://github.com/matt439/Labrador/actions/runs/41382891595) of
2026-11-02 at `aa8f5a2`, which made the ZIP in its consumer and wasm-consumer
jobs, extracted it with Windows' tar, and passed both. **Closed 2026-11-03:**
`v0.3.0` carries `labrador-starter-v0.3.0.zip`, made from a clean checkout of
the tag; extracted into a new folder, its README named `v0.3.0` and its build
and both tests passed. Once the site listed the release, Get the starter
project's `curl` line, followed as written, downloaded the same file
(9,265,469 bytes, SHA-256 `25db98b2…5869`).

<a id="sm-72"></a>
### SM-72. Require finite metrics in sprite-font files

Selected 2026-10-29 after SM-71, while hardware, wasm and external gates
remain open. Two independent source reviews trace the file reader through
resource publication and layout. A complete 76-byte, one-glyph RGBA file
can carry a quiet NaN in any of four metric fields while satisfying the
existing count, integer-extent, atlas and payload checks. Source arithmetic
then admits non-finite glyph positions or silently misleading measurements.
The audit executed no bad-value layout, device or floating-exception probe.

| Rank | Current evidence and value | Decision |
|---|---|---|
| 1 | Stored x_offset, y_offset, x_advance and line_spacing pass directly into font layout without a finite check; missing-glyph membership does not validate them. | Select a bounded readable-file contract refinement and field-specific diagnostics before atlas upload in the resource-factory path. |
| 2 | The preceding quad audit confirms separate float conversion of rectangle fields, so its suspected integer-intermediate problem is absent. | Leave that code unchanged; add no speculative regression or atlas constraint. |
| 3 | Programmatic Font validation and arbitrary finite-value accumulation need separate API and arithmetic decisions. | Preserve those mechanisms, every finite bit pattern and the generic byte reader's intentional IEEE bit support. |

This finite-file requirement is a new supported-content choice, motivated by
T6's loud content failures. Neither the previous header nor a verified
external MakeSpriteFont specification supplies an existing finite clause.
The reader header and CHANGES must state the selected contract and behavior
change. The canonical checked-in test font's 286 metric words were inspected
with integer exponent masks and are finite; that says nothing about other
assets, authoring tools or rendered output.

**Acceptance**

- Reject quiet NaN and either infinity in the three stored glyph metrics
  and line_spacing with std::runtime_error naming the file and exact field,
  and the zero-based glyph index for glyph fields.
- Preserve all finite metric bits, including signed zero, negative values,
  finite extremes and subnormals. Add no positivity, magnitude, normalization
  or atlas policy. Finite source values do not guarantee finite arithmetic
  for arbitrary strings or accumulated layout.
- Leave ByteReader's bit contract, programmatic Font construction and all
  layout/drawing code unchanged. Preserve the seven existing reader cases,
  including the real font and SM-69 integer-extent controls.
- Add two parser-only cases: twelve complete-file refusals and rotating
  finite-bit controls over all four fields. Never construct or lay out a
  Font from the non-finite fixtures. A safe old-parser characterization may
  run only the refusal case; its expected twelve failures establish parser
  acceptance, not a layout failure or floating-exception result.
- Run full headless RenderTests on all five native Debug selections and
  Release null after source/cache/object guards, with two build workers and
  one test worker. Run eight standalone checks and website check/tests/build.
  Keep the required wasm selections, full CI and device evidence explicit.

**Qualification**

Implemented 2026-10-29. The file reader checks all three glyph metrics
and line_spacing with isfinite before returning parsed data. Refusal names
the file and exact field, plus the zero-based glyph index for glyph metrics.
The public reader contract and CHANGES describe this new supported-file
restriction. Valid finite data is neither rewritten nor normalized. Generic
ByteReader, programmatic Font construction, layout and drawing are unchanged.

Two engine/header candidates and the single existing test-source candidate
were reviewed independently. All three original hashes and 81 named source
hashes passed fresh guards before any tracked source write. Exact reversal
preserves previous engine code, header line endings and all seven existing
reader cases; only three standard includes and two cases are added to that
test source. No new CPP enumeration or test registration was required.

The refusal case covers four fields by quiet NaN and both infinities in
twelve complete 76-byte files, checking path, field and applicable glyph
index. Twelve rotating controls inspect all four returned metric words,
giving 48 exact bit observations across signed zero, ordinary positive and
negative values, finite extremes, minimum normal values and subnormals.
The existing real-font and integer-extent cases still pass. No non-finite
Font construction/layout or floating-exception probe ran. The optional
old-parser characterization was not run, so no old-code red is claimed.

Full RenderTests pass with zero failures or skipped cases:

| Configuration | Cases | Assertions |
|---|---|---|
| Debug D3D11 | 164 | 4381 |
| Debug D3D12 | 164 | 4381 |
| Debug GL | 164 | 4381 |
| Debug Vulkan | 164 | 4381 |
| Debug null | 190 | 4512 |
| Release null | 190 | 4512 |

Builds used two workers and tests one, serially. Installed dependency-cache,
backend, frozen-source and generated-object guards passed before each run:
21 render CPP objects, or 22 with null recording. Existing Assets object and
null-only recipe macro inventories were also checked; AssetsTests was not
rerun because no asset-loader source changed. No extra fixture tests ran.
These results establish file metadata and existing headless/CPU-recording
behavior, not rasterized output or hardware acceptance.

All eight standalone checks pass, including 49 include-wall fixtures.
Website verification reports zero type diagnostics, 160 passing tests,
145 pages, 436 files and no release snapshot. All website phase exits
are zero and its runner completed. Generated reference HTML contains the
finite-metric requirement and glyph-index diagnostic contract. All other
named source hashes still match after verification.

Wasm and full-CI qualification passed on 2026-10-29. Complete RenderTests
pass under Node with zero failures or skips: wasm-release and wasm-debug
161 cases/4375 assertions, CI's wasm-release-null override 187/4506. The
three cases fewer than native are the native-only HRESULT cases. Both new
cases ran in all three. CI run 40836037123 on b96bad6, which contains this
change, passed all twelve jobs, including RenderTests in every native Debug,
x64-release, wasm and wasm-null job. No device or browser acceptance is
claimed. No general finite-output guarantee, authoring-tool specification
claim or magnitude cap is introduced.

- [x] **[SM-71](#sm-71)** Should - S - The Outside Adopter, The Sole Owner-Maintainer: Cache representable strip frames without intermediate overflow

<a id="sm-71"></a>
### SM-71. Compute the complete strip frame origin before narrowing

Selected 2026-10-29 after SM-70. The bounded strip-reader audit confirmed
that private calculate_frame multiplies index by width in int before adding
the first origin through RectangleI::offset. Three frames suffice to overflow
that intermediate even when every mathematical final rectangle fits.

| Rank | Current source evidence and value | Decision |
|---|---|---|
| 1 | First x INT_MIN, width 1073741824 and count 3 yield origins INT_MIN, -1073741824 and 0, with all right edges representable. The last product is 2147483648, outside int. Existing JSON integer and strip contracts admit the fields and negative origins. | Select whole-expression wide arithmetic and successful cancellation regressions. |
| 2 | Small products can also make a final origin unrepresentable: x INT_MAX-1, width 1, count 3 ends at INT_MAX+1; the lower analogue ends at INT_MIN-1. | Define the direct constructor's error and annotate authored failures in the same bounded repair. |
| 3 | Generic RectangleI arithmetic, positive dimensions, atlas bounds and direct negative-count policy need separate decisions/evidence. | Keep out; preserve existing geometry and SM-63's authored count guard. |

Two independent source reviews establish the constructor/cache call chain,
actual integer fields, admitted schema and three-entry allocation. They also
confirm negative-product cancellation with x INT_MAX and width -1073741825.
Neither source review executed an extreme fixture or the original
overflowing expression; no old-code red is claimed. The upper/lower refusal examples do not imply that
all their derived right edges fit; only the computed origin field is in scope.

**Acceptance**

- Evaluate the complete origin-plus-index-times-width expression in int64
  with casts before arithmetic. Check the final x against the field's int
  range, then assign directly. Do not reject a wide intermediate product
  that the origin cancels back into range, or narrow an offset first.
- Cache unchanged y, width and height. Keep public frame_rect an indexed
  const reference with its existing invalid-index behavior. Prevalidate the
  last origin before capacity reservation for positive counts: the linear
  sequence's endpoints bound all origins. Zero count computes no coordinate;
  zero width and representable signed geometry remain supported. Leave the
  existing direct negative-count path untouched and unexecuted.
- Document std::out_of_range from direct construction for an unrepresentable
  cached x, with frame/index/coordinate context. The authored sheet path
  annotates that failure with file, strip location and name as runtime_error;
  do not catch unrelated allocation failures or alter the existing count guard.
- Add a focused, explicitly enumerated metadata-only RenderTests source and
  authored AssetsTests cases. Check both cancellation directions, ordinary
  and boundary/zero controls, upper/lower refusal, zero count and bad indices
  only after compiling the repaired expression. Preserve existing test bodies.
- Run complete native RenderTests and AssetsTests across all five Debug
  render backends and Release null with fresh source/cache/object/macro
  guards, two build workers and one test worker. Run eight standalone checks
  and website check/tests/build; publish the constructor contract and record
  the behavior change in CHANGES. Keep required wasm/full-CI and device
  qualification explicit; source implementation is independent of those stops.

**Qualification**

Implemented 2026-10-29. The complete coordinate is evaluated in int64
before an int-range check and direct x assignment. Positive counts validate
their last origin before capacity reservation; zero count skips coordinate
calculation. Cached y/width/height, timing, looping, public index checks and
the existing direct negative-count behavior remain unchanged. The authored
path annotates only out_of_range, leaving JSON, length_error and bad_alloc
behavior outside that catch. Both public contracts and CHANGES describe the
new behavior without a valid-content migration.

Four engine/header candidates and three test/enumeration candidates passed
independent source reviews. Fresh guards held all originals, the absent new
test path and 76 named source hashes before application. Reversal preserves
engine code outside the selected changes, the old Assets test prefix and
every old CMake byte outside one alphabetical source entry. The new CPP and
appended C++ are ASCII; existing CMake Unicode comments and line endings are
preserved. A temporary transport interruption affected a known-unexecuted
source-proof read only; state was reconciled after restoration, with no
duplicate source application or test run.

Six direct metadata cases cover both product-cancellation directions,
ordinary/signed/zero-width/exact-origin controls, upper/lower refusals, zero
count and invalid indices. Three authored cases check cancellation, a failure
after a valid preceding strip with the correct file/strip/index/coordinate
diagnostic, and zero-count unused geometry. All extremes run only against
the repaired expression. No original UB path or old-code red was executed.
These checks inspect stored rectangles, not unrelated derived edges or pixels.

Complete native suites pass with zero skipped cases:

| Configuration | Render cases/assertions | Assets cases/assertions |
|---|---|---|
| Debug D3D11 | 162 / 4012 | 79 / 637 |
| Debug D3D12 | 162 / 4012 | 79 / 637 |
| Debug GL | 162 / 4012 | 79 / 637 |
| Debug Vulkan | 162 / 4012 | 79 / 637 |
| Debug null | 188 / 4143 | 80 / 647 |
| Release null | 188 / 4143 | 80 / 647 |

Builds used two workers and tests one, serially across configurations and
suites. Each runtime followed installed-cache/backend, candidate/source,
generated-object and null-macro guards. RenderTests has 21 CPP objects or
22 with null recording; AssetsTests has seven. The existing null-only text
recipe remains absent from non-null builds. No extra fixture tests ran.
These are headless metadata and CPU-recording results, not an API device,
rasterized output or hardware acceptance.

All eight standalone checks pass, including 49 include-wall fixtures.
Website verification reports zero type diagnostics, 160 passing tests,
145 pages, 436 files and no release snapshot. All phase exits are zero,
the runner completed and the final process return is zero. Generated HTML contains the
new constructor and authored-loader contracts. Full source/candidate
identity and other boundary hashes remain verified afterward.

Wasm and full-CI qualification passed on 2026-10-29. Under Node, RenderTests
passes 161 cases/4375 assertions in wasm-release and wasm-debug and 187/4506
in CI's wasm-release-null override. AssetsTests passes 79/637 and 80/647, with
zero failures or skips. All nine new cases ran in each configuration. CI run
40836037123 on b96bad6, which contains this change, passed all twelve jobs,
including both suites in every native Debug, x64-release, wasm and wasm-null
job. No device, rasterized-output or browser acceptance is claimed. There is
no allocation cap, general RectangleI refactor, atlas/positivity policy or
new graphics feature.

<a id="sm-70"></a>
### SM-70. Clarify Registry presence and resource lifetime

Selected 2026-10-29 after SM-69's native/source checkpoint, from the
independent follow-up already ranked by SM-68 and SM-69. Their remaining
hardware, wasm and external qualification gates do not block this prose
repair. Current source and eleven existing Registry cases already establish
the behavior; no new resource API or failure policy is needed.

| Rank | Evidence and value | Decision |
|---|---|---|
| 1 | The published contains comment says a released resource is indistinguishable from loaded, but the code returns false for empty slots and existing release/refill cases assert that. The introduction also overstates live-or-throw as applying to resolve rather than get. | Select the caller-contract correction. |
| 2 | Header and test prose say device loss releases Font data. All five actual RenderResources release methods release textures while its header keeps font/sheet metadata. | Include the same-header lifetime example and generic test introduction in the bounded two-file repair. |
| 3 | Custom-storage exception behavior and extremely large table indices need additional evidence and a separate contract decision. | Do not change implementation or add speculative test infrastructure. |

**Acceptance**

- State that get returns a live resource or throws, while resolve retains
  the name-to-slot contract. Missing names and empty/released slots fail
  contains; a released name still resolves and get throws until refill.
- Use texture storage as the device-loss example. Describe the existing
  test as generic release/refill coverage, without implying an actual
  graphics-device session or that font metadata is released.
- Apply only four whole-line comment replacements in registry.h and its
  existing test introduction. Preserve declarations, directives, code,
  every one of eleven complete test bodies, original line endings and ten
  related source/fact hashes. Add no duplicate behavioral test or API.
- Run eight standalone checks and website check/tests/build; verify the
  corrected public Registry reference. Classify `not consumer-visible`
  under the existing policy, with no behavior entry or caller migration.
  Keep all actual device, browser, wasm and owner gates unchanged.

**Qualification**

Implemented 2026-10-29 as four complete line-comment replacements in
the header and the comment preceding its existing release/refill case.
Fresh original/candidate hashes and ten related source/fact hashes pass.
Exact forward/reverse reconstruction preserves all declarations, includes,
directives and executable code; all eleven complete test bodies and both
files' original ASCII/CRLF form remain unchanged. Independent review agrees
on the same candidate bytes and current contract evidence.

The get/resolve/contains implementation and existing assertions establish
the corrected presence behavior. Source checks of all five render resource
release methods support the texture example; no new device-loss session is
implied. No duplicated behavior test or new CoreTests run was needed for
this comment-only change. The Assets inline example and publication entries
are unchanged.

All eight standalone checks pass, including 49 engine include fixtures.
Website check reports zero type diagnostics, 160 tests pass and the build
produces 145 pages and 436 files with no release snapshot. All phase exits,
runner completion and the final process return are recorded as success.
Generated Registry HTML contains the corrected lookup/presence/lifetime
contracts and omits both obsolete claims. This is `not consumer-visible`
under the existing policy: there is no source or behavior migration.

The separate animation-strip source audit remains a candidate until its
small-input arithmetic exhibit and contract are independently confirmed.
No hardware, wasm, browser, network or owner gate is resumed or qualified
by this documentation work.

<a id="sm-69"></a>
### SM-69. Refuse unrepresentable sprite-font glyph extents

Selected 2026-10-29 after SM-68 from a bounded DDS/sprite-font source audit.
The existing file reader constructs RectangleI with `right - left` and
`bottom - top` evaluated in signed 32-bit arithmetic on the supported
targets. Valid signed edge fields can have an unrepresentable difference.
The count and atlas guards cannot prevent this later arithmetic overflow.

| Rank | Source evidence and value | Decision |
|---|---|---|
| 1 | Opposite int32 endpoints produce plus or minus 4,294,967,295 for either width or height. A complete 76-byte, one-glyph, 1x1 RGBA font reaches the subtraction after reserving one entry. The RectangleI constructor only stores ints. | Select the narrow arithmetic repair and fixed-code regressions. |
| 2 | Registry presence and obsolete font device-loss prose have a separately reviewed two-file correction. | Keep for an independent follow-up after this correctness repair. |

Two independent source reviews agree on all four width/height overflow
examples and the complete small-file layout. No malformed fixture was run
against the original overflowing expression, and no old-code failure is
claimed. The DDS layout guards were source-consistent in the bounded audit;
no additional format defect or arbitrary parser limit is inferred.

**Acceptance**

- Promote the signed edge operands before subtraction, compare both
  differences with RectangleI's int representation bounds, then narrow and
  construct. A rejected extent throws runtime_error naming the file and
  glyph/rectangle problem before the overflowing expression can occur.
- Preserve every representable difference, including negative and zero
  extents. Add no atlas-coordinate, Unicode, positive-glyph-area, metric or
  line-spacing policy, dependency, public API or general parser framework.
- Use the existing ScratchFile fixture and a complete 76-byte synthetic
  font to check the four overflow directions only against the fixed reader.
  Require useful extent/glyph diagnostics as well as the path, so a fixture
  that failed for some unrelated truncation would not pass. Verify ordinary,
  zero and exact signed-limit controls by reading stored metadata only.
  Preserve the existing real-font and malformed-file test bodies.
- Run complete headless RenderTests on all five native Debug render
  backends and Release null, after current source/cache/generated-object
  boundary checks. Use two build workers and one test worker, serially.
  Run eight standalone checks and website check/tests/build; keep the
  required wasm/CI and device/browser qualifications explicit and stopped.
- Record the malformed-input behavior change in CHANGES.md. Valid font
  content needs no migration; do not regenerate or claim rasterized images.

**Qualification**

Implemented 2026-10-29 with checked int64 operand promotion, int bounds
before narrowing and file/glyph/extent diagnostics. The two frozen CPP/test
candidates passed independent source review; a separate reversal reproduces
the original reader outside the conversion and every existing test body.
Both candidates are ASCII/CRLF, with no new header, translation unit, API,
dependency or registration. CHANGES records the malformed-input behavior
change and unchanged representable geometry; valid fonts need no migration.

The two added cases use complete 76-byte files. Four rows reject width and
height overflow in both directions after the guard is compiled. Four safe
controls retain ordinary geometry, zero area and both signed-limit extent
combinations. Stored coordinates/sizes, line spacing and the complete 1x1
atlas/pixel payload are checked without measuring, drawing or deriving
extreme geometry. The real-font and existing malformed-file cases remain.
No original overflowing expression was run and no old-code red is claimed.

Complete native RenderTests pass with zero skipped cases:

| Configuration | Cases | Assertions |
|---|---|---|
| Debug D3D11 | 156 | 3942 |
| Debug D3D12 | 156 | 3942 |
| Debug GL | 156 | 3942 |
| Debug Vulkan | 156 | 3942 |
| Debug null | 182 | 4073 |
| Release null | 182 | 4073 |

Builds used two workers and tests one, serially across the six selections.
Installed dependencies, backend selections, 68 named source hashes and the
two candidate hashes were guarded. Before each runtime the generated test
object inventory matched twenty CPPs, or twenty-one with null recording;
no additional fixture tests were selected. Other boundary sources held.
These are headless metadata/refusal and CPU-recording results, not graphics
API device, rasterized output or hardware acceptance.

All eight standalone checks pass, including 49 include-wall fixtures.
Website check reports zero type diagnostics, 160 tests pass and the build
produces 145 pages and 436 files with no release snapshot. Each website phase
and the full runner record success; the final process return was zero.
The existing public reader/error contract is present in generated HTML.

Wasm and full-CI qualification passed on 2026-10-29. Complete RenderTests
pass under Node with zero failures or skips: wasm-release and wasm-debug
161 cases/4375 assertions, CI's wasm-release-null override 187/4506. The
three cases fewer than native are the native-only HRESULT cases. Both new
cases ran in all three. CI run 40836037123 on b96bad6, which contains this
change, passed all twelve jobs, including RenderTests in every native Debug,
x64-release, wasm and wasm-null job. These remain headless results; no
device, rasterized-output or browser acceptance is claimed. This does not
block the independent Registry prose follow-up or reopen any deferred
owner/product decision.

<a id="sm-68"></a>
### SM-68. Align audio content and test documentation with current behavior

Selected 2026-10-29 after OCA-77's native/source checkpoint. Current TODO
acceptance still needs the stopped browser, device and SDK routes, actual
owner sessions or external events; SM-58 retains its SM-57 prerequisite.
This bounded maintenance item uses the owner's autonomous-work permission
and does not reopen any IDEA/GAP product decision.

The source audit ranked these concrete opportunities:

| Rank | Finding and value | Decision |
|---|---|---|
| 1 | The audio parser says an effect may not name a wave omitted from the array, while its implementation, public definition contract and existing effect-only-wave test deliberately use their first-seen union. Correcting the false restriction protects accepted content. | Select. |
| 2 | Registry presence wording confuses released slots with loaded resources, despite existing release/refill tests. | Keep as an independent follow-up. |
| 3 | Audio teaching prose says the repository cannot contain an XWB or build a content-backed bank, calls one test file the only observable audio coverage and overstates what null recordings prove. The sample ships original PCM/XWB and suite selection has changed. | Combine with rank 1 as one coherent audio documentation repair. |

The related public definition and builtin manifest-loader comments repeat
the false clone/container premise. Source inspection of the actual handler,
loader and all three backend open functions establishes the narrow contract:
the builtin loader parses the definition before opening a bank, including
optional content; only open-time runtime errors are in its optional-content
catch. Missing, unreadable or unplayable containers can use that optional
fallback; a declared-wave mismatch is a logic error that propagates. Manual
callers choose their own order. Null does not read a container and supplies
no missing-container error or physical listening evidence.

**Acceptance**

- Correct the evidenced comments in seven source/header/test files while
  preserving executable tokens, declarations, includes, preprocessor
  directives, test bodies, registration and accepted content. Preserve each
  file's existing line endings. Add no mirrored behavioral test or new API.
- Guard original and candidate bytes before applying. Reverse only the
  complete line-comment replacements to reproduce every original exactly,
  with no line splices. Keep the original five-file preparation frozen;
  account explicitly for the two-file supplement and its intentional public
  header replacement in the combined guards.
- Keep pure definition parsing, container reading, recorded commands and
  state, and actual listening distinct. Retain existing no-mixer/no-clock
  limits and qualify error ordering to the builtin manifest loader.
- Run eight standalone checks and website check/tests/build. Verify the
  corrected public definition contract in generated HTML and source/excerpt
  coupling. Existing implementation and test bodies are unchanged, so no
  old-code failure or new engine-runtime result is expected or claimed.
- Classify `not consumer-visible`: documentation matches existing behavior;
  no source migration or CHANGES behavior entry is required. Preserve all
  current device, browser, wasm, network and owner qualification gates.

**Qualification**

Implemented 2026-10-29 in seven files and ten complete line-comment
replacements. The original five-file preparation and earlier supplement are
preserved; the final two-file supplement is accounted for explicitly.
Original/candidate guards and exact forward/reverse reconstruction pass,
including no line splices, unchanged logging and the original line endings.
The three test files retain their complete test bodies: seven definition,
seven silent-bank and fifteen null cases. Those are source inventories,
not newly executed test totals.

The actual builtin handler/loader and three backend open paths support the
qualified ordering and failure statements. This is source evidence; no
audio device, container playback or listening session was run. The parser's
union, clamping, optional-bank substitution and configuration-specific test
registration are unchanged. No behavior entry or caller migration is needed.

All eight standalone checks report exit zero, including 49 engine include
fixtures. Preserved website logs report zero type diagnostics, 160 passing
tests and a completed 145-page build with 436 files and no release snapshot.
Artifact inspection verifies the corrected public definition contract.
The final process poll returned Unknown process id, so the wrapper exit
code is unavailable; its complete phase-success logs and generated artifact were
reconciled without rerunning checks. This receipt limitation supplies no
new engine-runtime, wasm, device, browser or physical-audio qualification.

A later source audit found an actual glyph-extent overflow in the font
reader. That bounded correctness repair takes priority over the independent
Registry prose follow-up; the owner's deferred product decisions remain out.

<a id="sm-67"></a>
### SM-67. State navigation's existing exact-tie rule

Selected 2026-10-29 after SM-66 from its second-ranked source finding. Both
navigation.h and FocusGroup::add claim ordering does not matter, but the
current walk retains the first candidate when both directional gap and
cross-axis distance tie. Enabled focus candidates retain registration order.
The wrap rule also minimizes cross-axis distance when the furthest gaps tie,
which its full-semantics prose omits. Correcting these confirmed statements
has bounded scope and no new navigation policy. The next audit returns to
OCA-41's existing literal-encoding story; lower-value loader prose remains
separate. Deferred input/product decisions and geometry redesign stay out.

**Acceptance**

- Pin the existing walk with distinct symmetric rectangles in all four
  directions, both ahead and on wrap, and reverse supplied candidates.
  Check the widget overload's null/self filtering preserves first-candidate
  pointer mapping. Check FocusGroup's enabled registration order after clear
  and reverse registration, and disabling/re-enabling a tied candidate.
- First run the new cases with original public headers and unchanged
  implementation. They should pass the existing behavior; no failing old
  implementation result is expected or claimed. Then replace both false
  order-independence statements with the first-candidate exact-tie rule and
  document wrap's existing cross-axis tie-break.
- Keep declarations, implementation, CMake and all existing tests unchanged
  apart from the added cases. Publish both corrected header contracts. This
  changes documentation and coverage only: record `not consumer-visible`
  in the commit message, with no CHANGES behavior entry.
- Run complete native default Debug, Debug null and Release null UiTests,
  eight standalone checks and website verification. Default UI cases use
  stubs; the null suites also exercise recording-renderer/font-texture APIs
  under the null-backend gate, without a window or graphics API device.
  Keep wasm/Node unrun at the standing activation stop and full CI separate.
  These cases establish no rendered presentation, hardware or pad acceptance.

**Closed 2026-10-29.** Both public headers now state that the first candidate
wins when geometric scores tie exactly; FocusGroup explains enabled
registration order and the wrap prose includes the existing cross-axis
tie-break. Four added cases pass against the original headers with 38
assertions, pinning existing behavior rather than claiming an old-code
failure. They cover all four directions, wrap and reversed lists, widget
pointer mapping past null/self entries, clear/reverse registration and
disable/re-enable filtering. Exact reverse reconstruction preserves every
original file byte outside the comment replacements and appended tests;
both implementation files and the six registration/fixture paths are unchanged.

Complete native UiTests pass with zero skips: Debug null and Release null
each 46 cases/218 assertions, default Debug 44/207. Eight standalone checks
and website verification pass: zero type diagnostics, 160 tests, 145 pages,
435 files and no snapshots. Both corrected contracts are present in the
published reference. Null recording/font cases create no window or graphics
API device; new cases use only geometry/stubs. Declarations and behavior are
unchanged. Wasm/Node remains unrun at the existing activation stop, and full
CI remains required before landing; no visual, hardware or pad claim.

<a id="sm-66"></a>
### SM-66. Publish an effect's group after notification membership

Selected 2026-10-29 after SM-65 from its fresh source shortlist:

1. **Effect-group membership:** set_effect_group stores the group before its
   first notification-list insertion can throw. Playback can then multiply
   by a failed assignment that live group updates cannot reach. A small
   ordering fix and prepared null-content failure fixture give a concrete
   public regression: take first.
2. **Navigation exact ties:** equal geometric scores retain the first supplied
   candidate despite the public order-independence claim. Pinning and stating
   the current tie rule is bounded and independent: take separately.
3. **Audio loader teaching prose:** the effect-only wave union and checked-in
   sample content contradict old comments. Correct only verified statements
   in a later bounded audit; do not change accepted content to fit the prose.

The defect is source-derived until reproduced. T2/T6 favor keeping the
observable assignment and its notification membership together. Existing
deferred product decisions, JSON numeric policy and hardware work remain
outside this slice; no new engine abstraction is needed.

**Acceptance**

- Reuse the current native Debug DLL CRT scope without changing its helper,
  optional filter, calibration or existing cases. Preconstruct the null
  device, content bank, stopped voices, handles and group levels before
  arming. Only set_effect_group executes under the hook; no playback,
  recording, separate lookup, assertion or cleanup does. Sweep observed allocation
  points through uninjected success without assuming an ordinal or real OOM.
- With original SoundBank bytes, a failed first assignment must be shown to
  affect later play/setter levels incorrectly. Restore/disarm before those
  observations. Then finish notification insertion before writing the group,
  so a refused assignment keeps its previous group and can be retried.
- Preserve validation, silent-bank behavior and successful reassignment.
  Check retry, duplicate assignment, effect-handle notification order and
  one update each to playing/paused members and the reassigned group.
- Select the null-only case with a PRIVATE AudioTests definition inside its
  existing null-backend block. Add no public macro, production test seam,
  allocator API or test entry. Keep default Debug headless and API-free.
- Publish the narrow failure contract and CHANGES correction, check excerpt
  coupling and review all changed source/test bytes. Run complete native
  Debug null, default Debug and ordinary Release null AudioTests, eight
  standalone checks and the website check/tests/build. New injection is
  native MSVC Debug DLL CRT plus null audio only. Wasm/Node remains unrun at
  the standing activation stop; full CI remains required before landing.
  Recorded null calls establish no endpoint or listening acceptance.

**Closed 2026-10-29.** `set_effect_group` now writes the group only after the
existing sorted notification insertion succeeds. Its validation, silent-bank
path, de-duplication and handle order are unchanged; the header and CHANGES
state preservation of the previous group on a refused first assignment.

With original production bytes, the new null-content regression completes
67 assertions with two actual failures: after refused insertion, play records
0.4 instead of the ungrouped 0.8 and the setter records 0.3 instead of 0.6.
The observed first eligible allocation is evidence, not a fixed test ordinal.
The original 17-assertion and filter 12-assertion calibrations pass. Exact
reverse reconstruction preserves the complete prior test file, including its
helper, filter and four existing cases. The new case arms only the stopped
effect's handle-list insertion and checks retry, no immediate push, duplicate
assignment, playing/paused fan-out and reassignment after restoration.

Complete native AudioTests pass with zero skips: Debug null 43 cases/684
assertions, default Debug 33/544 and Release null 38/309. Eight standalone
checks and website verification pass: zero type diagnostics, 160 tests, 145
pages, 435 files and no release snapshots. The published reference includes
the previous-group guarantee. The null selector is PRIVATE to AudioTests;
no engine macro, test entry or production seam was added. Controlled failure
qualifies native MSVC Debug DLL CRT plus null audio only; default Debug and
Release retain their ordinary headless coverage. Wasm/Node remains unrun at
the standing activation stop and full CI remains required before landing.
No platform audio API device, endpoint or listening result is claimed.

<a id="sm-65"></a>
### SM-65. Keep sound-bank publication and notification registration together

Selected 2026-10-29 after SM-64 from a fresh ranked source audit:

1. **Bank publication:** add_sound_bank publishes the Registry entry before
   bank_order can allocate and throw. A recovered failure can leave a bank
   readable but absent from the every-bank group-volume walk, violating the
   ledger's stated invariant. Reuse the calibrated native failure scope and
   silent banks for a bounded public-state reproduction: take first.
2. **Effect group membership:** set_effect_group assigns the record's group
   before notification-list insertion can throw. Subsequent play and live
   group updates can disagree. Its meaningful regression needs a prepared
   null-audio content/voice fixture, so take separately after the first repair.
3. **Navigation exact ties:** public prose claims declaration order is
   irrelevant, but equal geometric scores keep the first supplied candidate.
   Correcting and pinning that existing rule needs no navigation redesign.

These failures are source-derived until separately qualified. JSON numeric
acceptance, deferred feature decisions, rendering and physical hardware
remain outside this shortlist. T2/T6 favor an honest post-failure registry
and complete notification membership; no allocator or transaction framework
is needed.

**Acceptance**

- Retain the qualified AudioTests-local Debug CRT scope and original
  calibration. Exclude MSVC's allocating debug iterator proxies from the
  bank probe: its noexcept string move terminates on proxy refusal, including
  moves into a fresh Registry. Calibrate the optional allocation-size filter
  separately; its default preserves the earlier group probe. Preconstruct
  silent-bank ownership and short/long names before arming; sweep eligible
  allocation points through uninjected success, restoring/disarming before
  checks and cleanup. Reproduce actual
  late-publication failure on the original implementation, not just early
  Registry refusals; do not provoke memory exhaustion.
- Prepare a new first-add ledger name before Registry publication and remove
  it if Registry::add throws. A failed new name remains absent and retryable;
  old bank handles/pointers and ownership remain valid. Preserve successful
  first-add order, replacement/null slots and group-volume behavior.
- State the narrow failed-new-registration contract and consumer correction.
  Add no iteration/allocator API, production test seam or general framework.
  Check excerpt coupling and review all changed source/test bytes.
- Run default Debug and Debug null headless AudioTests, ordinary Release null
  cases, eight standalone checks and website verification. Retain the initial
  fan-out/order cases and add a null regression for skipped empty slots and
  first-add order after refilling a bank, without duplicate pushes. Keep injection
  limited to native MSVC Debug DLL CRT and wasm/Node unrun at its existing
  activation stop; full CI before landing. No endpoint/listening result.

**Closed 2026-10-29.** `add_sound_bank` finishes the vector growth and full
notification-name copy before Registry publication, then removes only that
new ledger entry if Registry insertion throws. Existing bank ownership,
handles/pointers, replacement/null semantics and first-add order are retained;
the public contract and CHANGES describe the failed-new-name guarantee.

The first unfiltered probe terminated in MSVC's allocating Debug string-move
proxy and is not accepted as a reproduction. Installed-STL source review
established the proxy-size exclusion; the original calibration still passes
17 assertions and the separate filter calibration passes 12. With original
production bytes, the revised short/long-name regression completes 209
assertions with nine actual missing-refusal failures: resolve/get still find
the failed name, including after another distinct registration. The observed
eligible failure points are evidence, not hardcoded allocation ordinals.
The ordinary empty/refill control passes 17 assertions and checks skipped
empty slots, retained handles and exactly one update per live bank in the
original first-add order.

After the fix, complete native AudioTests pass with zero skips: Debug null
42 cases/617 assertions, default Debug 33/544 and Release null 38/309. All
eight standalone checks and website verification pass: zero type diagnostics,
160 tests, 145 pages and 435 generated files, with no release snapshots. The
published header includes the failure guarantee. Test registration, Registry
and SoundBank source remain unchanged. Injection qualifies eligible native
MSVC Debug DLL CRT allocations, excluding debug proxies; Release checks
ordinary behavior. Wasm/Node remains unrun at the existing activation stop,
and full CI remains required before landing. No endpoint or listening claim.

<a id="sm-64"></a>
### SM-64. Keep the published step fraction below one after rounding

Selected 2026-10-29 after SM-63 from the screened core exhibit in SM-62's
audit. The remaining JSON float-range candidate introduces a new numeric
acceptance contract and compatibility questions. This item instead repairs
an existing explicit guarantee with a safe arithmetic reproduction and a
small boundary correction, so T2/T4 favor taking it first.

StepPosition promises a fraction in [0,1), but the ratio narrowed to float
can round to one for a period of 2^25 and a remainder one tick smaller.
Beyond double's exact-integer range, converted tick counts can also coincide.
StepTimer accepts any positive uint64 tick period. Ordinary Application
uses an integer target_fps of at least one, so its periods stay at or below
one second, where the existing narrowing is safe. This is a public helper's
large-period range repair, with no default Application pacing claim.

**Acceptance**

- Add safe scalar-arithmetic regressions for 2^25, periods around 2^53 and
  UINT64_MAX with period-1 remainder, preserving the maximum step count.
  Observe their failure with the original header before applying the fix.
  Do not call Tick, sleep, advance a clock, allocate a huge buffer or create
  a device to reproduce the edge.
- Keep the current ratio for results below one; if narrowing reaches one,
  answer the nearest float below one. Preserve ordinary quarter/half shares,
  tiny positive shares, invalid-input zeros and the step count. Test against
  an independent expected boundary value, not the same library operation.
- Correct false period/exact-integer comments and state the rounded-boundary
  rule. Leave StepTimer acceptance, Application source/FPS validation,
  CoreTests registration and all render paths unchanged.
- Record the consumer-visible correction; check source/excerpt coupling,
  review and run full native Debug null, default Debug and Release null
  CoreTests, eight standalone checks and website verification. Wasm/Node
  stays unrun at the existing activation gate; full CI before landing.

**Closed 2026-10-29, existing range guarantee.** With the original header
unchanged, ordinary/invalid-input controls passed (2 cases, 17 assertions)
and the boundary regression failed at all five periods (1 case, 20 assertions,
10 failures). The helper now preserves its ratio below one and uses the
nearest float below one only at the rounded boundary. The expected value
is pinned independently by an exact float literal. The false one-second and
exact-double assumptions are corrected; timer/Application/registration hashes
remain unchanged. Independent source review found no issues.

Full headless CoreTests pass in native Debug null, default Debug and Release
null: 84 cases and 4,989 assertions in each, with no skipped cases. All eight
standalone checks and the website type check, 160 tests and 145-page build
pass. The published StepPosition reference states both the fraction range
and the rounded-boundary result; CHANGES records the correction without a
caller migration. Wasm/Node remains unrun at the existing activation stop;
full CI is required before landing. No clock advancement, sleep, device,
Application pacing or display measurement was used to qualify this edge.

<a id="sm-63"></a>
### SM-63. Reject a negative authored animation count at the loader boundary

Selected 2026-10-29 after SM-62 from its second ranked source exhibit. The
sheet decoder forwards an authored int frame_count to AnimationStrip, whose
vector reserve converts it to size_t. A negative value loses the authored
source/strip/field context in a container-capacity failure. T6 favors a small
decoder check before that conversion; no render abstraction or general
allocation policy is needed.

**Acceptance**

- Inspect the original path without invoking its enormous-capacity request.
  Apply and compile the reviewed decoder guard before running the new
  negative case or full AssetsTests; no original-source runtime reproduction
  or memory-exhaustion claim is required.
- Reject negative authored counts with std::runtime_error naming source,
  animation_strips index, strip name, frame_count and signed value. Place
  the check before AnimationStrip construction. Cover -1 and INT_MIN after
  a preceding valid strip, without naming that earlier strip as the offender.
- Preserve zero as an empty authored strip and positive frame rectangles,
  timing and looping. Do not change the direct render API, positive-count
  limits, geometry arithmetic or timing policy; test without drawing.
- State the public failure/zero contract and consumer correction. Use the
  existing owned scratch-file fixture and default TextureHandle, with no
  device creation. Check excerpt coupling, review and run full native Debug
  null, default Debug and Release null AssetsTests, eight standalone checks
  and website verification. Keep wasm/Node unrun at its existing activation
  gate and full CI required before landing.

**Closed 2026-10-29, authored-input diagnostic.** The decoder now checks the
signed count before constructing AnimationStrip and reports its source,
indexed strip, name, field and value. Source review covered the original
conversion path without executing that oversized request. Each native build
recorded the guarded decoder compilation before the negative cases ran.
The -1/INT_MIN cases and zero/positive controls pass, preserving all tested
rectangles, timing and looping. Direct render implementation/header hashes
remain unchanged. Independent source review found no issues.

Full headless AssetsTests pass in native Debug null, default Debug and
Release null: 73 cases and 557 assertions in each, with no skipped cases.
All eight standalone checks and the website type check, 160 tests and
145-page build pass. No affected CPP/test excerpts require a page edit;
the published loader reference includes negative-count refusal and zero as
an empty strip. CHANGES records the correction; valid content and caller code
need no migration. Wasm/Node remains unrun at the standing Emscripten
activation stop, and full CI is required before landing. No strip is drawn
and no graphics device is created by these new cases.

<a id="sm-62"></a>
### SM-62. Reject malformed JSON bytes after an otherwise valid root

Selected 2026-10-29 after SM-61 from a fresh ranked internal-source audit:

1. **Raw NUL JSON input:** the shared parser's bounded RapidJSON stream uses
   the same sentinel for an input NUL and EOF. A completed root followed by
   a raw NUL can therefore hide a suffix. The existing edge test pins only
   file/text parity. This conflicts with reading the full input as valid JSON,
   benefits all content readers, and has a small shared repair: select first.
2. **Negative authored animation count:** the sheet loader forwards a negative
   integer into a size_t reserve request, losing source/strip/field context.
   A bounded decoder check can preserve current zero/positive behavior.
3. **JSON float range:** number() narrows finite doubles without a float-range
   check. This needs an explicit selected range contract and compatibility
   review; it is smaller in code than in contract impact.

A large-period StepPosition float-rounding edge was also screened. The
standalone helper can round to one despite its stated fraction contract, but
ordinary Application's integer target_fps keeps periods at or below one
second, where this conversion is safe; do not call it a default pacing fault.
These are source-derived exhibits until individually reproduced or qualified,
with no competitor or deferred-feature claim. T2/T6 favor rejecting damaged
authored input at its source rather than quietly ignoring bytes.

**Acceptance**

- First add an explicit raw-NUL regression through both parse_json and
  read_json_file and observe the valid-root suffix/terminal-NUL acceptance
  against unchanged production source. Distinguish those cases from quoted
  NUL/whitespace inputs that already fail but lack the new diagnostic.
- Reject literal zero bytes anywhere in the shared parser's supplied span,
  naming caller, source and byte offset. Keep the check bounded by the view,
  including a nonterminated subspan with NUL/junk outside it.
- Preserve valid escaped U+0000 strings and member names, trailing JSON
  whitespace and existing BOM behavior. Do not edit the vendor parser or
  bundle numeric-range, animation-count or Unicode-policy changes.
- Update the public contract and consumer change record. Use existing owned
  scratch files for generated test content, no live user data or new fixture
  framework. Run headless native Debug null, default Debug and Release null
  AssetsTests, all eight standalone checks and website verification. Record
  wasm/Node unrun at the existing SDK activation stop; full CI before landing.

**Closed 2026-10-29, shared input validation.** With production source still
unchanged, four valid-input controls passed (4 cases, 15 assertions), while
the explicit refusal case failed (1 case, 48 assertions, 12 failures).
Completed-root NUL variants lacked both text and file refusals; already
invalid quoted/whitespace variants lacked the raw-NUL description. Fixture
labels were corrected to owned strings so logs name each variant; inputs and
assertions stayed unchanged. A bounded raw-byte check in the shared parser
now refuses the first zero at its byte offset. No vendor code or other
numeric/loader policy changed.

Full headless AssetsTests pass in native Debug null, default Debug and
Release null: 70 cases and 522 assertions in each, with no skipped cases.
All eight standalone checks and the website type check, 160 tests and
145-page build pass. Independent source review found no remaining issues;
the published JSON reference carries the raw-NUL and bounded-view contract,
and CHANGES explains the malformed-input correction. Valid JSON and template
code need no migration. Wasm/Node remains unrun at the existing Emscripten
activation access stop, and full CI remains required before landing. The
tests use their own temporary files and establish no device/browser result.

<a id="sm-61"></a>
### SM-61. Hold the include boundary across equivalent path spellings

Selected 2026-10-29 after SM-60 from the third item in SM-59's ranked source
shortlist. The engine checker matches only a narrow literal path shape.
Dot segments and headers nested inside a backend can evade it; a real sibling
spelling such as ../d3d12/backend.h is missed from a d3d11 source. Conversely,
a nested source inside its own backend would be refused because ownership
is compared with the immediate directory rather than the subtree. T4/T5
favor making the existing promised boundary consistent, without changing
which modules depend on which or emulating a compiler.

**Acceptance**

- Add compiler-free fixtures and first demonstrate the current gaps and false
  refusal against the unchanged checker. Include existing passing controls
  for vendor paths and generated same-backend headers.
- Normalize literal, single-line forward-slash operands. Preserve the named
  game-tree rule, including its existing leading ../ forms. For backend .h
  paths, resolve repository-root engine spellings and explicit dot-relative
  forms; compare source ownership by module/backend path segments and allow
  any nested source/header within that same subtree.
- Give normalized engine-root spellings precedence over source-relative
  fallback. For that fallback, require the backend owner directory to exist,
  not the included header: this avoids inventing an owner from a dotted
  vendor path while retaining generated headers in actual backend folders.
- Cover quote/angle forms, whitespace, .h/.cpp sources, game and backend dot
  paths, nested headers, sibling-relative paths, all four platform-bearing
  modules and a synthetic new module. Keep unrelated names, comments,
  vendor includes and generated same-owner headers allowed. Do not invent
  a backend by concatenating arbitrary vendor tokens with the source path.
- Keep original source/include diagnostics. Document literal-lint limits:
  no macro/continuation/block-comment preprocessing, symlink resolution,
  arbitrary compiler include roots or guessing other client folder names.
  Preserve the repository-root include convention.
- Add the fixture command to the existing CI lint step and standalone brief;
  do not change job/matrix identities or branch protection. Run the complete
  fixtures, actual repository check, standalone lints, a targeted build that
  depends on the checker and website verification. No compiler is needed by
  the fixtures and no device/browser/network acceptance is claimed.

**Closed 2026-10-29, source-boundary enforcement.** With the original checker
unchanged, focused fixtures reproduced three missed forbidden includes
(dot-game, nested backend and sibling-relative forms) and the false refusal
of a nested source in its own backend. Vendor, generated-header and legacy
game-parent controls passed. The reviewed fix normalizes operands, compares
whole ownership subtrees, gives engine-root spellings precedence and limits
source-relative backend detection to actual owner directories. Included
headers may remain generated and absent.

All 49 compiler-free fixtures and the actual repository scan pass, including
dotted shared/vendor paths, missing generated headers and synthetic new
modules. All eight standalone checks and a native Debug CoreTests build
through its checker dependency pass; the latter ran the three build checks
without recompiling or rerunning unchanged C++ tests. Website type checking,
160 tests and the 145-page build pass, with the scope/limits present in the
published architecture page. Independent source review found no remaining
issues. The existing lint step now runs the fixtures; all other workflow text,
job identities and matrices are unchanged. Full CI remains required before
landing. These are literal-source checks, with no device, browser or network
qualification.

<a id="sm-60"></a>
### SM-60. Exercise the shared byte reader's public contract directly

Selected 2026-10-29 after SM-59 from the second item in its ranked source
shortlist. DDS, sprite-font and XWB readers use ByteReader, but CoreTests has
no direct cases for its cursor and refusal contract. Its public comment also
still describes two formats and two render-only callers. T2/T6 favor small
in-memory boundary cases that protect all three readers; correcting the
stale counts needs no API or parser abstraction.

**Acceptance**

- Add the test source explicitly to CoreTests. Exercise known little-endian
  unsigned, signed and float bit patterns, mixed reads/skips and non-consuming
  require calls through public results, position and remaining counts.
- Cover each truncated read/skip/require, unchanged cursor after boundary
  refusal and a subsequent valid read; zero-byte operations on empty buffers
  and at EOF; maximum size_t requests after advancing the cursor, without a
  large allocation. Protect the subtraction-based guard's behavior without
  asserting implementation spelling.
- Prove read_bytes returns owned storage; keep the borrowed source alive and
  unchanged throughout reader use. Check source and useful boundary detail
  in an error without pinning the entire sentence. Make no allocation-failure
  guarantee for read_bytes, which advances before constructing its result.
- Replace stale caller counts with the byte cursor's role. Keep production
  declarations and implementation unchanged unless a test demonstrates an
  actual defect, which needs its own reviewed scope and consumer record.
- Review and run native Debug null, default Debug and Release null CoreTests,
  standalone checks and website verification. Record the stopped wasm/Node
  axis explicitly; full CI remains required before landing. These cases need
  no file mutation, browser or graphics/audio device.

**Closed 2026-10-29, direct contract coverage.** Eleven new cases include
six independent truncated-operation subcases, stored integer/float bit
patterns, mixed cursor movement, zero-byte empty/EOF boundaries, oversized
requests, result ownership and diagnostic context. Independent source review
found no issues. CoreTests passes in native Debug null, default Debug and
Release null: 82 cases and 4,955 assertions in each, with no skipped cases.
All seven standalone checks and the website type check, 160 tests and
145-page build pass. The published reference includes the corrected role
comment and new test include site. Header declarations and production
implementation are unchanged. Wasm/Node remains unrun at the existing
Emscripten activation access stop; full CI is required before landing.

<a id="sm-59"></a>
### SM-59. Preserve sound-group names and volume slots on allocation failure

Selected 2026-10-29 after ready source slices were completed and the remaining
acceptance depended on runtime, network, owner or private-client gates. The
ranked internal-source shortlist was:

1. **Sound-group insertion rollback:** add_sound_group inserts a name before
   growing its volume vector. A failed growth leaves a reserved name whose
   index can alias the next successful group. This is a concrete caller-state
   defect, with the settings guide as a client and Registry's rollback as an
   existing pattern. Select it first, subject to qualifying fault injection.
2. **Direct ByteReader contract cases:** three format readers share it, but
   no direct suite pins refusal/cursor/EOF/huge-count behavior; its two-render-
   callers comment is stale. Low risk and the preferred fallback if the first
   item's test instrumentation cannot be qualified.
3. **Normalized engine-include fixtures:** strengthen the existing literal
   include wall against equivalent path spellings and nested backend paths,
   with compiler-free refusal fixtures. Valuable, but broader tooling-policy
   review than the directly observed table invariant.

No competitor claim or deferred feature decision is used. T4/T6 favor a name
table whose failed mutation leaves an honest, reusable state; T1 needs no
production allocator option or transaction framework for this repair.

**Acceptance**

- First qualify a small AudioTests-local native Debug CRT failure scope:
  current thread only, one selected ordinary allocation refused, no assertions
  or allocation inside the hook, previous-hook restoration/conflict checks
  and a control proving refusal. Do not provoke real memory exhaustion.
- Demonstrate the current bug through public AudioResources state, then keep
  the inserted map iterator and erase that new entry if volume insertion
  throws. Preserve existing groups/volumes, successful indexes, defaults,
  clamping and bank behavior. No production test seam or new abstraction.
- After injected failure, the attempted name is absent, an old group's
  handle/volume is intact, another group is distinct, and retry succeeds
  independently. Sweep observed allocation points rather than assuming one
  library's allocation ordinal is portable. Disarm before checks/cleanup.
- State the failure contract and consumer-visible correction with no caller
  migration. Run default/null native headless AudioTests and Release ordinary
  cases, standalone checks and website verification. Record the stopped wasm
  axis and Debug-only injection scope explicitly; claim no device/listening
  qualification. If injection cannot be qualified, retain that precise gate
  and take the second shortlisted item independently.

**Closed 2026-10-29, bounded source repair.** The AudioTests-local failure
scope first passed its one-shot/restoration control (1 case, 17 assertions).
With the production implementation unchanged, the public-state regression
then failed at an observed vector-growth allocation: the attempted name
remained resolvable and its retry was rejected. Keeping the inserted map
iterator and erasing it on failed volume insertion makes both new cases pass
(2 cases, 87 assertions), without changing the successful path or adding a
production allocation seam. Independent source review found no remaining
issues. The public header states the failure guarantee and CHANGES records
the correction with no migration.

Full headless AudioTests pass in native Debug null (39 cases, 379 assertions),
default Debug XAudio2 (31 cases, 323 assertions) and Release null (37 cases,
292 assertions), with no skipped cases. All seven standalone checks and the
website type check, 160 tests and 145-page build pass. Failure injection is
qualified only for the native MSVC Debug DLL CRT; Release runs ordinary
cases. Wasm/Node was not run because the existing Emscripten activation access
stop remains in force. Full CI remains required before landing; these results
make no audio-device, playback or listening claim.

<a id="srl-22"></a>
### SRL-22. Complete the source audit's unit and retained-loan contracts

Filed 2026-10-29 from [SRL-17](../api-teachability.md#failed-criteria-and-disposition).
T4/T10 require a caller to learn units and lifetimes from the public contract;
T1 does not call for a new wrapper or ownership framework to supply missing
words. Scope is the three confirmed documentation facets, with unchanged
implementation and declarations.

**Acceptance**

- Verify shared sprite geometry and backend calls, then state source-rectangle
  units, rotation units/direction and origin/pivot/scaling rules beside
  DrawList::draw_sprite. Keep its established world-space, tint and ordering
  rules consistent; do not infer semantics from a similarly named text API.
- State the retained RenderResources loan in DrawObject and the public
  SpriteSheetObject/TextureObject/TextObject constructor path, so Visual and
  UiTexture inherit an explicit contract. Preserve valid placeholders and the
  Text/UiText rule already present. State ViewportManager's retained
  ResolutionManager loan and its required lifetime.
- Correct AudioResources getter/add wording to describe owned banks,
  same-name replacement and null-add invalidation of raw pointers/references,
  distinct from stable slot handles. Remove the contradicted
  no-release-until-destructor claim; do not change playback or add restrictions
  unsupported by the implementation.
- Independently compare comments with implementations and relevant existing
  fixtures. Prove non-comment C++ tokens unchanged, run affected headless
  checks, all standalone checks and the website check/tests/build. Record
  stopped device/wasm checks explicitly rather than claiming them.

**Closed 2026-10-29.** Seven header contracts now state the sprite's source
units, clockwise radians and mapped/truncated pivot; retained drawable/viewport
service loans; and bank replacement/null-add invalidation distinct from stable
slot handles. The source-ratio formula is explicitly qualified to nonzero
source dimensions, preserving the existing zero-axis guard. Default/null
appearance-only placeholders remain valid. Independent source review found no
remaining issue after that qualification; root also checked all five backend
forwarders and shared camera/quad arithmetic.

All nonblank, non-full-line-comment bytes compare identically after line-ending
normalisation across the seven headers; declarations and implementations are
unchanged. RenderTests and AudioTests build and pass on all five native Debug
backends and Release-null (12 headless CTest entries). Existing tests cover
geometry, defaults and bank replacement; null-add wording is source-verified,
not claimed as a dedicated passing audio case. All seven standalone checks
pass. No graphics/audio API device, pixel run, browser, wasm activation or
listening acceptance was performed; their previous stops remain.
The website's zero-diagnostic check, 160 tests and 144-page/433-file build
pass; 17 contract-text assertions across all seven generated reference pages
confirm that the corrected rules are published.

<a id="srl-19"></a>
### SRL-19. Make LineSweeper's layer boundary a build check

Added 2026-10-28. The sample's [layer rules](../../samples/linesweeper/README.md#three-layers-and-the-middle-one-may-not-see-the-rules-verbs)
and [PlayState](../../samples/linesweeper/states/play_state.h) define the
boundary. This changes enforcement of that existing rule and needs neither
hardware nor a design decision.

**Acceptance**

- A standalone CMake check rejects includes of `engine/` from `rules/` and
  `rules/tick.h` from `presentation/`, in headers and sources, with the file
  and offending include in its error. Define the accepted include spellings
  and cover quoted, angle-bracketed and relative attempts as appropriate to
  the existing include wall; do not imply a complete C++ dependency analyser.
- The current sample passes. Synthetic fixtures demonstrate both prohibited
  directions fail and allowed includes pass, with no graphics or compiler.
- Wire it into builds that actually include LineSweeper and the existing lint
  path, without adding a required CI job or making a minimal consumer build
  depend on sample sources. Check the copied-consumer shape.
- Update the sample README and PlayState's comment to state the enforced
  boundary and its limits. Run the standalone checks and offline tooling tests.

**Closed 2026-10-28.** The standalone checker rejects literal engine includes
from rules and tick includes from presentation, normalising root and relative
paths. Fourteen compiler-free fixtures prove prohibited and allowed directions
and error details. The rules library owns the build dependency, so targeted
sample/tests run it; the existing lint job runs it and its fixtures without
adding a job or test entry. The README names lexical limits.

All standalone checks, Debug-null rules/view builds and both LineSweeper test
entries pass. The copied minimal consumer has no LineSweeper/check target,
builds with preinstalled dependencies and null render/audio, registers exactly
its two tests and passes both. That is consumer-shape and headless evidence,
not the separate Release/device/Sandbox qualification. The website check,
160 tests and 143-page build pass, as do 90 offline Node cases. All 71 permitted
Python tooling cases pass across the main run and the seven installed-path
follow-ups; ten previously stopped PowerShell process cases remain unexecuted.
Local logs and fixture receipts are under `out/loop-2026-10-28-2114/`.

<a id="srl-20"></a>
### SRL-20. Copy a working sprite-strip animation example

Filed 2026-10-28 after the [sprites guide](../../website/src/content/docs/docs/guides/sprites-and-text.mdx)
pointed callers at the private `AnimationStrip::calculate_frame` and no sample
demonstrated the strip path. The public accessor is `frame_rect`; the existing
components gallery is the client, with elapsed time, looping and restart
policy kept in sample code (T1).

**Acceptance**

- A copyable gallery example resolves a named animation strip and draws the
  public `frame_rect` through SpriteSheet. Include redistributable content and
  the loader data needed to reproduce it; add no engine animation manager.
- Headless tests cover frame boundaries, looping, one-shot completion, restart
  and a step crossing several frames. Define the example's treatment of
  invalid time inputs and prove drawing does not advance the animation.
- Replace the private-method instruction with the public accessor and quote
  the compiling example from the guide. Update the components README and any
  other page whose claim that no sample uses a sprite sheet becomes false.
- Build and exercise the gallery natively and in the browser, run its headless
  and page checks plus the website checks, and review its rendered frames.
  Review is separate from the headless timing tests. No renderer change is
  needed; any later expansion of that scope follows the five-backend rule.

**Source/native progress, 2026-10-29:** the copyable AnimationPreview retains a
paired SheetStrip and game-owned bounded time. Negative/nonfinite steps fail
before mutation; zero is accepted; looping, full-duration one-shot completion,
large steps and restart have deterministic tests. Const drawing calls the
public `frame_rect` and SpriteSheet source-rectangle overload. The gallery
owns loop/once values, draws through the existing Scene overlay with point
filtering, and restarts on R/gamepad X without changing the settings rows.
Original MIT four-frame DDS/JSON content has a standard-library generator and
licence/provenance; its output reproduces exactly. Source excerpts replace the
private-method instruction and the no-sample-sheet claim.

Default Debug builds and all 38 ComponentsTests/369 assertions pass.
Debug-null builds and all 42 cases/447 assertions pass, covering pure timing,
delivered-file readers, repeated/two-view recordings, the actual manifest's
selected sprite-sheet entry and a deliberate texture-table reload. A hidden
native-null render/audio fixture additionally exercises the real GalleryState
overlay and R press/hold snapshots with no Application loop or API device.
The two real-file path cases also pass from an unrelated working directory.
These are separate from physical recovery, concurrent execution and rendered
appearance. A separate source review has no remaining findings.
Release-null gallery/tests builds and the same 42 cases/447 assertions also
pass, including finite/NaN boundary behavior under the release settings.
All seven standalone checks, website check, 160 website tests and the 143-page
build pass. The built guide/example excerpts and removal of the stale private
method/no-sample instructions were checked in the generated HTML.

**Closed 2026-10-29 at 1b5ecee.** The x64-release gallery and the Debug
D3D11, D3D12, GL and Vulkan galleries draw both previews point-filtered inside
the panel. Release frames about 130 ms apart show the loop stepping through
radii 2, 4, 6 and 4 while the one-shot holds radius 4. R restarts both previews
and reports it on the status line. In headless Chrome 156 (WebGL2, RTX 5080),
the wasm-release page was driven with real key events and its frames reviewed:
after R both previews show frame 0 together, then the loop wraps while the
one-shot holds its last frame. ComponentsPageTests passes in wasm-release,
wasm-debug and wasm-release-null. ComponentsTests passes 38 cases/369
assertions in each wasm configuration and x64-release, and 42/447 in
x64-debug-null. The website check, 160 tests and the 145-page build pass.
Native fullscreen-exit painting belongs to OCA-51, not this story.

<a id="srl-21"></a>
### SRL-21. Enclose every banner draw in its culling extent

Added 2026-10-28 from [SM-48's source audit](../code-hygiene-sample-comments.md#separate-behaviour-gap-banner-culling-extent).
The background spans x = 500 to 780; the keyboard and touch messages extend
beyond it. Scene culls every object, so a partial view through only protruding
text can omit the banner. This is a bounded correction to the existing
GameObject contract and runs with the maintenance lane; it selects no new
presentation policy. Normal full-board or hardware failure is not claimed.

**Acceptance**

- Cache a conservative text envelope during update, including glyph bearings,
  and union it with the existing panel for bounds. Include the panel's existing
  view-pixel quantization allowance in scale-aware cull bounds. Keep strings,
  layout, tint, draw order and the panel rectangle unchanged.
- Native-null behavioural cases exercise partial views on both text overhangs,
  keyboard/touch cache changes and live/top-out transitions. Bounds enclose
  recorded geometry and normal full-board recordings preserve geometry/order.
- Regenerate `LineSweeperCapture` on `x64-release` and review every changed
  image as AGENTS requires. Keep that qualification explicit if GPU startup
  remains denied; headless recordings do not replace it.

**Source implemented 2026-10-28:** update caches the full text layout/glyph-cell
union, including bearings, and bounds combines it with the existing panel.
Scale-aware culling adds only the panel's existing quantization allowance.
The draw method, text, positions, panel rectangle and ordering are unchanged.
Five new native-null cases pass in Debug-null LineSweeperViewTests: overhang
views at several zooms, recorded-corner containment, negative glyph bearings,
cache refresh and full-view geometry/order. Standalone checks pass.
**Closed 2026-10-29:** `LineSweeperCapture` on `x64-release` (D3D11, NVIDIA
GeForce RTX 5080, hardware) regenerated the four website captures from
`website.txt`. Each matches the committed PNG byte for byte, so no image changed.
The top-out frame was looked at: the banner text draws in full beyond its panel.

<details><summary>Why each is placed here</summary>

| Story | Why |
|---|---|
| OCA-26 | G142, G143. Closed 2026-10-28: [Build for the browser](https://labradorengine.com/docs/guides/browser/#the-page-and-what-it-owes-the-module) is the public canvas/four-callback contract, including exact names, startup versus runtime errors, frame-boundary context notifications and quit before DOM removal. `window.h`, the minimal shell and web.md section 7.3 point there. Semantics checked against the window, sample entry point and renderer; the running-canvas removal consequence is established by code inspection, not a new device observation. |
| OCA-24 | G112. Closed 2026-10-28: Troubleshooting publishes all five browser cases from local reproductions. The dated story's 17/27 test-count comparison is superseded by 19 without Chromium, 32 Debug and 33 Release with it; copied adopter projects have their own rules test. [Verification](../port/2026-10-28-browser-troubleshooting.md) records the actual messages, configure-only count checks and runtime failures. |
| OCA-25 | G132. Closed 2026-10-28: the audio guide, sample README and SoundBank method contracts state dropped one-shots, waiting retained effects and the Escape exception. [Verification](../port/2026-10-28-browser-troubleshooting.md#browser-audio-before-activation) observes the running sample's source starts before and after activation: no stale one-shot replay, loop starts, fresh ping works, Escape does not unlock. This is scheduling evidence; physical listening remains WEB#3. |
| OCA-63 | G16. Closed 2026-10-28: [Build for the browser](https://labradorengine.com/docs/guides/browser/#gather-the-browser-release-and-its-notices) publishes the existing bundler's release command and full notice inputs. A fresh copied current project built in Release, passed its rules test, packaged exactly five files and drew/quit in Chrome. All licence texts, byte counts, hashes and Brotli sizes were verified. The literal command also passed with v0.2.0's packaging inputs and current runtime fixtures; this does not claim a legacy game build. LineSweeper now carries the engine's attribution record and preserved Microsoft timer-code MIT text, and its rebuilt BundlePageTests passed. |
| OCA-31 | G11. Closed 2026-10-28: the public browser guide documents the repository runner against a consumer's built page, the quit protocol and pass/fail diagnostics. A copied minimal page outside the checkout passed in headless Chrome; injecting the documented `console.error` failed with exit 1. |
| OCA-74 | G142, G51. Closed 2026-10-28: the public LineSweeper bundle guide states the default factory, canvas, callbacks, quit/replay lifetime, files, BUILD fields and hosting rules. Its literal host example outside the checkout drew, quit through `onQuit` and replayed on a fresh canvas in headless Chrome without complaints. The bundle example and web.md section 7 point to it. |
| SM-27 | G144. Closed 2026-10-28: `bundle.mjs --verify` checks a copied LineSweeper bundle read-only, refusing dirty/unknown provenance, non-Release builds, missing or unrecorded files and mismatched hashes/sizes. web.md section 7.1 states every rule. Offline fixtures pass, and the existing Debug bundle is rejected for its build type. |
| BDP-15 | G82. Source and offline cases implemented 2026-10-28: separate download, startup and runtime advice; raw diagnostics remain in the console. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). Each class has its own in-browser case: a 404 loader download, truncated wasm at startup, `onError` at runtime, and the two unsupported-browser probes. |
| BDP-16 | G83. Bounded warning and safe document-reload fallback implemented 2026-10-28, with offline recovery-race cases. After ten seconds the page offers Try again, which calls the instance's sample-owned `_linesweeper_quit()` bridge, hears `onQuit` and mounts a fresh canvas and instance. Without a working bridge the offer is Reload page. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). The page case loses a real context, never restores it, and asserts the remount draws frames and quits. A real driver reset is not claimed. [Evidence and boundary](../port/2026-10-28-demo-host.md#bounded-graphics-warning-bdp-16). |
| BDP-17 | G84. Source and offline cases implemented 2026-10-28: click-only legacy wasm-exception and scratch-WebGL2 probes stop unsupported browsers before import; scratch contexts are released. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). No real legacy browser was used. |
| BDP-11 | G35. Source and five native-null state cases implemented 2026-10-28; Debug-null LineSweeperViewTests passes. QUIT is the fourth row: Down three times, then Enter. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). The blur and synthetic hide/return quits need no Escape. A real tab switch remains `BDP-06`'s. |
| BDP-12 | G80. The host names every keyboard/controller action; bindings and in-game hint strings are unchanged. Offline policy checks pass; the desktop bundle-page assertion passes. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). No hint string changed, so no capture moved. |
| BDP-13 | G80. The coarse-pointer host shows device instructions before the gate opens. Offline policy checks pass; the touch and desktop page cases pass. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). Real-phone layout remains `SM-13`'s. |
| BDP-14 | G81. A pressed controller button exposes Play without fetching the module; connection alone keeps the gate. Offline policy checks pass; the fake-pad bundle-page case passes. Closed 2026-10-29: `LineSweeperBundlePageTests` passed in `wasm-release` and `wasm-debug` (headless Chrome 156, ANGLE D3D11, RTX 5080) [with these cases](../port/2026-10-28-demo-host.md#runtime-acceptance-2026-10-29). Physical-pad qualification remains `OCA-48`'s. |
| BDP-21 | G117: a landing shadow every player can see. OCA-08's approved position removes its decision prerequisite. Closed 2026-10-27: each shadow cell is a two-pixel outline in the piece's full-strength colour around a 28% inside; edges measure 3.62:1 (J) to 13.54:1 (I) against the well, and `palette_tests.cpp` in LineSweeperViewTests fails any kind below 3:1. The three moved stills were reviewed and the footage regenerated; the sample README's *The landing shadow is an outline* records the reason and limits. Low-vision player validation is not claimed. |
| BDP-22 | G118: fewer sparks under reduced motion. Follows BDP-23 (Now). The default is already calm: N3b passes the top-out on the strict, pixel-by-pixel reading of WCAG 2.3.1 for every player, so reduced motion goes further for those who ask rather than being what makes the demo safe. Closed 2026-10-27: `main_web.cpp` reads `prefers-reduced-motion` once at start, logs `LineSweeper: motion reduced` or `full`, and makes the field with `Motion::reduced`, which throws `sparks_per_cell`'s count, an eighth of each burst's sparks per cell rounded up, at unchanged heat. LineSweeperViewTests holds the reduced count for a landing, a row and a whole-well top-out; `LineSweeperPageTests` asserts the full line under emulated `no-preference`, because a CI runner's Chrome reported `reduce` without emulation, and `LineSweeperReducedMotionPageTests` the reduced one under `Emulation.setEmulatedMedia`. The default path is unchanged, so no capture moves; LineSweeperCapture was not re-run. Nothing in `engine/` changed. |
| <a id="bdp-25"></a>BDP-25 | Added 2026-10-27 from the owner's palette decision under OCA-08. LineSweeper owns three selectable palette groups, named in full: Protanomaly / Protanopia, Deuteranomaly / Deuteranopia and Tritanomaly / Tritanopia, alongside its existing palette. This is sample-owned presentation work. Acceptance: selection consistently changes all seven piece presentations without changing rules; each palette is checked with the landing-shadow contrast and flash criteria, and every changed capture is reviewed as the sample README requires. Record the chosen colours, review method and limits; simulation is a development aid, while player validation remains separately identified ([XAG 103](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/103)). No particular colour values, persistence, automatic detection or engine palette API is selected by this decision. Closed 2026-10-28: the pause menu's COLOURS row steps through STANDARD and the three groups, and PlayState lends the selection to the board and particle field; it is not in `World` or a recording. `board_view_tests.cpp` (null render) asserts all seven pieces, shadow edges and fills change while positions and everything else stay; LineSweeperCapture printed identical tick, score and lines in every palette. `LineSweeperPalettePageTests` steps the palette from the menu with Left, Right and Enter in Chromium and reads the logged choice. `palette_tests.cpp` holds every edge at 3:1 against the well and the grid line (lowest 3.26, the standard palette's J; among the three new palettes, 3.30, deutan S) and no saturated red. Six flash runs pass with general pixel bound at most 1.5 and red 0. Only the pause still changed, and every palette still was reviewed. The sample README's *Colour-vision palettes* records colours, method and limits. Player validation is not claimed and has no story; nothing is saved or detected. |
| BDP-20 | G86. Closed 2026-10-27: the owner accepted the existing 4,305,947-byte (4.3 MB) video. The [live-check ledger](../port/web-to-be-tested.md) already records controls and preload=none with no video fetched before interaction in emulation. Keep that on-demand behaviour and the existing encode; no replacement or deployment is required by this decision. |
| BDP-18 | G114: repeated plays; measure before fixing. Closed 2026-10-29. The twenty-round measurement in [web-to-be-tested.md](../port/web-to-be-tested.md#repeated-play-bdp-18-measured-2026-10-29) showed one live context and one 17.1 MB module heap kept per finished game, and Chrome's context warning at round 17. The cause was engine-side: a browser `Application` is never destroyed, so its Web Audio listeners kept every instance reachable. The engine now releases a quit game's states and services ([APPLICATION.md §7](../../engine/app/APPLICATION.md)), and the page loses the previous context on Play again. After the change, every round keeps one context and one heap. `LineSweeperBundlePageTests` asserts five rounds. The story placed cleanup in the page (T1). The engine part is needed because only the engine can remove its own listeners. |
| BDP-09 | G34: the host page fits a phone held upright; needed before BDP-10. Closed 2026-10-29. `index.html` has `viewport-fit=cover`, safe-area padding, a 16:9 stage limited by the viewport height in landscape, a portrait stage without the 16:9, and a full-screen button only where the element Fullscreen API exists. `LineSweeperBundlePageTests` asserts a canvas wholly on screen and taller than wide at 390x844 (touch emulated, gate lifted by a key), and a 16:9 canvas within 1 px wholly on screen at 1280x720. Screenshots at both sizes and at 844x390 were looked at. Emulation only: real-phone layout stays `SM-13`'s. |
| SM-04 | G63: a local run procedure for the frame bench. Promoted to Should because SM-07 depends on it. |
| SM-05 | G62: the lock verdict on a non-NVIDIA run. Promoted to Should because SM-07 depends on it (critique). |
| SM-02 | G25: what the bench's fan-out measures; PHILOSOPHY amendment E at :691-693, after SM-03's amendment D (Next). Promoted to Should (critique). |
| SM-07 | G24 (major): the low-tier measurements the performance identity rests on. Follows SM-03's per-claim mapping and SM-01's adapter selection; owner-run on the iGPU. CPU update, recording/submission and cadence p99s complete only their part. The pipeline-latency claims and the low-tier acceptance box remain open until separate evidence with stated endpoints exists. *Amended 2026-11-03:* no Radeon GPU is available (owner facts), so this story and Later's low-tier exit term wait on the owner's SM-01 decision. *Decided 2026-11-03:* the owner re-enables the Radeon at the next reboot; SM-01 then runs and this story follows as written. |
| SM-40 | G125. Closed 2026-10-27: the translation is `engine/input/xinput/xinput_gamepad.h`'s `gamepad_state_from_xinput`, and InputTests under the XInput backend fills DirectXTK's state by hand to assert each of the fourteen button bits alone and together, both sticks' y negation, the analogue triggers, a disconnected pad's neutral state and `DEAD_ZONE_NONE`. |
| SM-08 | G27: a method for browser pacing (R5) and the phone top-out frame (R6). Promoted to Should because SM-13 depends on it. Closed 2026-10-29. [The method](../port/pacing-method.md) names the console rAF procedure, the `?pacing=` engine-frame export, observed judder and both results templates. In headless Chrome 156 on `wasm-release`, `LineSweeperPacingPageTests` logged per-frame intervals and the marked top-out frame (9,600 live, 0 dropped, CPU 1.6 and 1.5 ms) for both fixture modes, and `LineSweeperPageTests` passed. No display or phone result: those are BDP-07's and SM-13's. |
| SM-14 | G71: serve a development page to a phone. The LAN-serving draft is ready for use and correction during SM-13's iPhone session. |
| SM-13 | G34, G05 (merged with BDP-08): a real iPhone run. Split from the Android half (SM-44, deferred) per the owner facts. |
| BDP-10 | Moved from Deferred to Later on 2026-10-27: the owner has no Android access and accepts iPhone-only evidence for lifting the phone gate. The gate stays closed until SM-13 and BDP-09 pass, then its implementation and public support wording are updated together. SM-44 is optional future evidence; this decision verifies no device and makes no Android support claim. |
| BDP-07 | G23: pacing on the displays visitors use; may need a borrowed high-refresh display. *Amended 2026-11-03:* no display needs borrowing. The owner's desktop runs its four QHD screens at 60 Hz, and one at 144 Hz with the other three unplugged (owner facts). Interval collection can be scripted, for example a headed `LineSweeperPacingPageTests`-style run on each display, leaving the owner to judge only visible judder. |
| OCA-46 | G123. Closed 2026-10-29 at 1b5ecee: a two-player JoinState uses source-owned assignments, separate FocusGroup slots and DirectionRepeat clocks, readiness and observed-disconnect handling. The Menus and Local multiplayer guides link the copyable code and state the slot-identity limit. The x64-release D3D11 sample and the wasm-release page in headless Chrome 156 were driven with real key events through joining, separate cursors, leaving, rejoining, READY and the arena, and every frame was looked at. LocalMultiplayerPageTests passes in wasm-release, wasm-debug and wasm-release-null. LocalMultiplayerTests passes 20 cases/84 assertions in wasm-release, wasm-debug and x64-release, 21/831 in wasm-release-null and 25/21258 in x64-debug-null. No physical pad or Gamepad API source has driven the menu. |
| OCA-51 | G128: a settings screen wired to what the engine can set. Follows OCA-53 (Next). Implementation note 2026-10-28: the dated story predates sound groups; use the existing SoundBank group controls where appropriate rather than adding another volume bus. Keep fullscreen re-sync and callback behavior in the sample. |
| OCA-50 | G127: a menu that works with a click or a tap, in game code. An engine hit test over `bounds()` was weighed on 2026-10-24 and declined: the one caller, LineSweeper's pause menu (`tapped_row`), sizes each tap target from the row's centre, the row spacing and a minimum width rather than from its bounds alone, because a finger needs more than the text's extent. The target is policy, so the hit test stays the game's (T1; PHILOSOPHY, UI). |
| OCA-76 | G108: the engine half of OCA-53, split out on 2026-10-24. ColourWars is the recorded caller (`game/directory_consts.cpp` reads `%LOCALAPPDATA%` and falls back beside the executable), Windows-only; it waits for a second caller, or a browser one, before it is built. |
| OCA-41 | G145. Source implemented 2026-10-29 after SM-67: shared MSVC UTF-8 source/execution encoding, copied-template note and guide guidance. The permitted scratch consumer reproduces nine wrong wide units before the flag and six correct units afterward; narrow UTF-8 bytes and inherited-option propagation pass. Six bounded native builds, two headless Core suites, lints and website checks pass. The same scratch source built with emcmake in Debug and Release prints six correct wide units and nine UTF-8 bytes under Node 24.19.0 and exits 0. CI run 40836037123 on b96bad6 passes all 12 jobs. [Scope and qualification](../2026-10-29-literal-encoding.md). No owner-reserved non-ASCII C++ test source is committed. |
| OCA-43 | G147. Closed 2026-10-27: the *Sprites and text* guide's *Which languages the text path can draw* and `engine/render/font.h`'s header state that the walk has no kerning, shaping, bidirectional ordering or placed combining marks, list the scripts in and out of reach, and say why a character beyond the basic plane draws as two stand-ins on Windows and one in the browser. No script beyond ASCII has been drawn. |
| OCA-42 | G146. Closed 2026-10-29: the text guide quotes a compiled JSON-to-owned-wide-Text helper, explains glyph checks, paths and packaging, and Input links it. Complete AssetsTests pass natively (Debug 76/585, Debug null and Release null 77/595) and under Node (wasm-release and wasm-debug 79/637, wasm-release-null 80/647), zero skips. A scratch Get Started consumer with a MakeSpriteFont `may2026` atlas of printable ASCII plus U+00E9 drew `Café` on D3D11 and in Chrome WebGL2, and `can_render` rejected U+03A9 at unit 0. CI run 40836037123 passed all 12 jobs. [Scope and qualification](../2026-10-29-string-table-text.md). No engine string-table facility was added. |
| OCA-77 | G146, G147. Source implemented 2026-10-29 after the OCA-42 recipe: shared glyph placement, an owned measured wrap at U+0020 spaces, headless cases and a handle-based query. [Scope and qualification](../2026-10-29-word-wrap.md). Fifteen new cases pass complete RenderTests on all five native Debug backends and Release null, with zero skips; lints, website checks and both published query contracts pass. On 2026-10-29 all fifteen ran and passed under Node in wasm-release, wasm-debug and CI's wasm-release-null override. CI run 40836037123 passed all twelve jobs at a commit containing the change, so the story is closed. Original weighing: word wrap to a measured width, weighed on 2026-10-24 after a review asked for wrap and alignment helpers. Wrap is cheap - `Font::measure` already lays out line feeds, so a wrap only chooses where to insert them - but where a line may break depends on the script, which OCA-43 settles, and no caller in either client wraps by width yet: the one wrap there is a debug console cutting at a column count on purpose. It follows OCA-43 and lands with or after OCA-42, whose translated strings are the first caller. An alignment helper was declined in the same weighing: centring is one line at each of the half-dozen sites that do it, and `renderer.h` already says to `std::floor` a centred point-sampled position. |
| OCA-40 | G131: what background music costs in the page download. Follows OCA-38 (Next). |
| OCA-18 | G109: debugging in Visual Studio from the presets. Closed 2026-11-03 by the owner on the 2026-10-31 agent runs. |
| OCA-32 | G48: the recording renderer in an adopter's tests. Follows OCA-29 (Next). |
| OCA-66 | G151. Decided 2026-10-27: use per-monitor DPI awareness for the Windows samples/template to avoid Windows scaling their output. The engine's per-monitor window sizing support already exists; add the default declaration and adopter guidance, then record a reviewed 150% scaling run with date and commit. Keep the story open until that implementation and evidence exist; no scaled-display result is implied by the decision. Implemented 2026-10-27: `samples/minimal/dpi_aware.manifest` declares PerMonitorV2 with a PerMonitor fallback, and all six samples and the Get Started project embed it. The release guide's *Scaled displays* section states the choice. The running template was per-monitor v2 on a 100% display; the 150% run remains. |
| PI-10 | G74: an upstream answer for each filed report. Follows PI-09 (Next); the decisions are the owner's. Closed 2026-11-03 by the owner: every filed report is answered. |
| PI-19 | G74, G27: report 14, accepted narrowed and split out of PI-10 on 2026-10-22. Should, because SM-08 depends on it. |
| PI-11 | G14: the engine staging helper, only if PI-10 accepts the packaging request. Follows OCA-60 (Next). *Parked 2026-11-03 by the owner's decision:* no packaging request was filed, so it waits until one is (T1). |
| PI-08 | G54: request status on the tracker. Follows OCA-72 (Now). |
| PI-15 | G78. Closed 2026-10-27: AppTests on every Windows preset launches `StartupInfoChild`, which makes its window as Application does from default ApplicationOptions with no device, once with STARTUPINFO's `SW_HIDE` and once with `SW_SHOWNORMAL`, and asserts with `IsWindowVisible` that the first stays hidden and the second is shown. Not compiled under Emscripten. |
| PI-16 | G79: drive a game past its title screen in a smoke run. Follows OCA-30 (Next). |
| PI-17 | G75. Closed 2026-10-27: README's *Using Labrador in a project* and the *Settings and saves* guide say that `read_json_file` and `parse_json` read JSON, that rapidjson is linked `PRIVATE` and named by no engine header, as `engine/CMakeLists.txt` links it, and that a game writing JSON brings its own writer. |
| PI-18 | G76. Closed 2026-10-27: `cmake/check_engine_includes.cmake` states that its pattern matches only a folder named `game/`, quoted, angle-bracketed or reached through `../`, and that a client folder with another name is not covered. The check stays the one name (T5). |
| <a id="pi-20"></a>PI-20 | Split out of report 12 on 2026-10-22 and argued in its decision record, which stands in for a STORIES.md entry: object-member enumeration and unknown-key refusal in manifest/sprite-sheet loaders (T6). Implemented 2026-10-29 with copied `JsonValue::keys()` names and one assets-private helper at nine fixed schemas; custom kinds/names and game-owned JSON remain unrestricted. CHANGES.md describes the migration. [Implementation and checks](../2026-10-29-strict-asset-keys.md) record 66 cases/444 assertions passing in native Debug, Debug-null and Release-null. On 2026-10-29 the twelve new cases ran and passed under Node in wasm-release, wasm-debug and CI's wasm-release-null override. CI run 40836037123 passed all twelve jobs at a commit containing the change, so the story is closed. |
| <a id="pi-21"></a>PI-21 | Split out of report 25 on 2026-10-27: slot-addressed, two-motor vibration transport and explicit stop, with game-owned timing, effects, preferences and routing. The [decision record](../review/colourwars-reports/vibration.md) stands in for a STORIES.md entry and owns acceptance. Settle portable lifetime/result semantics before publishing an API; validate requests, report unavailable output, cancel on suspend/teardown without stale replay, and test observable native/browser transport. Physical output evidence stays separate. Added to L26 after PI-20; the current Next order is unchanged. Implemented 2026-10-27: `Gamepads::vibrate(slot, Vibration)` sends both motors a request bounded to `max_vibration_seconds` and answers `submitted` or `unavailable`; `stop_vibration` stops it. `engine/input/vibration_output.h` holds the shared lifetime (expiry, a pad leaving, suspension, destruction, no replay) and InputTests holds it against a recording transport, with validation and the empty-slot answers on each backend's own reader. XInput sends `SetVibration`; the browser plays `dual-rumble` and resets it. The physical session, natively and in a browser, remains. *Amended 2026-11-03 by the persona re-review, under the 2026-11-03 decision:* the physical checklist is re-planned in [the decision record](../review/colourwars-reports/vibration.md#acceptance-and-evidence) as automated transport coverage, with the browser transport's missing test named, plus informal owner play with the XInput pad natively and in Chrome. *Browser transport test landed 2026-11-04:* `tests/input/web_vibration_tests.cpp` drives `GamepadReader` against a fake `vibrationActuator` under Node; the informal play is what remains before the box is ticked. |
| SRL-09 | G94: backend rationale out of a game reader's way. Follows SRL-08 (Next). |
| SM-23 | G67: regenerated goldens leave a review trace. |
| SM-24 | G115: a written procedure for moving dependency and toolchain pins. Follows SM-25 (Next). |
| SM-17 | G30: one command per area for every configuration. |
| SM-18 | G31: a record of what CI cannot run, per merged change. |
| SM-15 | G72: watch the null-backend wasm step run after a failed page step. |
| SM-26 | G68: notice when the hosted demo lags the engine. Follows PI-05 (Next). |
| SM-29 | G135: site preview and rollback. Follows SM-31 (Now). |
| SM-30 | G136: the website gate in one place; dashboard settings are owner-only. |
| SM-32 | G137: the site's LineSweeper footage in step with the sample. Closed 2026-10-27: website/README.md states the same-commit regeneration rule, and BDP-21's commit regenerates the stills and MP4 from current master on x64-release. The owner watched the whole clip; the three changed stills were looked at. [Evidence](../website-plan.md#2026-10-26-footage-refresh-evidence). |
| NMS-03 | G103: Platform support links the plans and what would change the answer. Follows OCA-01 (Now). |
| NMS-04 | G104: x64-* presets refuse a non-Windows host; wasm-* stays available and is stated as unverified (critique). |
| SRL-14 | G22. Closed 2026-10-27: the owner clarified substantial progress and an unfinished course, and Get Started now states its status. The course checkout's README, production outline and rehearsal owner describe one roughly two-hour introduction for people who already program, with storyboard, demos, graphics and shooting plans prepared; rehearsal and recording remain. Its scope is memory, tooling, stack, pointers, heap, aggregates, ownership and the build pipeline; the first teaching section explains RAM as numbered bytes and addresses. This amends the dated story's three status choices to include actual work in progress. The source copy gives no course repository link or completion claim; deployment is separate. PHILOSOPHY's introductory engine API teaching target remains; the language introduction does not establish its fulfilment, and there is no withdrawal amendment. |
| SRL-15 | G96: where to go without C++. |
| SRL-17 | G98: an interim teachability audit. |
| SRL-16 | G97: a glossary of the terms minimal uses. |
| SRL-18 | G88: run LineSweeper's rules tests knowing what is needed. |
| SRL-06 | G91: LineSweeper's design notes give reasons without internal records. |
| OCA-78 | No registered gap: the 2026-10-13 record took a C++ developer with Git as the floor. The owner's 2026-10-30 decision lowered it and required a Git-free start; the Get Started pages were made exhaustive for that reader in the commit that added this story. |
| OCA-79 | No registered gap: found by the persona re-review of 2026-11-03. Closed 2026-11-16 by the released starter's [first plain-file push and green CI](https://github.com/matt439/labrador-starter-proof/actions/runs/43874327329); browser-form and sign-in limits remain explicit in the guides. |
| SM-11 | G70. Moved from Won't this time on 2026-11-03 by the owner, graded Should as `WEB#10` is. Both reasons for holding it were overtaken: the BiDi runner exists (`tests/render/web/run_firefox.mjs`, its protocol held by `BrowserProtocolTests`) and has run five sample pages, and the 2026-11-03 decision withdrew BDP-06's manual fallback. Its remaining work is `WEB#10`; placed last in Later because it waits on nothing. |
| SRL-07 | G92. The 2026-10-27 decision kept snake_case for values, with CONVENTIONS' exception for platform-API restatements. The [v0.3.0 migration table](../../CHANGES.md#2026-10-27---spell-constants-in-snake_case) records the public source break. The checked L33 story records the ColourWars migration and dated caller count. |

</details>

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
