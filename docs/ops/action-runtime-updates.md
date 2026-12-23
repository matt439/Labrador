# Reviewed Action selectors and alerts-only reporting

SM-92 records the reviewed upstream Action sources and an independent
repository-settings change. The required hosted workflows and master
watch have run on the new selectors. Both scheduled workflows have passed on
the reviewed pins (see the 2026-12-15 and 2026-12-16 updates below); only the
optional starter browser recipe still awaits hosted execution.

## Selected sources, 17 November 2026

The canonical selection is [.github/action-versions.json](../../.github/action-versions.json).
Each release tag was read from its official `actions/*` repository, resolved
to its full commit through GitHub's tag-reference API, and its tagged
`action.yml` compared with the same file at that commit. Workflow references
use the full commit, with the release version beside it for review. These
are deliberate source choices, not moving-major runtime-label substitutions.

| Action | selected release | commit |
|---|---|---|
| checkout | [7.0.1](https://github.com/actions/checkout/releases/tag/v7.0.1) | `3d3c42e5aac5ba805825da76410c181273ba90b1` |
| cache (including post-save) and restore | [6.1.0](https://github.com/actions/cache/releases/tag/v6.1.0) | `55cc8345863c7cc4c66a329aec7e433d2d1c52a9` |
| setup-node | [7.1.0](https://github.com/actions/setup-node/releases/tag/v7.1.0) | `949feb2413d6458794dcd2491c4babbbce0c15c1` |
| upload-artifact | [7.0.2](https://github.com/actions/upload-artifact/releases/tag/v7.0.2) | `cf430e030ddbb5b0abf93d22962f4752f3646cd9` |
| download-artifact | [8.0.2](https://github.com/actions/download-artifact/releases/tag/v8.0.2) | `9000827ccba6bdab643e8b6fd33ac0654aef8333` |

The selected metadata declares `node24`; the selected packages use ESM. The
documented minimum Actions Runner is **2.327.1**. Checkout's authenticated
Git commands from a Docker container require 2.329.0; these workflows have
no container jobs. Hosted runner labels remain moving selections, and their
actual runtime evidence belongs to the first published execution. This does
not change `website/.node-version`, Node engine ranges or Emscripten's Node.

## Behaviour reviewed before selection

- [Checkout](https://github.com/actions/checkout/blob/v7.0.1/README.md)
  moves persisted credentials into a separate file under `RUNNER_TEMP` and
  refuses unsafe fork-PR checkout in privileged event contexts by default.
  Every use explicitly keeps `allow-unsafe-pr-checkout: false`. The privileged
  `master watch` still checks out `master`, and its trigger/permissions stay
  unchanged. Ordinary PR checkout remains an unprivileged PR-event path.
- [Setup-node](https://github.com/actions/setup-node/blob/v7.1.0/README.md)
  adds automatic npm-cache detection and removes a dummy auth-token fallback.
  Every use has `package-manager-cache: false`; existing explicit `cache: npm`
  and lockfile paths remain. No use sets `registry-url`, `always-auth` or a
  publishing token, so no registry-auth migration is selected.
- [Upload 7](https://github.com/actions/upload-artifact/releases/tag/v7.0.0)
  can upload one file without wrapping it, which would ignore the chosen
  artifact name. Every use explicitly sets `archive: true`, preserving the
  named zip-archive handoff and directory/multiple-file uploads. Names,
  paths, retention, hidden-file and missing-file choices remain as authored.
- [Download 8](https://github.com/actions/download-artifact/releases/tag/v8.0.0)
  understands direct uploads and changes digest mismatch from a warning to
  an error. Every use keeps `skip-decompress: false` for the existing archive
  handoff and explicitly requires `digest-mismatch: error`. A bad digest is
  a failure, not a warning bypass.
- [Cache](https://github.com/actions/cache/blob/v6.1.0/README.md) retains the
  v2 service interface while moving its runtime/dependencies to Node 24/ESM.
  Existing cache keys, paths and save/restore conditions remain. Reader-only
  `cache/restore` uses remain that sub-action; they do not become writers.

The same selectors and guards cover the required CI/website workflows,
the optional native-null sanitizer and weekly configurations, the shared
Emscripten composite, and both ordinary/optional starter CI recipes. No job,
matrix, required context, permission, trigger or schedule is selected by
this Action update. The sanitizer and weekly source are prerequisites from
their own owners, not new settings changes made here.

`tools/checks/check_action_selectors.py` is a compiler-free, network-free source
check. It rejects refs outside the reviewed inventory, mutable version tags,
unreviewed sub-actions and missing/changed migration guards. It also checks
optional starter recipes and repository-owned local Action paths. Its
literal `uses`/`with` reader ignores block-scalar script text and refuses
unproven guard shapes; it is not a general YAML evaluator, a proof that an
upstream review occurred, or hosted runtime qualification. Offline fixtures
exercise good/bad refs, guard scope and duplication, named/quoted steps,
script text, local paths and actual repository source. The suite runs with
the existing offline tooling tests; no new required job is added.

## Actual alerts-only setting change

The initial authenticated audit established admin access to the exact public
repository `matt439/Labrador`. `GET /repos/matt439/Labrador/vulnerability-alerts`
returned 404 with the explicit disabled message. Both the repository's
`security_and_analysis.dependabot_security_updates` and
`GET /repos/matt439/Labrador/automated-security-fixes` reported automatic
security updates disabled.

The accepted alerts-only scope was applied with exactly one write:

```text
gh api --hostname github.com --method PUT -H "X-GitHub-Api-Version: 2026-03-10" repos/matt439/Labrador/vulnerability-alerts
```

That request returned 204. Subsequent GETs returned 204 for alerts enabled,
`enabled: false, paused: false` for automatic security fixes and `disabled`
in the repository security setting. The auto-merge setting remained false.
No automatic-update, merge, workflow dispatch, repository-message or other
setting endpoint was written. GitHub documents the alerts and security-fix
controls as [separate endpoints](https://docs.github.com/en/rest/repos/repos#enable-vulnerability-alerts).

One initial post-enable page at `2026-11-16T19:26:02Z` returned 26 open alerts,
below the 100-entry cap, all against `website/package-lock.json`. One was
labelled critical for dompurify; that is advisory metadata, not a claim
about exploitability or production exposure. The npm graph is handled by a
separate reviewed dependency triage, not mixed into these Action pins.
Alerts do not establish coverage for every vcpkg or vendored-source input.
The recorded rapidjson commit/tree and engine baseline are preserved.

## Local qualification

Local validation checks the source inventory, guard refusal fixtures,
required-context/weekly/sanitizer contracts, golden-history checkout scope,
starter assembly and website generation. A whole-workflow structural
comparison against the pre-update source permits only the reviewed refs and
explicit migration inputs; it retains other workflow behaviour. The [weekly inventory](../verification/weekly.md)
reflects the registered Debug browser tests.

Actionlint was unavailable on PATH and in the previous ignored `out/lint`
location during this check. Source validation exercises the local inventory
and guards. Hosted evidence covers the runner, cache and artifact services.

## Hosted qualification, 2026-11-20

The required build and website runs passed on PR head
`0ed793eb417357b69d37abe323867b2477f22dae`. Its selector inventory and
website lockfile match `146ad579` byte for byte.

- The native, browser, Safari and consumer jobs executed and passed. The
  wasm job ran on Actions Runner 2.338.2, restored the vcpkg, Emscripten and
  ccache archives on `actions/cache` 6.1.0, and saved the new ccache entry.
  It uploaded the named bundle, sample, pixel and window artifacts. The
  Safari job downloaded them and ran the corresponding tests.
  [Build and test run](https://github.com/matt439/Labrador/actions/runs/44690619907)
- The website job ran `npm ci` and `npm run gate` with the integrated
  lockfile. Its acceptance jobs downloaded the uploaded fixture and passed.
  [Website run](https://github.com/matt439/Labrador/actions/runs/44690619903)
- Master watch used the reviewed checkout pin on master at `c9689538` and
  ran its `Rerun, report or close` step successfully. This records the
  observed path through the watcher.
  [Master watch run](https://github.com/matt439/Labrador/actions/runs/44678870293)

The published [weekly workflow](../verification/weekly.md) and
[sanitizer workflow](../verification/asan.md#scheduled-execution) had zero
hosted runs when checked. The optional starter browser recipe (`OCA-116`, *archived at tag `archive/evidence-2026`*)
still needs a hosted run of the copied workflow. The required wasm consumer
job tests the assembled consumer and its page. The optional recipe has its
own trigger, build and artifact steps.

**Update, 2026-12-15.** The published [weekly workflow](../verification/weekly.md#hosted-qualification-2026-12-15)
passed on the reviewed Action pins (Actions Runner `2.338.2`, `actions/checkout`
7.0.1, `actions/cache` 6.1.0, `actions/upload-artifact` 7.0.2) in
[run 49205954310](https://github.com/matt439/Labrador/actions/runs/49205954310)
on 2026-12-14, with vcpkg/downloads/Emscripten/ccache restores, ccache save and
all four artifact uploads succeeding. The published
[sanitizer workflow](../verification/asan.md#scheduled-execution) executed on the
same pins across four scheduled runs (`45108324197`–`49208572621`) but stopped
at `asan_receipt.py` on `tests/app/win32/window_icon_fixture.rc` before CTest or
artifact upload; full hosted sanitizer qualification awaits the first passing
run after the `.rc` receipt fix merges. The optional starter browser recipe
still awaits a hosted run of the copied workflow.

**Update, 2026-12-16.** After the `.rc` receipt fix merged in `79f8fcbd`, the
published [sanitizer workflow](../verification/asan.md#scheduled-execution) passed
on the reviewed Action pins (Actions Runner `2.338.2`, `actions/checkout` 7.0.1,
`actions/cache` 6.1.0, `actions/upload-artifact` 7.0.2) in
[run 49733616593](https://github.com/matt439/Labrador/actions/runs/49733616593)
on `79f8fcbdb3e817a9f4b4f6dff230c198efd892ba`, with vcpkg ASan cache save,
24/24 inventory and CTest pass, instrumentation receipt, and
`native-null-asan-results` artifact upload all succeeding. Only the optional
starter browser recipe still awaits a hosted run of the copied workflow.
