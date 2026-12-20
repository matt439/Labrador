# Code hygiene

This is the current owner for source organisation and comment-audit work.
[BACKLOG.md](../product/BACKLOG.md#later) owns the stories and their order;
[TODO.md](../../TODO.md#areas-with-no-open-rows) indexes the open work, and
lists this lane there while it has no open row. The older
[file-length audit](file-length-audit.md) remains its dated record, including
the 2026-10-26 decision to keep StateContext together.

## Rules for the work

Follow [CONVENTIONS](../design/CONVENTIONS.md#files): length prompts inspection;
a split needs a responsibility boundary. A table, a cohesive algorithm or a
state machine may be long and still belong together. Record a keep verdict
when extraction would scatter ownership. Do not introduce runtime dispatch,
public API, allocation or a helper framework merely to shorten a file.

For comments, apply [the three categories](../design/CONVENTIONS.md#comments):
keep caller contracts at declarations; move substantial shared rationale to
an adjacent owner document; remove archaeology and implementation restatement.
Check claims against implementation and cited passages. Citation lint checks
that names resolve, not that the prose is true. There is no comment-reduction
quota. Preserve third-party licences, attribution and vendor-derived text.

Keep behaviour changes and mechanical movement in separate changes. Enumerate
new sources in CMake. Preserve test names, assertions, fixtures and registration;
a split that silently drops a test is a regression. Public header prose is
published verbatim, and source excerpts are read by the website: update the
affected pages in the same change. Historical reviews are not rewritten.

## Current evidence

Measured on 2026-10-28 at `79b28fc`, before the documentation-only roadmap
edits. Counts include comments and blank lines and cover tracked first-party
files; external libraries, generated files and build output are excluded.

| File | Lines | Initial disposition |
|---|---:|---|
| `tests/render/pixel_tests.cpp` | 2,645 | Extract the test harness and group independent contract cases |
| `engine/render/vulkan/device_resources.cpp` | 2,166 | Review the existing device/buffer ownership boundary |
| `engine/render/d3d12/renderer.cpp` | 1,456 | Review pipeline construction separately from the frame state machine |
| `engine/render/vulkan/renderer.cpp` | 1,403 | Review alongside D3D12; no automatic matching split |
| `engine/app/win32/window.cpp` | 1,393 | Extract backend-private input translation |
| `tools/tests/test_cloud_performance.py` | 1,297 | Group tests by the production module they exercise |
| `website/src/lib/reference.ts` | 898 | Separate indexing, prose links and page assembly |
| `engine/audio/webaudio/audio_device.cpp` | 817 | Review the JS transport/C++ ownership boundary |
| `samples/linesweeper/rules/tick.cpp` | 747 | Keep the ordered world transition together |
| `tests/core/state_context_tests.cpp` | 997 | Keep the stack-lifetime cases together, per the existing review |

These counts are an audit snapshot, not a build limit or a recurring task.
Refresh a target's evidence when taking up its story.

## Maintenance lane

These are ready maintenance stories, independent of new feature selection and
of Next's physical acceptance. Work in the backlog's maintenance order: comment
batches, test organisation, Win32 translation, website organisation, then
backend responsibility reviews. A responsibility review can finish with a
justified keep verdict; an extraction not settled by the review becomes a
separate bounded story before implementation.

| Story | Work | Size |
|---|---|---|
| `SM-45` | Public-header contracts and oversized rationale | M |
| `SM-46` | Backend recording and synchronization comments | S |
| `SM-47` | Implementation and build-comment archaeology | S |
| `SM-48` | Sample teaching comments and current architecture | S |
| `SM-49` | Pixel-test harness and contract-case organisation | M |
| `SM-51` | Cloud tooling tests by production responsibility | S |
| `SM-50` | Win32 physical-key and text translation helpers | S |
| `SM-52` | Website reference indexing, linking and rendering | M |
| `SM-53` | Vulkan device/buffer ownership review | M |
| `SM-54` | D3D12/Vulkan renderer construction review | M |
| `SM-55` | Web Audio transport and C++ lifetime review | S |
| `SM-56` | Vulkan exceptional cleanup at publication and recovery | S |
| `SM-57` | D3D12 replacement texture publication | S |
| `SM-58` | D3D12 root-signature/PSO value owner, after SM-57 | M |

## SM-45. Public-header contracts and rationale

Start with `engine/input/keyboard.h`, `engine/input/gamepad.h`,
`engine/core/game_object.h`, `engine/core/state_context.h`, `engine/ui/widget.h`
and `engine/math/scalar.h`. They mix caller rules with substantial design
explanation. Large prose alone is not a defect: retain information the caller
needs to use the declaration correctly.

**Done when:** each header has a reviewed inventory of preconditions, lifetime,
threading, exceptions and observable limits; those contracts remain at the
declaration. Remove chronology and repeated implementation descriptions, and
move only rationale that has outgrown the declaration. Review cited passages
for support, rather than only existence. Review the generated reference pages,
run citation/whitespace checks and website check/tests/build, and confirm the
diff changes no declarations, executable tokens or contract meaning. A false
contract needing a behavioural decision is filed separately with evidence.

**Closed 2026-10-28:** the [six-header contract inventory](public-headers.md)
records preconditions, lifetime, threading, errors, limits and checked citation
support. The comments preserve caller obligations and clarify inaccurate
descriptions of existing behavior; no declaration or executable token changes.
All five standalone CMake checks, website check, 157 website tests and the
143-page website build pass. The six rendered reference pages were inspected
for the retained contracts and declaration/member structure. No new behavior
or platform qualification is claimed.

## SM-46. Backend recording and synchronization comments

Targets: `engine/render/null/recording.h`, `engine/audio/null/recording.h`,
`engine/render/d3d12/device_resources.h` and `engine/render/d3d12/backend.h`.
Keep the backend include boundary, recording limitations and resource-lifetime
rules at their declarations; remove prior-code narratives and method counts.

**Done when:** surviving comments accurately state recording contents and
limits, handle lifetime, submit/readback/present ordering and synchronization.
Remove obsolete method counts and chronology. Keep real ownership constraints
and the distinction between recorded commands and pixels, sound or listening.
Route evidence gaps to existing review ledgers without declaring them fixed.
Confirm a comments-only diff and run citation/whitespace and affected website
checks; no new GPU or listening claim comes from this audit.

**Source audit, 2026-10-28:** the four headers describe the current code without
the include-leak history, partial-conversion narrative, SoundBank method census
or previous synchronization comment's incorrect proof. Reviewed inventory:

| Header | Current implementation evidence and retained constraints |
|---|---|
| `engine/render/null/recording.h` | `null/renderer.cpp` gathers declared views in ascending order and preserves each view's sprite order in `submit()`. `begin_frame()` clears the recording; `end_frame()` leaves it intact. The renderer owns the vector. Corners come through shared sprite geometry, and read-back throws instead of producing pixels. `tests/render/CMakeLists.txt` omits null's pixel suite. |
| `engine/audio/null/recording.h` | `null/audio_device.cpp` records bank/wave identity on every call, including voice calls, plus their applicable parameters. The comments now include those populated fields. Calls append to a device-owned vector; bank names are stored in a vector of vectors, so opening another bank may invalidate a borrowed name-list reference. Voice state changes follow explicit calls without a clock, natural completion or audible output. Bank opening stores names without reading the container. |
| `engine/render/d3d12/device_resources.h` | `device_resources.cpp` records monotonically increasing queue signals against frame indices and waits for those targets before slot reuse. `present()` obtains the next index from the swap chain. The throwing and non-throwing waits share signal/completion operations; absent queue/fence/event resources make the non-throwing form return true without waiting. `renderer.cpp` restores the prior back-buffer state after read-back and transitions to PRESENT at frame end. |
| `engine/render/d3d12/backend.h` | `renderer.cpp` queues finished view lists in view order, signals after execution, waits before allocator reuse, and retains vertex pages until device recreation or destruction. Renderer-owned clear, transitions, read-back and index-upload commands use the frame list. `texture_factory.cpp` uploads on that list, waits before staging-buffer release and reuses an existing texture name's descriptor slot. Heap recreation resets slot allocation. |

The include restriction is checked against
`cmake/check_engine_includes.cmake`: it scans engine sources, while null tests
and benchmarks may deliberately inspect their configured backend. The website
reference excludes backend folders (`website/src/lib/published.ts` and
`reference.ts`); no source excerpt in `website/src/` names these four headers.

**Closed 2026-10-28:** comparison against the parent revision, stripping comments
and whitespace, preserves every executable token in all four headers. All five
standalone CMake checks pass. Website check reports zero errors or warnings,
all 157 website tests pass, and the 143-page build completes with valid internal
links; Vite reports upstream `astro:head-inject` directive warnings. These
backend headers have no generated reference page or direct website excerpt.
This source audit runs no device, browser, audio or performance experiment. Existing runtime
evidence and its limits remain in [the review index](../review/INDEX.md) and
[the D3D12 status](../review/INDEX.md#d3d12-tracking); low-tier pipeline-latency qualification
remains with [the ratchet decision](../performance/2026-09-19-g6f-ratchet.md#5-what-to-change-and-what-not-to).

## SM-47. Implementation and build-comment archaeology

Targets: `engine/scene/scene.cpp`, `engine/math/rectangle_rotated.cpp`,
`engine/input/xinput/xinput_gamepad.h`, `cmake/check_doc_citations.cmake` and
`cmake/compile_shaders.cmake`. Retain current culling and comparison rules,
deadzone policy, citation-checker limits and backend compiler lookup constraints.

**Done when:** comments describe current culling transforms, authoritative
comparison fields, deadzone policy and tool constraints. Preserve the reason
for non-obvious choices and the citation check's name-closure limit. Remove
former-code narratives and fragile census claims; leave diagnostic strings and
vendor text intact. Review a comments-only diff, run the standalone lints and
offline tooling, and check website excerpts that consume touched code.

**Closed 2026-10-28:** the [implementation/build inventory](implementation-comments.md)
records the checked call paths and constraints. Executable tokens and
diagnostic strings are unchanged. All five standalone CMake checks and 64
permitted offline Python cases pass; previously stopped PowerShell worker and
trace fixtures were not invoked. Website check, all 157 website tests and the
143-page build pass. No runtime or hardware evidence is added.

## SM-48. Sample teaching comments

Targets: LineSweeper's `states/pause_state.h`, `states/play_state.h`,
`presentation/board_view.h` and `presentation/top_out_banner.h`, together with
their implementation comments.
Read the sample README first and retain its rules/presentation/state boundary.

**Done when:** prose teaches current suspension, result delivery, layout,
ordering and culling rather than past repository structure. Verify every
named call path against the implementation and keep useful contract details.
Coordinate PlayState's enforcement wording with SRL-19; do not claim its build
check exists before it lands. Review a comments-only diff, check citations and
build the website so its source excerpts stay valid. No captures are required
for comments-only work.

**Closed 2026-10-28:** the [sample teaching inventory](sample-comments.md)
records the reviewed suspension, lifetime, result, layout, ordering and culling
paths. All eight files preserve executable tokens; citation/whitespace checks,
website check, 157 website tests and the 143-page build pass. Excerpt delimiters
are unchanged. A separate conservative-banner-extent defect is filed as
[SRL-21](../product/BACKLOG.md#srl-21); no behavior or pixels changed in this audit.

## SM-49. Pixel-test organisation

The pixel contract covers sprites, text, views, resource lifetime and
readback. Keep its test-only harness separate from the contract groups and
device setup and teardown owned in one place; avoid mutable global fixtures.

**Done when:** compare the before/after inventory of cases, subcases and
assertions; all remain registered under the same test entry and names. Golden
names derive from those names, so keep names and PNG bytes unchanged. Enumerate
every moved source explicitly. Run the applicable rasterising backend tests
and wasm GL, including the no-S3TC run; retain null's deliberate omission of
RenderPixelTests. Use the required render verification matrix and report any
unrun device checks. This is movement, not a golden-regeneration exercise.

**Source organisation, 2026-10-29:** `pixel_test_harness.h/.cpp` owns the
per-case window, resource table, renderer and readback, with the same member
order and fresh content/device setup. Immutable pixel values are shared;
mutable golden naming stays solely in `golden_image.cpp`. The case groups are
frame/device lifecycle (`pixel_tests.cpp`), sprites (`sprite_pixel_tests.cpp`),
text (`text_pixel_tests.cpp`), views/composition (`view_pixel_tests.cpp`) and
resource upload/reload (`resource_pixel_tests.cpp`). The existing
RenderPixelTests target enumerates these sources; platform windows, backend
additions and the null backend's deliberate omission remain separate.

The source audit at `cbb2b23` and after the movement preserves all 50 complete
case blocks byte for byte, 12 subcase calls, 238 assertion sites, three CAPTURE
diagnostics and 26 helper/member executable bodies. Harness declarations,
field order/initializers and the Emscripten branch are unchanged after namespace
qualification. All 73 protected golden/content/platform-fixture files retain
their bytes. Case-source order can change doctest's default listing order and
diagnostic file/line locations; golden identity still uses case/subcase names
and each context's readback ordinal.

All five native Debug RenderTests targets build and their headless CTest entry
passes; all four rasterising RenderPixelTests targets compile. CTest names and
commands remain identical: 20/21/20/20/19 entries for D3D11/D3D12/GL/Vulkan/null.
A separate source review found no ownership or registration defect. All seven
standalone checks pass, as do the website check, 160 tests and 143-page build.
**Runtime qualification, 2026-10-29:** at `1b5ecee` on the RTX 5080,
RenderPixelTests passes on the four rasterising Debug presets: D3D11 52
cases/49,534 assertions, D3D12 58/50,242, GL 53/49,544 and Vulkan 65/49,767.
Each total is the five groups' 50 cases plus that build's platform and backend
sources, which reconciles the case counts with the source inventory. No
RenderPixelTests run before the move was recorded, so the runtime assertion
totals have no pre-move baseline; the moved assertion sites are the source
audit's. On wasm-debug and wasm-release, RenderPixelTests and
RenderPixelTestsWithoutS3tc each pass in Chrome over ANGLE D3D11 with 51
cases/49,536 assertions: the 50 plus GL's texture case. x64-debug-null still
registers 19 entries without RenderPixelTests. No golden was regenerated, and
the tree has no golden change. CI run 40836037123 on `b96bad6`, which contains
the movement, passed all twelve jobs.

## SM-50. Win32 input translation

`engine/app/win32/window.cpp` owns HWND creation, DPI, sizing, capture and
dispatch. Scan-position translation and UTF-16 assembly belong to the private
`keyboard_input.h/.cpp` helper, with assembly state owned by each window.
Keep dispatch, focus/suspension cleanup, modifier ownership and HWND lifetime
together.

**Done when:** the neutral window API and observable input stay unchanged.
Preserve the existing hidden-window AppTests for physical keys, modifiers,
characters and focus loss. Check paired and malformed UTF-16 input with the
existing replacement policy; moving code must not silently change that policy.
Use focused headless cases where the extraction exposes a translation seam,
plus native builds and AppTests. List the new sources and run the include wall.
Physical keyboard-layout acceptance remains separately identified.

**Closed 2026-10-28:** the window retains dispatch, modifier ownership, focus
cleanup and `DefWindowProc` ordering. The key table's executable body is
unchanged after parameter-type normalization; the helper uses full-width
virtual-key/message values.

Malformed UTF-16 keeps its existing policy: a high surrogate waits and a new
high replaces it; a following low combines; another BMP unit discards the
pending high and emits that unit. An unpaired low reaches Keyboard's U+FFFD
replacement. Focus/suspension does not implicitly flush pending assembly.
This extraction adds no new IME or physical-layout support claim.

Nine helper cases and two hidden-window integration cases join the existing
AppTests entry. Debug-null AppTests builds and passes, including the prior
window, modifier, text, focus and application cases. A separate read-only
review found no behavior or registration change. Standalone checks pass;
the helper header is private to the Win32 folder and is not a public API.

## SM-51. Cloud tooling test organisation

`tools/tests/test_cloud_performance_{config,infrastructure,release,analysis,dispatch}.py`
groups cases by the production responsibility each exercises. Shared
`config()` and `write_json()` fixtures live in `cloud_performance_fixtures.py`,
with no discovery side effects or production imports through a test file.

**Done when:** unittest discovery lists the same test methods and expected
skips before and after, the full offline suite passes, and each new module can
run on its own. Preserve temporary-directory isolation, mocked cloud calls,
terminal error assertions and cleanup. Do not launch cloud work or change the
tool's CLI, schedule or infrastructure as part of moving tests.

**Source implemented 2026-10-28:** AST comparison preserves all 41 methods,
complete class/helper bodies and skip decorators: Config 7, Infrastructure 8,
Release 3, Analysis 21 and Dispatch 2. Discovery finds each once. The monolith
is removed; subject modules import only the helpers/globals they need.
Historical review probes and evidence retain their recorded module paths and
are reproduced at their recorded revisions, rather than rewritten as fixes land.

All 71 permitted offline tooling cases pass. Config, Release, Analysis and
Dispatch also pass as separate module invocations. Skip metadata is
unchanged. **Closed 2026-10-29.** With CMake and Ninja on PATH (vcvars),
`python -m unittest discover tools/tests` runs 196 tests with none skipped
and passes, including the PowerShell worker case and all nine trace-process
cases. `python -m unittest tools.tests.test_cloud_performance_infrastructure`
passes its 8 cases on its own. No cloud work or network call was made.

## SM-52. Website reference organisation

`website/src/lib/reference.ts` contains header enumeration/symbol indexing,
explanation and includer indexes, prose linking, declaration layout and page
assembly. Separate those responsibilities behind the current exported facade,
with one clear owner for caches and invalidation. Reuse the existing header
parser and published-header policy; do not create a second parser.

**Done when:** generated routes, anchors, reference prose, source links and
guide return links are unchanged, with an acyclic module dependency graph.
Compare generated output from the same engine source revision; account for
revision stamps rather than rewriting fixtures to conceal differences. Run
the website type check, tests and build. Preserve `forgetIndexes` behavior and
validate fresh and reused caches through the existing reference tests.

**Closed 2026-10-28.** The exported facade now composes a sole index/reset
owner, a cache-free prose formatter and a page/layout assembler. Shared types
and a lazy layout callback keep imports acyclic and page bodies deferred.
The dated parity record (`2026-10-28-reference-organisation.md`, *archived at tag `archive/evidence-2026`*) preserves the
frozen source revision, unchanged output and proof-scaffold cleanup: all 93
reference pages, 10 module pages and 431 built files match exactly. The website
check, 160 tests and final 143-page build pass. Three cache regression tests
cover cold/warm/reset output, call order, borrowed maps and inventory changes.

## SM-53. Vulkan device/buffer ownership review

Review `engine/render/vulkan/device_resources.{h,cpp}`. The existing
`VulkanDevice`/`VulkanBuffer` responsibilities include shared device lifetime,
memory selection and buffer allocation/cleanup; renderer and upload code use
them as well. Assess extracting that existing owner without dividing the
commands/execute/abandon/present timeline and layout state machine.

**Done when:** record owners, callers, destruction order, failure cleanup and
the dependency graph at a proposed cut. Give a justified keep or split verdict.
For a split, scope its source changes, update the documented backend file
shape where necessary, and create its implementation story. That story must
preserve allocation/lifetime behavior and require the five-backend checks,
Vulkan upload/pending-submission tests and the review's `validate_sync` run.
The review itself makes no device-validation claim.

**Closed 2026-10-28.** The dated source review `review/vulkan/2026-10-28-device-ownership.md` *(archived at tag `archive/reviews-2026`)*
records the device/buffer ownership graph, destruction and recovery order,
partial-allocation cleanup and caller-held waits. Keep the existing file
placement: moving buffer helpers would not simplify the coordinated frame and
generation lifetime. Two independently confirmed exception paths need SM-56:
texture-wrapper allocation outside raw-handle cleanup and read-back cleanup
using a replacement device if recovery throws. No runtime check was run.

## SM-54. Renderer construction review

Review `engine/render/d3d12/renderer.cpp` and
`engine/render/vulkan/renderer.cpp`, especially pipeline/static-resource
construction versus frame recording. D3D12's resource creation combines root
signature/PSO construction, descriptors/samplers and static-index upload.
Choose any extraction by coherent resource ownership, not matching file sizes.

**Done when:** record a per-backend keep or split verdict, including allocation
and destruction dependencies. Keep DrawList/Renderer frame recording,
abandonment, submission and resource lifetime coordinated. Do not scatter a
class's member bodies into arbitrary files or expand the public seam. A chosen
implementation gets its own story and render-matrix, pixel, allocation,
device-loss and synchronization checks. Preserve vendor-derived bodies.

**Closed 2026-10-28.** The construction review `review/2026-10-28-renderer-construction.md` *(archived at tag `archive/reviews-2026`)*
selects a narrow D3D12 root-signature/PSO value owner (SM-58), with descriptors,
index upload, waits, frames and loss callbacks retained by the renderer. Vulkan
keeps its existing cohort. The separate confirmed vertex-shader cleanup gap is
in SM-56; the D3D12 replacement-descriptor publication gap is SM-57. Ownership,
partial-construction behavior and reset ordering are recorded separately from
each implementation's device qualification. The source review ran no device.

## SM-55. Web Audio transport review

`engine/audio/webaudio/audio_device.cpp` installs/bridges
`Module.labradorAudio` and also owns C++ bank lookup, handles and reported
voice state. Review whether a backend-private transport boundary simplifies
ownership without duplicating state between JavaScript and C++.

**Done when:** record callbacks, gesture-unlock flow, node/voice lifetime,
suspension and failure handling with a keep or split verdict. Scope any
extraction as a separate story, including the wasm source list. Its acceptance
must include browser audio lifecycle/unlock and observable transport behavior:
Node AudioTests create no AudioContext and cannot prove the moved graph works.
Native/null and Node state/handle checks still apply. Listening remains WEB#3;
this review neither closes it nor adds a new playback feature.

**Closed 2026-10-28.** The transport review `review/2026-10-28-webaudio-transport.md` *(archived at tag `archive/reviews-2026`)*
records context, bank, node, gesture-listener, playhead and callback ownership;
the C++ handle/state and JS index protocol; suspension, close and failure
boundaries. Keep the current file: the named bridge already separates the
transport, and another translation unit adds declarations without simplifying
lifetime. No extraction or new feature is selected. Browser graph, unlock,
teardown and WEB#3 listening acceptance remain separate and unexecuted here.

## SM-56. Vulkan exceptional cleanup

The source-confirmed gaps in the device review `review/vulkan/2026-10-28-device-ownership.md`
and construction review `review/2026-10-28-renderer-construction.md` *(both archived at tag `archive/reviews-2026`)* justify
three bounded fixes, separate from any file move:

- Keep raw texture image/memory/view cleanup active through successful
  `VulkanTexture` wrapper allocation, then transfer ownership exactly once.
  Registry publication already receives unique ownership; do not double-free
  on its insertion errors.
- Retain the read-back buffer's original shared device generation. Cleanup
  must use that device on success, normal recovered loss and a recovery
  exception after a replacement device exists. Never read lost-frame pixels,
  and preserve the original exception.
- If pixel-shader creation throws after vertex-shader creation succeeds,
  release the vertex module through its creating device and rethrow. Keep
  the existing pipeline API-result cleanup ordering.

**Done when:** each failure path has focused deterministic coverage of its
ownership/cleanup ordering, ordinary texture reload/read-back behavior remains
covered, and all five native render backends build and pass their applicable
checks. Repeat Vulkan upload/pending-submission regressions and shell-visible
`validate_sync` using the review's layer settings. Add a consumer-visible
behavior entry. Source implementation may land with qualification explicitly
open if a required operation remains stopped; that does not tick this story.
Do not add a general owner framework, alter the renderer seam or retry stopped
device operations as part of this scope.

**Source progress 2026-10-28.** Texture wrapper allocation is now the final
operation inside the raw-handle cleanup block; registry publication receives
its completed unique owner outside that catch. Read-back retains the original
`shared_ptr<VulkanDevice>` and uses its device for every local-buffer release,
without reading a lost frame. Pixel-shader creation now has a narrow catch
that releases the successful vertex module and rethrows.

**Closed 2026-10-29.** `tests/render/vulkan/cleanup_failure_tests.cpp` adds
two Vulkan `RenderPixelTests` cases. Executable-local loader forwards record
the handles each path creates and every destruction with its device.

- "Vulkan texture wrapper allocation failure destroys its image, memory and
  view once" locates the `VulkanTexture` allocation in an identical new-name
  load through the Debug CRT hook in `tests/allocation_scope.h`, then
  refuses exactly that attempt. The load throws `std::bad_alloc`; the image,
  its bound memory and its view are each destroyed once through their creating
  device before the exception leaves, nothing is published, and fixture
  teardown releases none of them again. The case is Debug/DLL-CRT only.
- "Vulkan read-back releases its buffer through the original device after
  reported loss" makes the read-back submit answer `VK_ERROR_DEVICE_LOST`
  through `tests/render/vulkan/submit_loss.h`, which the executable's single
  `vkQueueSubmit` forward in `pending_submission_tests.cpp` consults. In one
  subcase recovery succeeds: the lost-frame error is thrown, the caller's
  bytes are untouched and the next frame reads back. In the other, the
  replacement device's timeline semaphore is refused: the recovery's own
  `The frame timeline could not be created (VK_ERROR_OUT_OF_DEVICE_MEMORY).`
  reaches the caller. In both, the read-back buffer and memory are released
  once through the original device, before that device is destroyed. The loss
  is reported, not a genuine device removal.

Reintroducing wrapper allocation after the cleanup block, or read-back cleanup
through the current device, fails these cases. The existing shader-failure
case now runs and passes.

At `b96bad6` with SM-57's and these regressions, on the RTX 5080 (NVIDIA
616.92) with Vulkan SDK 1.4.357.0, all five native Debug presets built and
`ctest --preset <preset> --output-on-failure` passed: `x64-debug` 20/20,
`x64-debug-d3d12` 21/21, `x64-debug-gl` 20/20, `x64-debug-vulkan` 20/20 and
`x64-debug-null` 19/19. Vulkan `RenderPixelTests` ran 65 cases and 49,753
assertions, including the upload, submit-failure, submit-allocation and three
pending-submission regressions. It was then run alone with the review's
section 2 `vk_layer_settings.txt` (`validate_sync` and best practices, output
to stdout) through `VK_LAYER_SETTINGS_PATH`, with
`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` and a loader trace confirming
layer insertion. All 65 cases passed with **zero validation errors and zero
SYNC-HAZARD reports**. The only output was 829 best-practices performance
warnings about small dedicated buffer/image allocations, the known
no-suballocator cost. All standalone lint and fixture checks pass. Logs are
`out/ctest-<preset>.log` and `out/sm56-validate-sync/` in the working tree.

## SM-57. D3D12 replacement texture publication

The construction review `review/2026-10-28-renderer-construction.md#separate-confirmed-issue-d3d12-replacement-descriptor-publication` *(archived at tag `archive/reviews-2026`)*
shows that reloading a name overwrites its shader-visible slot before the
replacement wrapper is allocated. Allocation failure retains the old registry
object but leaves its descriptor naming the new resource that unwinds.

**Done when:** complete throwing preparation/publication before overwriting the
existing descriptor; a failed replacement retains the old object and descriptor.
Preserve the existing wait before shader-visible writes and descriptor-slot
reuse/limit behavior. A deterministic allocation/publication-failure regression
and same-name reload cases pin that ordering. Run the native render matrix,
D3D12 pixel/resource and applicable device-loss/descriptor-lifetime checks, and
add a behavior entry. Keep stopped device checks open rather than implying
source inspection or a null backend exercised a D3D12 descriptor. This is not
a general new-name allocator rollback guarantee or the SM-58 extraction.

**Source progress 2026-10-28.** The loader obtains the existing/new slot and
CPU descriptor address, completes wrapper allocation and registry publication,
then performs the descriptor write. The local resource `ComPtr` remains alive
through that write. A replacement allocation failure cannot overwrite its old
descriptor; existing-name registry replacement is the non-allocating unique
owner assignment. The upload wait, reused slot and new-name allocation policy
are unchanged.

**Closed 2026-10-29.** `tests/render/d3d12/texture_replacement_tests.cpp`
adds "D3D12 failed same-name replacement wrapper keeps the old texture and
descriptor" to D3D12 `RenderPixelTests`. It locates the `D3D12Texture`
allocation in an identical successful same-name reload through the Debug CRT
hook in `tests/allocation_scope.h` (one attempt of that size), then
refuses exactly that attempt in a differently coloured reload. The load throws
`std::bad_alloc`; the registry still holds the same object, resource and slot,
and a full-target draw reads the old texels through the shader-visible
descriptor. A following successful reload reuses the slot and draws the new
texels. Reintroducing the descriptor write before wrapper allocation makes the
case crash in its post-failure draw. The refusal hook exists only in Debug
builds against the DLL CRT; Release compiles the case out.

At `b96bad6` with this and SM-56's regressions, on the RTX 5080 (NVIDIA
616.92), all five native Debug presets built and `ctest --preset <preset>
--output-on-failure` passed: `x64-debug` 20/20, `x64-debug-d3d12` 21/21, `x64-debug-gl` 20/20,
`x64-debug-vulkan` 20/20 and `x64-debug-null` 19/19. D3D12 `RenderPixelTests`
ran 58 cases and 50,242 assertions, including the 300-load slot-reuse contract,
format/BC uploads, presentation diagnostics and pending-slot regressions;
`D3D12SynchronizationTests` ran 3 cases. No existing case induces genuine
D3D12 device removal, so none was run; this story's descriptor-lifetime checks
are the slot-reuse contract and the new case. All standalone lint and fixture
checks pass. Logs are `out/ctest-<preset>.log` in the working tree.

## SM-58. D3D12 sprite-pipeline value owner

After SM-57, implement the reviewed cut `review/2026-10-28-renderer-construction.md#bounded-implementation-story-to-file` *(archived at tag `archive/reviews-2026`)*:
one backend-private `SpritePipeline` value owns the root signature and PSO,
with borrowed device/target-format inputs. Move their description and shader
array includes together. Preserve direct member `ComPtr` assignments, partial
construction and diagnostics; reset PSO before root at the existing place in
the renderer's loss callback. No heap allocation or public interface is added.

**Done when:** frame/view lists, heaps/slots, index upload, waits and callbacks
remain with their coordinating owners; source enumeration and architecture/seam
file-shape prose match the cut; descriptor/shader/diagnostic and release-order
comparison demonstrates mechanical movement. Preserve test names and golden
bytes, and run five-backend builds/checks, D3D12 pixel/resource, warmed
submission-allocation and applicable resize/loss/pending-slot regressions. Keep
vendor-derived helpers untouched. Device qualification is separate from source
movement; actual stopped actions remain stopped.

**Closed 2026-10-29.** `engine/render/d3d12/sprite_pipeline.h/.cpp` hold
`SpritePipeline`, embedded by value in `Renderer::Impl` where the two `ComPtr`
members were, root signature declared first. `create(device, target_format)`
is called at the old position in `create_device_dependent_resources()` with
`back_buffer_format()`; `reset()` releases PSO then root at the old place in
`on_device_lost()`. The 166-line description body moved with the shader-array
includes and their comment; against `f7dd4de` it differs in exactly four lines:
the two member names in their `ReleaseAndGetAddressOf` calls, the PSO's
`pRootSignature`, and `RTVFormats[0]` reading the borrowed format. The
serialisation diagnostic, descriptors, blend, rasteriser and input layout are
byte-identical. View recording, the frame list, heaps/slots, samplers, index
upload, waits and loss/restore orchestration stay in `renderer.cpp`.
`sprite.hlsl`'s binding note still holds: the root-constant and table calls
remain in `renderer.cpp`.

At that base plus this change, on the RTX 5080 (NVIDIA 616.92), all five
native Debug presets built and `ctest --preset <preset> --output-on-failure`
passed: `x64-debug` 20/20, `x64-debug-d3d12` 21/21, `x64-debug-gl` 20/20,
`x64-debug-vulkan` 20/20 and `x64-debug-null` 19/19. D3D12 `RenderPixelTests`
ran 58 cases and 50,242 assertions, the same inventory as SM-57's run,
including warmed-submit allocation, mid-frame and pre-view resize, presented
frames across resize and slot reuse; `D3D12SynchronizationTests` ran 3 cases.
No golden changed. The optional `D3D12DestructionProbe` again recorded 81
complete INFO records, none warning or worse, and one device destruction during
retained-texture release; `D3D12PresentedSlotsProbe` again verified two
queued, unretired presented slots at the reuse wait. No case induces genuine
device removal, so none was run. All standalone lint and fixture checks pass.
Logs are `out/ctest-<preset>.log` and `out/sm58-probes.log` in the working tree.

## File-length re-audit, 2026-11-05

Measured at `6ee9c70` against the 2026-10-28 table above. Every tracked
first-party source, test, tool, workflow and live owner document of about 450
lines or more was read whole, unless a dated verdict still covers it and it has
not grown since: the D3D12 and Vulkan renderers (SM-54), Win32's `window.cpp`
(SM-50), `tick.cpp`, `state_context_tests.cpp` and Web Audio's
`audio_device.cpp` (SM-55). One reader per file mapped its responsibilities
and gave a keep or split verdict under the rules above. Every file came back
keep. Because those readers were told to prefer keep, the six least certain
files were argued again by an advocate for the strongest split, and three
independent judges ruled on each argument. A split went ahead only when at
least two judges agreed it beat keeping the file.

| File | Lines | Verdict |
|---|---:|---|
| `tests/app/window_tests.cpp` | 1,198 | Split, 3/3: three cases that create no window moved to `pointer_input_tests.cpp` and `system_command_tests.cpp`, beside SM-50's `keyboard_input_tests.cpp` |
| `tests/render/null_tests.cpp` | 1,156 | Split, 2/3: the eight resource load-path and reload cases moved to `null_resource_tests.cpp`; the shared `Harness` moved to `null_test_harness.h` |
| `docs/port/web.md` | 1,908 | Split, 2/3: its landing record moved to [web-as-built.md](../port/web-as-built.md); the plan, decisions, contract and status stay |
| `tools/cloud_performance/analysis.py` | 904 | Keep, 1/3: if a third capture source arrives, the pure verdict and statistics core is the cut |
| `.github/workflows/ci.yml` | 1,044 | Keep: the jobs are its responsibilities, and their names are required checks |
| `engine/render/d3d11/renderer.cpp` | 1,104 | Keep, 0/3: its readability cost is comment volume, which a comment pass would address |
| `website/acceptance/suite.mjs` | 1,613 | Keep: one numbered check table over one context; the index proxy is the first cut if serving grows |
| `engine/render/vulkan/device_resources.cpp` | 2,226 | Keep: SM-53's verdict holds after +60 lines |

The other twenty readings were also keep and are not tabulated:
`engine/app/web/window.cpp`, `engine/render/gl/renderer.cpp`,
`engine/app/application.cpp`/`.h`, `engine/collision/narrow_phase.cpp`,
D3D11's and D3D12's `device_resources.cpp`, `samples/components/gallery/gallery_state.cpp`,
`tools/flash_check/flash_check.mjs`, `tests/web/run_page.mjs`,
`tools/tests/cloud_performance/test_cloud_performance_analysis.py`,
`samples/linesweeper/README.md`, and the test files for LineSweeper's view,
shape intersection, Ericson math, narrow phase, JSON, fonts, sprite pixels
and audio-resource failure. Each split is mechanical movement in its own
commit. Case names, assertions and registration are unchanged, and no ctest
entry changed.

On the branch carrying the three moves, the standalone lints passed, and so
did `ctest` on `x64-debug-null` (19/19), `x64-debug` (20/20) and CI's
`wasm-release-null` override (29/29). The last of these compiled both null
sources with clang. AppTests listed the same cases and ran the same
assertions as before on both native presets: 74 cases and 952 assertions on
`x64-debug`, 82 and 1,294 on `x64-debug-null`. For RenderTests the evidence
is a source inventory: 31 cases, 3 subcases and 148 assertion sites before
and after, with every case block byte-identical. Null RenderTests passes
201 cases. The website check, its tests and the 174-page build pass.

Found while reading and left for their own changes:
`tests/math/shape_intersect_tests.cpp` builds two inputs it never asserts on
(the "just not touching" triangle in `test_rectangle_triangle_intersect` and
the "just outside the corner" point in `test_point_rectangle_rotated_intersect`);
the null test preamble's ctest census is stale; web.md §9's status paragraph
still says M3 owes Safari although the record has Safari 27.0.1 on 2026-11-03;
and `your-version.mdx` quotes `application.h` lines that have since moved.

## Hygiene review, 2026-11-05

The review at `5cbc6b3` (`review/2026-11-05-hygiene/README.md`, *archived at tag `archive/reviews-2026`*) read every
tracked first-party file for dead code, duplication, lost errors, ownership,
comment truth, conventions and weak tests, outside file length. Its 625
findings, each checked by an independent skeptic, form 21 candidate themes,
H1 to H21, recommended in that order: behaviour and test-strength fixes first,
the unused-API trim next, mechanical deduplication and renames after, and the
comment batches last. The rules above apply to each. Its
`review/2026-11-05-hygiene/STATUS.md` *(archived at tag `archive/reviews-2026`)* is the ledger; a theme the
owner places in BACKLOG.md becomes an SM story owned here. The owner took
every theme on 2026-11-05: H1 and H2 closed as SM-73 and SM-74, H18 by
deleting the orphaned exploration, and the other eighteen as SM-75. Five
findings were not taken, each with its reason in the ledger: three would break
ColourWars' source for a naming fix, one would add public API, and one was a
disclosure the Vulkan review requires.

## Mechanical splits, 2026-12-19 (`H07`)

Subsequent growth reopened several prior keep verdicts from 2026-10-28 and
2026-11-05. The dated tables above remain unchanged as historical snapshots;
this commit records the mechanical responsibility cuts that replaced them:

- `engine/render/vulkan/renderer.cpp`: extracted `VulkanPipelines`
  (`engine/render/vulkan/pipelines.{h,cpp}`) and moved `submit()`'s nested
  lambdas into `Renderer::Impl` helpers (`C067`).
- `engine/render/d3d11/renderer.cpp`: extracted `D3D11SpritePipeline`
  (`sprite_pipeline.{h,cpp}`), `D3D11PostStage` (`post_stage.{h,cpp}`), and
  `draw_list.cpp` (`C174`).
- `engine/render/gl/renderer.cpp`: extracted shader/program/post-stage ownership
  into `post_stage.{h,cpp}` and reused `Renderer::Impl::cleared_targets` in
  `submit()` (`C183`).
- `engine/app/win32/window.cpp`: extracted `window_geometry.{h,cpp}` and
  `Win32WindowCursor` (`window_cursor.{h,cpp}`) (`C127`).
- `engine/app/web/window.cpp`: extracted `WebCanvasCursor`,
  `WebFullscreenController`, and `WebCanvasMetrics` with uniform `owner` guards
  across every `Module.*` listener/observer bridge (`C123`).
- `engine/audio/webaudio/audio_device.cpp`: moved the JS runtime into
  `engine/audio/webaudio/audio_library.js` linked via `--js-library` and loaded
  directly by `tests/audio/webaudio/resume_lifecycle.test.mjs` (`C151`).
- `engine/assets/json.cpp`: split streaming writer output into
  `engine/assets/json_writer.cpp` (`C309`).
- `samples/components/gallery_state.{h,cpp}`: extracted `GalleryNameEditor`
  (`gallery_text.{h,cpp}`) and `GalleryBindingController`
  (`gallery_binding.{h,cpp}`), caching the font handle once in `init()`,
  dropping the redundant `update_cursor()` call, and returning early on quit
  (`C223`).
- `tests/`: split `tests/app/window_tests.cpp` into lifecycle, input, cursor,
  and display files with shared RAII `CursorRestore` and
  `MessageExtraInfoRestore` guards in `win32_window_test_harness.h`; split
  POST/Phase 4 cases out of `tests/render/null_tests.cpp` into
  `null_post_and_primitives_tests.cpp`; split `tests/web/run_firefox.mjs`
  into `firefox_process.mjs` and `firefox_drivers.mjs` and split
  `firefox_protocol.test.mjs` with `firefox_process.test.mjs`, hoisting all
  ES imports to file tops (`C233`).
- `website/acceptance/suite.mjs`: extracted `proxy.mjs` and `context.mjs`
  (`C278`).
- `tools/`: split `tools/cloud_performance/analysis.py` into `statistics.py`,
  `evidence.py`, and `local.py`, and shared `tools/lib/deterministic_zip.py` and
  `tools/lib/strict_json.py` across callers (`C378`).

## Repository & long-file tidy-up, 2026-12-20

Six bounded commits on `tidy/repo-and-long-files` (P1, P2, P3, P6, P4, P5),
with raw 2026-11-17 evidence bundles and closed `v0.1.0`–`v0.5.0` backlog
history preserved under the annotated tag `archive/evidence-2026`:

- **P1 (`docs/`):** deleted 9 dated root memos, retired `d3d12` docs,
  `docs/repo-split.md`, and 2026-11-17 raw evidence bundles; grouped remaining
  root docs into `docs/{verification,hygiene,website,ops,features}/` (leaving
  `docs/effects.md` at root for its 26 C++ `#N` citations); compacted
  `docs/product/BACKLOG.md` (5,697 → 383 lines) and
  `docs/port/web-to-be-tested.md` (1,118 → 241 lines).
- **P2 (`tests/` and CMake):** moved Win32 app tests into `tests/app/win32/`,
  null render tests into `tests/render/null/`, and 27 shared browser
  runner/protocol/bundle `.mjs` files into `tests/web/`; extracted Emscripten
  page-test registration from root `CMakeLists.txt` into
  `cmake/web_page_tests.cmake`.
- **P3 (`samples/components/` and `tools/`):** organised
  `samples/components/` into `gallery/` and `tests/` (keeping the 11 copyable
  component pairs at root); grouped `tools/` into
  `{lib,checks,ci,release,verify,dev}/` and mirrored `tools/tests/` into
  subpackages.
- **P6 (tests, tools, and acceptance suite):** split
  `tools/tests/cloud_performance/test_cloud_performance_analysis.py`,
  `tests/assets/json_tests.cpp`, `tests/render/pixel_tests.cpp`,
  `tests/audio/null/null_tests.cpp`, `tests/audio/webaudio/webaudio_tests.cpp`,
  `tools/flash_check/flash_check.mjs` (`png_reader.mjs`),
  `tests/web/run_page.mjs` (`chromium_process.mjs`, `chromium_driver.mjs`),
  `tests/web/run_safari.mjs` (`safari_protocol.mjs`), and
  `website/acceptance/suite.mjs` (`checks-{shared,pages,layout,search}.mjs`).
- **P4 (render backends):** extracted `engine/render/vulkan/vulkan_device.{h,cpp}`,
  `device_setup.{h,cpp}`, `draw_list.cpp`, and `post_stage.cpp`; decomposed
  `DeviceResources::create_swapchain()` and `present()` into private helpers;
  extracted `engine/render/gl/draw_list.cpp`. Verified on all four native
  backends, `wasm-debug`, both Vulkan probes, and Vulkan `validate_sync` (0
  errors / 0 `SYNC-HAZARD`s).
- **P5 (SDL3 and Web Audio):** extracted `engine/app/sdl3/window_cursor.{h,cpp}`
  and `touch_tracker.{h,cpp}` (with `tests/app/sdl3/touch_tracker_tests.cpp`),
  decomposed `dispatch_event` into per-category handlers with concise
  rationale comments, extracted `engine/audio/sdl3/stream_decoder.{h,cpp}`, and
  split `engine/audio/webaudio/audio_stream_library.js` out of
  `audio_library.js`.

**Justified keeps (not split):** `engine/app/win32/window.cpp` and
`engine/app/web/window.cpp` (already decomposed in `H07`; further splits would
scatter ownership), `engine/render/throw_if_failed.h` (stable consumer path),
and `website/src/content/docs/docs/guides/` (flat URLs published across
versions).
