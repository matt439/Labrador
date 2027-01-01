# Contributing

How a change reaches `master`. This is the procedure the owner and every agent
working in this tree follow; it is written here because a rule that lives only
in someone's memory cannot be followed by anyone else.

## External contributors: quick start

- Fork the repository and create a branch from `master`.
- Build and run the `ctest` suite for the preset(s) your change touches.
- Run `python tools/checks/lint_local.py --base origin/master` (and `npm run gate`
  in `website/` if you changed documentation or public headers).
- Open a pull request. CI runs the remaining cross-backend and browser checks;
  the maintainer handles release tags, owner-attended hardware checks, and
  branch-protection rules.

Scoped bug fixes, documentation corrections and tests are welcome. Discuss
larger API, feature or design changes through the
[issue tracker](https://github.com/matt439/Labrador/issues/new/choose) before
substantial implementation; engine requests follow the exhibit and trade-off
rules below. Every pull request follows the review, validation and landing
procedure in this file. No response or review time is promised.

## Asking a question or requesting a change

Everything goes through the
[issue tracker](https://github.com/matt439/Labrador/issues/new/choose), which
offers three forms:

- **Question**, for whether the engine fits what you want to build or how
  something in it is meant to be used.
- **Bug or build problem**, for anything in the engine, a sample, the build,
  the documentation or the website that does not do what it says.
- **Engine request**, for an API change or a new mechanism.

A security vulnerability is not an issue: report it privately as
[SECURITY.md](SECURITY.md) describes.

**Helpful context for an engine request:** describe what your game needs.
Sharing workaround code you already wrote (an exhibit) and noting a trade-off
from [docs/design/PHILOSOPHY.md](docs/design/PHILOSOPHY.md) (T1 to T12) are
encouraged when available, but neither is a hard gate to filing. Under the
amended T1, table-stakes 2D mechanisms that cannot be built cleanly above the
engine seam are considered directly alongside client-driven requests. Checking
[CHANGES.md](CHANGES.md) on `master` first helps confirm the gap is not already
closed.

A request is weighed on the trade-offs in
[docs/design/PHILOSOPHY.md](docs/design/PHILOSOPHY.md), T1 to T12. It may be
declined, and a decline gives its reason in those terms. One person maintains
this project, and no answer time is promised for any issue.

### How a request is closed

The request form labels every request `enhancement`. Closing it adds one of
two more labels and a closing comment that is the record:

- **`answered`**: the comment names the commit on `master` that met the need.
  If the answer is consumer-visible, its [CHANGES.md](CHANGES.md) entry links
  the request, so a pin move across it shows which workaround it retires.
- **`declined`**: closed as not planned. The comment names the PHILOSOPHY
  trade-off it rests on (T1 to T12, or the section) and what would reopen it,
  such as a second client asking or a measurement moving. A decline resting on
  a measurement is re-taken when the measurement moves, not re-cited.

Requests without either label are open. These searches separate the three:

- [open](https://github.com/matt439/Labrador/issues?q=is%3Aissue+label%3Aenhancement+is%3Aopen):
  `is:issue label:enhancement is:open`
- [answered](https://github.com/matt439/Labrador/issues?q=is%3Aissue+label%3Aanswered):
  `is:issue label:answered`
- [declined](https://github.com/matt439/Labrador/issues?q=is%3Aissue+label%3Adeclined):
  `is:issue label:declined`

Before filing, the declined search shows whether a need was already turned
down and on what terms. The engine's decisions on ColourWars' reports, made
ahead of their filing, are in [the client reports table](docs/review/colourwars-reports/README.md),
which also indexes the reports that client has since filed as issues.

The two labels are repository settings the owner creates once:

```text
gh label create answered --color 0e8a16 --description "Request met; the closing comment names the commit"
gh label create declined --color b60205 --description "Request declined; the closing comment names the trade-off and what would reopen it"
```

## The procedure

1. **Branch from `master`.** One short-lived branch per change.
2. **Make one self-contained commit.** A commit is a complete change: the
   source, the tests that pin it, and every document it makes false, together
   (CONVENTIONS, and the design documents' rule that they change by amendment
   in the same commit as the change that fights them). A story in
   [docs/product/BACKLOG.md](docs/product/BACKLOG.md) has its box ticked in the
   commit that closes it.
3. **Say what a consumer will see.** A commit that touches `engine/**/*.h`,
   `vcpkg.json` or one of [CHANGES.md's explicit consumer build inputs](CHANGES.md#the-rule) adds an
   entry to [CHANGES.md](CHANGES.md), under its `## Unreleased` heading, in the
   same commit, or says
   `not consumer-visible` in its message. CHANGES.md's opening paragraph
   defines the term and its rule says what an entry holds: for a source break,
   the old spelling, the new one and the sample diff that migrates it. The
   lint job fails a commit that has neither (`tools/checks/check_changes_rule.py`);
   whether the entry or the declaration is right is review's to check before
   merging, because nothing else does.
   [The rule](CHANGES.md#the-rule) owns the build-input inventory and the
   historical boundary of its coverage.
   A commit that changes what `samples/minimal/` does or how it builds, or an
   engine behaviour that folder depends on, in a way a copy of it would want,
   adds a dated line to the change list in
   [samples/minimal/README.md](samples/minimal/README.md) in the same commit;
   the rebase-merge changes the commit's id, so the release commit adds the entry's commit id (step 2).
   A commit that changes a dependency in `vcpkg.json` changes the notices list
   a game's release carries,
   [website/src/components/ReleaseNotices.astro](website/src/components/ReleaseNotices.astro),
   in the same commit; the website build fails on a package it does not cover.
4. **Open a pull request** against `master`.
5. **Wait for CI to go green.** Every configuration in the ordinary PR matrix
   is a required check, and a change is not known to be clean until all of them pass: a
   change clean under MSVC is not yet known to be clean under clang, and an
   edit outside `website/` can fail the website build.
6. **Rebase-merge.** `gh pr merge --rebase`, or `--squash` if the branch grew
   fixup commits, so that `master` stays a linear history in which each commit
   stands alone. Merge commits are disabled in the repository's settings.

`master` is protected: it requires the checks above and a linear history, and
nothing reaches it except through a pull request. Nobody can bypass that,
the owner included: the branch protection is enforced for administrators,
and the *Protect master* ruleset, which requires the pull request and refuses
deletion and force pushes, has no bypass list. A trivial fix takes a pull
request like any other change. Only editing those settings would lift them,
so they are changed for a reason, never to land a change.

What the settings cannot hold is the checks' meaning. A pull request runs its
own copy of the workflows, so one that edits `.github/` can keep every
required name and test nothing, and its green checks are no evidence. A
personal repository has no workflow its pull requests cannot edit, so such a
change is merged only after its workflow diff has been read as a change to
the checks themselves. A fork's workflows wait for the owner's approval
before every run, not only a first contributor's.

**The required checks are names held in GitHub's settings**, not in this tree,
so this list is the record of what those settings must hold. Each name is the
job's `name:` in its workflow, and the windows jobs are named for their preset
alone, so changing a matrix entry's `software_device` or `vulkan_sdk` does not
rename its check. The required contexts are exactly these nineteen:

- `changes`
- `lint`
- `windows (x64-debug)`
- `windows (x64-release)`
- `windows (x64-debug-gl)`
- `windows (x64-debug-vulkan)`
- `windows (x64-debug-null)`
- `wasm`
- `wasm-null`
- `wasm-consumer`
- `consumer`
- `safari`
- `website`
- `acceptance fixture`
- `acceptance (chrome)`
- `acceptance (firefox)`
- `acceptance (safari)`
- `acceptance (ios)`
- `acceptance (nvda)`

The first twelve are jobs in [.github/workflows/ci.yml](.github/workflows/ci.yml)
and the last seven are jobs in
[.github/workflows/website.yml](.github/workflows/website.yml).

**A change that touches only documentation is linted, not built**: when
every path it changes is a `.md` file or under `docs/`, the `changes` job
says so, the build jobs report without building, and `lint` runs the
citation check, the agent brief check with its offline fixtures, the engine and
LineSweeper include walls with their offline layer fixtures, tracked C++ source
enumeration, offline source-revision fixtures, the whitespace check, the flash-definition, pacing-analysis
and bundle-verification tests, and the Python tooling suite, after the
per-commit golden-review and CHANGES.md checks every change gets.
`python tools/checks/lint_local.py --base origin/master` runs that whole job locally,
in `ci.yml`'s order, and stops at the first failure; its offline test fails
when the job's step names, order or commands differ from the script's, but
not when this paragraph's list does.

The [source-enumeration check](docs/ops/source-enumeration.md) requires explicit,
directory-aware declarations for tracked `.cpp` files in engine, tests,
samples and bench across all conditional branches. It runs without a compiler
and refuses unsupported source expressions with an actionable diagnostic;
passing does not prove a host selected, compiled or tested each source.

The Vulkan SDK download and its offline helper tests use Python 3.11 or newer. Its bounded HTTP
retry helper leaves SHA-256 validation and installation outside the retry;
authentication, transport and filesystem denials stop immediately.
Requests identify the application as `LabradorCI/1.0` with the repository URL;
HTTP 403 remains a terminal response rather than a retry condition.

The website build still runs, because it reads the design documents. `changes`
is required for that reason: if it failed, the jobs that need it would report
as skipped, and a skipped check passes.

Manual dispatches of the CI workflow and its weekly Monday 03:17 UTC schedule
always run the full build matrix, so runner/browser drift gets a run without
a source edit.

The separate [additional weekly workflow](.github/workflows/weekly-configurations.yml)
uses that same timing for `x64-release-gl`,
`x64-release-vulkan`, `x64-release-null` and `wasm-debug`, or an explicit
manual dispatch. Its four `weekly native (...)` / `weekly browser (...)`
contexts are non-required and never report on a pull request or push. Do
not add them to branch protection. [Its inventory, cost and qualification
record](docs/verification/weekly.md) keeps the first hosted run separate from
source preparation and local Release IPO evidence.

The separate [native sanitizer workflow](.github/workflows/sanitizers.yml)
runs `x64-debug-null-asan` on Monday 03:47 UTC or manual dispatch. It is a
non-required maintainer check, outside the nineteen required contexts above;
it adds no pull-request job or branch-protection requirement.
[Its qualification record](docs/verification/asan.md) records the passing
local suite and the passing hosted run `49733616593` on 2026-12-16. It does not
replace the release/driver sweep below.

The separate [portable desktop workflow](.github/workflows/desktop-portable.yml)
builds and tests `linux-debug-null`, `linux-debug-gl` (`ubuntu-latest`), and
`macos-debug-null` (`macos-latest`). It is also non-required and outside the
required PR contexts.

**A merge is tested once, by its pull request.** On a push to `master`, both
workflows run [tools/ci/ci_tested_tree.py](tools/ci/ci_tested_tree.py) first. When
a pull request merged into `master` has the pushed tree at its head, that head
contains the `master` the push replaced, and the workflow's newest run on it
succeeded, the push run builds nothing and says which pull request passed the
tree. Strict required checks are what make that the usual case. A forced or
direct push, a failed or missing pull request run, an API error, and changes
to cache inputs fall back to the standard workflow. Build and test still
applies the documentation-only filter. Changes to `vcpkg.json` or `.github/`
refresh the build caches on `master`; the website's refresh inputs are
its lockfile and `.github/`. Browser ccache objects on `master` are refreshed
by the build runs and the weekly schedule.

**A red run on `master` is rerun once, then reported.** When either
workflow fails on `master`, [master-watch.yml](.github/workflows/master-watch.yml)
reruns its failed jobs. If they fail again it opens an issue titled
`master is red: <workflow>`, or comments on the open one, and the next green
run on `master` closes it. It is not a required check: it reports on
`master` and gates nothing.

For a deliberate dependency or toolchain bump, follow
[Moving dependency and toolchain pins](docs/ops/dependency-updates.md). It lists
fixed inputs and moving selectors, the derived consumer manifest, coupled
changes and the qualification each bump needs. A scheduled drift run does
not replace that verification.

A pull request's run takes about seven minutes and nine at worst, measured
over 51 runs from 2026-10-26 to 2026-11-04, on caches: the windows jobs'
vcpkg binaries, and ccache for the three browser builds. The `wasm` job sets
that time, and most of its build is linking, which ccache does not help. A run
after a `vcpkg.json` change, or after a cache has been evicted, builds from
source and takes longer.
`gh api repos/matt439/Labrador/branches/master/protection` shows what the
settings hold, and its contexts should be this list.

For a read-only view of observed failures over an explicit creation window,
[the manual CI report](docs/ops/ci-failure-report.md) groups step observations by
workflow, ref and attempt, keeps cancelled/incomplete data separate and can
replay captured API responses offline. It triggers no runs or notifications;
counts alone establish no flakiness or failure rate.

**A pull request that adds, removes or renames a required PR job or matrix entry
updates the branch protection in the same change**, and this list with it. A removed or
renamed context leaves every later pull request waiting on a check that never
reports; an added one that is not required can fail and still merge.
[test_required_checks.py](tools/tests/ci/test_required_checks.py), in the `lint`
job's offline tooling tests, derives the check names from both workflows,
expanding matrix names, and fails when this list leaves one out or names one
no job reports. It cannot read GitHub's settings, so the `gh api` comparison
above stays a manual step after such a change.
The schedule-only weekly and sanitizer workflows are explicitly outside that
required list; their source fixtures ensure they cannot silently add PR
contexts or weaken the ordinary matrix.

**Required checks are strict**: a branch must be up to date with `master`
before it merges, so its checks have run against the tree it will produce. Two
pull requests that each pass against an older `master` can together break it -
one rewording a line a website page quotes and another adding a page that
quotes it, or one renaming a header another starts including - and only a run
on the combined tree sees that. The cost is a rebase and a fresh CI run when
`master` moves first, which a repository with one maintainer pays rarely.

## Cutting a release

A release is an annotated tag on `master`, cut by the owner, and a GitHub
release beside it. What a release promises is in
[PHILOSOPHY](docs/design/PHILOSOPHY.md), *The public face*; this is how one is
made.

**The name** is `v` followed by `vcpkg.json`'s `version-string`: `"0.1.0"` is
tagged `v0.1.0`. At a tagged commit the two always agree.

That manifest field is the only numeric version to edit. `cmake/version.cmake`
derives CMake's `LABRADOR_VERSION` and numeric parts, and configures the private
data behind `engine/core/version.h`. `LABRADOR_VERSION_STRING` and
`LABRADOR_VERSION_IS_DEVELOPMENT` distinguish a clean exact matching tag from
development. Before the tag exists, the prepared candidate is still `-dev`;
reconfigure after tagging before building a binary intended to report the
release. Source revision remains a separate configure fact.

`git archive` exports `cmake/release_identity.txt` through `.gitattributes`,
and the verified release starter packer writes the same exact-tag metadata.
Those source packages can identify their release without Git; an ordinary
unstamped copy remains `-dev`. The stamp describes the packaged release,
not the integrity of later edits, and does not change an archive's `unknown`
source revision.

**The number.** Before 1.0, the second number moves for a batch that has any
CHANGES.md entry, and the third only for a batch with none. That is T6: a
`settings.cmake` flag or a silent behaviour change breaks a game as hard as a
source break does, so every entry counts the same. From 1.0, the first number
moves for a source break, a removed or retyped name, a moved header, or a
change to what `labrador_settings` gives the game. 1.0 itself is the first tag
cut once PHILOSOPHY's settle criterion has run.

1. **Audit the batch.** Run `git fetch origin --tags`, then list the commits
   and changed files with
   `git log --format="%h %s" --name-status --no-renames vPREV..origin/master`,
   where `vPREV` is the newest tag. Use [the CHANGES.md rule](CHANGES.md#the-rule)
   to find commits that need an entry or a `not consumer-visible` declaration.
   `python tools/checks/check_changes_rule.py --base vPREV --head origin/master`
   flags missing entries or declarations under that rule. Read the commits
   to confirm that each classification is correct and check source files for
   behaviour changes a game would see. Give an unclassified commit an entry
   or a note under the release's heading explaining the decision in step 2.
2. **Prepare the release commit**, by the procedure above. It sets
   `version-string` to the new number, and renames CHANGES.md's
   `## Unreleased` to `## vX.Y.Z (date)`, dated the day the commit is
   authored, which is the author date a rebase-merge keeps; a batch with no
   entry gets the heading with nothing under it. Its message says
   `not consumer-visible` for the `vcpkg.json` change, which CHANGES.md's
   *Entries* explains. It also adds the master commit's id to each entry in
   [samples/minimal/README.md](samples/minimal/README.md)'s change list that
   lacks one, found with `git log -S` on the entry's text.

   **Check it** with
   `python tools/release/release_check.py --release vX.Y.Z --base vPREV --head <rev>`,
   on the pull request's head and again on the `master` commit in step 3. It
   reads local Git objects and runs compiler-free CMake version fixtures in a
   temporary directory, and fails naming each mismatch: the
   `version-string`, a remaining `## Unreleased`, the release heading's date
   against the head's author date, the heading after it against `vPREV`, a
   number *The number* does not allow for the batch, drift between the canonical
   version, CMake and the generated version data, a lost release/development
   distinction, a change-list entry
   without a commit id (with the commit `git log -S` finds), a tag of that
   name on another commit, and step 1's `check_changes_rule.py` over
   `vPREV..<rev>`. It lists the commits that change an engine `.cpp` file
   without touching CHANGES.md, which step 1 reads; the reading itself, and
   whether an entry is right, stay with the audit. It tags, fetches and
   uploads nothing.
   The checked head must contain this checker's version-metadata contract;
   for a historical release predating it, use the checker at that release.

   **For `v0.3.0`, qualify documentation versioning before the tag is cut.**
   It is the first release with a complete immutable snapshot; `v0.1.0` and
   `v0.2.0` are not backfilled. The build, provenance, routing, search and
   selector checks are in [the versioning policy](docs/website/versioning.md).
   GitHub immutable releases are enabled on the repository; keep them on.
3. **Merge it, then wait for its push runs.** The commit's hash on `master`
   differs from the pull request's head, so find it there, and run
   `gh run list --branch master --commit <sha> --json workflowName,conclusion`
   until both workflows, `build and test` and `website`, have succeeded. A run
   that finds the pull request already passed the tree succeeds in under a
   minute without building. Merge nothing else meanwhile. A newer `master`
   push cancels an in-progress `website` run and can displace a pending
   `build and test` run. Re-run a cancelled run with `gh run rerun <id>`.
   Tag only a `master` commit whose push runs are green.
   `git show <sha>:vcpkg.json` names the version about to be tagged.

   **Then run what CI cannot, on that commit, on a real GPU:** check it out
   and run `python tools/ci/ci_gap_report.py --execute` from a cmd shell with
   vcvars and emsdk_env, as
   [the procedure](docs/verification/README.md#release-and-real-driver-qualification) says.
   Every preset passes before the commit is tagged. This is where a fault
   that only a real driver shows is caught, since CI's GL and Vulkan jobs draw
   on software rasterisers.
4. **Tag that commit:** `git fetch origin`, so the clone has the commit the
   merge made, then `git tag -a vX.Y.Z <sha> -m "Labrador X.Y.Z"`, signed with
   `-s` if a key is to hand, then `git push origin vX.Y.Z`. A pushed tag is
   never moved or deleted
   ([docs/website/versioning.md](docs/website/versioning.md)), and a tag
   ruleset on `refs/tags/v*` (*Release tags are never moved or deleted*,
   in the repository's *Rules* settings) refuses both.
5. **Create the release as a draft:**
   `gh release create vX.Y.Z --verify-tag --draft --title "Labrador X.Y.Z" --notes-file <notes>`.
   Publish it with `gh release edit vX.Y.Z --draft=false` only after the
   starter ZIP and the documentation asset below are uploaded: an immutable
   release takes no asset after publication.
   `python tools/release/release_check.py --release vX.Y.Z --base vPREV --head <sha> --notes > <notes>`
   writes the notes once every check passes, quoting PHILOSOPHY and
   SECURITY.md as they stand at `<sha>`; read them before using them. The
   notes hold:
   - first, a bold line: "**Download `labrador-starter-vX.Y.Z.zip`, then
     follow [Get the starter project](https://labradorengine.com/docs/get-started/starter/).**"
     v0.3.0's page lists the documentation archive first and GitHub's own
     *Source code* links right after the starter ZIP, and neither holds a
     project;
   - two sentences from *The public face*, word for word: the bold lead,
     "Releases are versioned, and before 1.0 a release promises a record, not
     compatibility.", and the one after it that begins "A 0.x tag promises one
     thing about the tag before it". `v0.1.0` has no tag before it, so its
     notes add that it records every consumer-visible change since
     ColourWars' pin, `4cefb68`, which CHANGES.md's backfill covers;
   - a link to CHANGES.md at the tag,
     `https://github.com/matt439/Labrador/blob/vX.Y.Z/CHANGES.md`, at the
     release's own heading or, for `v0.1.0`, at
     `#moving-a-pin-from-4cefb68-in-short`;
   - the settle criterion, and what of it is unmet: the date of CHANGES.md's
     newest breaking entry, and the 0.x tags without a breaking entry cut since it;
   - the supported revisions, as [SECURITY.md](SECURITY.md) states them;
   - a link to PHILOSOPHY at the tag;
   - one line saying that `labrador-starter-vX.Y.Z.zip` is the Get Started
     project with this release inside it, built without Git, and linking
     `https://labradorengine.com/docs/get-started/starter/`;
   - one line saying that `labrador-docs-vX.Y.Z.tar.gz` is the website's
     frozen copy, published at `https://labradorengine.com/versions/vX.Y.Z/`,
     and that a reader does not need to download it.

   **Attach the starter ZIP**, which Get Started's *Get the starter project*
   sends readers to download, from `v0.3.0` on. Make it on Windows, in an x64
   Native Tools Command Prompt, from a clean checkout of the tag; the script
   refuses a tree that is not exactly the tag, or whose `version-string` is
   not the release's. From the checkout's root:

   ```text
   git fetch origin --tags
   git checkout vX.Y.Z
   python tools\consumer_check\starter_zip.py out\release-assets --release vX.Y.Z
   ```

   It prints the ZIP's path, size and SHA-256. Check the archive in a new, short
   directory under `C:\dev`, with the same x64 tool environment. From the
   prompt that built the ZIP, open PowerShell:

   ```text
   powershell -NoProfile -NoExit
   ```

   Set the tag in this block and run it in the PowerShell prompt:

   ```powershell
   & {
       $ErrorActionPreference = 'Stop'
       $starterTag = 'vX.Y.Z'
       $archive = (Get-Item -LiteralPath "out\release-assets\labrador-starter-$starterTag.zip").FullName
       New-Item -ItemType Directory -Path 'C:\dev' -Force | Out-Null
       $checkPath = Join-Path 'C:\dev' ('starter-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
       $check = New-Item -ItemType Directory -Path $checkPath
       Write-Output "Starter check folder $($check.FullName)"
       & "$env:SystemRoot\System32\tar.exe" -xf $archive -C $check.FullName
       if ($LASTEXITCODE -ne 0) { throw 'Starter ZIP extraction failed.' }

       Push-Location -LiteralPath (Join-Path $check.FullName 'mygame')
       try {
           if ("Labrador version: $starterTag" -notin (Get-Content -LiteralPath 'README.txt')) {
               throw 'The starter README names a different release.'
           }
           cmake --preset x64-debug
           if ($LASTEXITCODE -ne 0) { throw 'Starter configure failed.' }
           cmake --build --preset x64-debug
           if ($LASTEXITCODE -ne 0) { throw 'Starter build failed.' }
           ctest --preset x64-debug --no-tests=error
           if ($LASTEXITCODE -ne 0) { throw 'Starter tests failed.' }
       } finally {
           Pop-Location
       }
   }
   ```

   Confirm `MyGameTests` and `MyGameSmokeTests` both passed and the total is
   2/2. If the check stops, keep its folder and fix the failure before upload.
   After a pass, use `exit` to return to the original prompt and checkout
   root. Upload the ZIP to the draft and return to `master`. For cleanup,
   remove only the fresh directory printed by the check.

   ```text
   gh release upload vX.Y.Z out\release-assets\labrador-starter-vX.Y.Z.zip
   git checkout master
   ```

   Never replace it (`--clobber`). CI's `consumer` job has already built the
   same project from a ZIP of the tagged commit, made the same way, so this
   check is for the file itself.

   Also package and attach the prebuilt Windows x64 Release samples ZIP from an
   `x64-release` build of the tagged commit:

   ```text
   python tools\release\package_windows_samples.py --build-dir out\build\x64-release --output out\release-assets\labrador-samples-windows-x64-vX.Y.Z.zip --release vX.Y.Z --verify
   gh release upload vX.Y.Z out\release-assets\labrador-samples-windows-x64-vX.Y.Z.zip
   ```

   `--verify` extracts the archive and runs `--smoke-test` on `MinimalSample.exe`
   and `CollisionSample.exe` before upload.

   From `v0.3.0`, publish the release's documentation snapshot with it, by
   [the versioning policy's procedure](docs/website/versioning.md#publishing-a-releases-documentation):
   - in a clean checkout of the tag, from `website/`, run `npm ci` and
     `npm run snapshot:build -- vX.Y.Z`, review the candidate, then run
     `npm run snapshot:pack -- vX.Y.Z` and keep the entry it prints;
   - attach `release-assets/labrador-docs-vX.Y.Z.tar.gz` to the draft with
     `gh release upload vX.Y.Z release-assets/labrador-docs-vX.Y.Z.tar.gz`,
     and only then publish it with `gh release edit vX.Y.Z --draft=false`.
     Never replace an asset (`--clobber`);
   - append the entry to `website/published-versions.json` in a pull request,
     with `published` set to the release's UTC publication date, and
     rebase-merge it on green; the `website` job's `versions:verify` checks it;
   - check the deployed index, label, links, search and selector, and that
     earlier versions are unchanged. Roll back through Cloudflare's deployment
     history; never edit or remove a published entry, and correct a snapshot
     with an appended erratum or a newer release.
6. **Record aggregate counters only when the owner invokes collection.**
   The [manual counter snapshot](docs/ops/release-counters.md) names the explicit
   repository, published release and available traffic window. Its default
   prints a plan. `--collect` requests public starter/documentation asset
   counts; `--include-traffic` separately requests owner-private views and
   uniques. Output stays under ignored `out/release-counters/`, with private
   traffic in a separate companion. No workflow collects or publishes it.
   Access failure is unavailable, not zero, and the counters do not establish
   individual adopters. Keep the preserved
   [v0.3.0 observation](docs/review/2026-11-10/2026-11-12-github-counters.md)
   as dated evidence. This optional owner invocation is not a release gate.
7. **Afterwards**, the next consumer-visible change opens `## Unreleased`
   above the release's heading, and `version-string` stays as it is until the
   next release commit changes it.

## Compare an existing release

[Compare a release rebuild](docs/ops/release-rebuild.md) is the manually invoked,
compare-only procedure for a named immutable release. It preserves downloaded
originals and rebuilt bytes, records source/toolchain/checkout conventions,
and classifies exact hash matches, mismatches and incomplete runs. It does
not repeat the publication commands above or change accepted asset digests.

## Commit messages

An imperative subject with no full stop, then a prose body that gives the
reason for the change rather than a list of what it touched. The history is
read as the record of why the tree is the shape it is.

## Exit statuses of tools and runners

A script, runner or tool program in this repository exits 0 when it ran and
passed, 1 when it ran and found a failure, and 2 when it could not run as
asked: a bad command line, or a folder or checkout not in the state it needs.
A usage error prints its reason (and the usage where the tool has one), not a
stack trace, and starts nothing first. ctest and CI fail on any nonzero status; the split tells a
person reading a log whether to fix the command or the code.

## Golden image review records

Review every changed PNG under `tests/render/golden/` before committing it.
After looking at an image, put one exact repo-relative path on its own line
in that commit's message:

```text
Golden-Reviewed: tests/render/golden/a-frame-nobody-drew-into-is-cleared-to-opaque-black.png
```

Use the path you reviewed. Incidental filenames, partial paths and globs do
not count. Each commit that changes an image needs its own declaration;
a later commit's list does not cover earlier changes. Renaming between golden
PNG paths is checked as removal plus addition and needs both paths. Movement
into or out of that set is an addition or deletion. For a deletion, review the old
image in its parent and the decision to remove that reference, then name the
old path. This records the review declaration; the checker cannot establish
what somebody saw or whether their judgment was sound.

From the repository root, check every introduced commit in a local range:

```text
python tools/checks/check_golden_reviews.py --base BASE_SHA --head HEAD
```

Replace `BASE_SHA` with the actual comparison commit. Each commit is compared
with its own parent. Missing objects, shallow history and merge commits fail
explicitly; the command does not fetch history. So bring a branch up to date
with `git rebase origin/master`, never by merging `master` into it: a merge
commit fails CI's `lint` job. To inspect just one commit:

```text
python tools/checks/check_golden_reviews.py --commit HEAD
```

That second form does not check ancestors. The existing CI lint job uses full
history and the pull request's actual base/head SHAs, rather than its synthetic
merge checkout. Ordinary pushes check before/head. A first push with no before
commit, a manual run or a scheduled run explicitly checks only the event head;
those limited runs do not stand for a pull request range. Missing declarations
return exit 1; incomplete history or unsupported scope returns exit 2.
Git must support `--no-lazy-fetch`; an older Git fails before reading objects.
The checker disables implicit promisor fetches and replacement refs, and
ignores ambient `GIT_*` variables and global or system configuration
(`tools/lib/git_local.py`), so its results describe available local objects and
their actual commit messages.

## Before opening a pull request

For changes in render, audio, input, app, collision or scene, review the matrix
with `python tools/verify/verify_changes.py --area <area>`, or
select `engine/` paths with `--path`. The [verification contract](docs/verification/README.md) explains its JSON
output, optional read-only tooling/cache preflight and explicit `--execute`
sweep. Execution includes device and browser tests, stops at the first failure,
and requires complete registrations/results. Review its effects and existing
runtime authorization before running it. Record actual checks and unrun
qualifications separately from a printed plan or fake-command test result.

- Build and test locally on the preset closest to what you changed
  (`cmake --preset x64-debug`, `cmake --build --preset x64-debug`,
  `ctest --preset x64-debug`). A change under `engine/render/` should be
  checked against every backend, and one in `gl/` under a `wasm-*` preset too;
  CI builds all of them, but it is slower than finding out first.
- A green pull request needs no local test run. CI runs every test on
  every backend, the Direct3D, GL and Vulkan device tests on software rasterisers.
  Qualification outside required PR CI is `python tools/ci/ci_gap_report.py --execute`:
  Direct3D, GL and Vulkan device tests on a real driver, the three additional native
  Release presets and `wasm-debug`. Weekly software results do not qualify a
  later candidate or replace real-driver evidence. The sweep runs before a release is tagged (step 3 of *Cutting a
  release*), and on a pull request only when it changes golden images or the
  author has a GPU and has changed `engine/render/` or `engine/app/`. Paste its
  output under the template's "Configurations outside required PR CI", adding the
  driver version; [the procedure](docs/verification/README.md#release-and-real-driver-qualification)
  says what the record does and does not show. Otherwise write "Not run".
- If you edited a public engine header, a line a website page quotes, or a
  file a design document links to, run the website's gate (`npm ci` then
  `npm run gate` inside `website/`: its check, tests and build, as CI runs
  them).
- Read [docs/design/PHILOSOPHY.md](docs/design/PHILOSOPHY.md) before arguing
  for a change of direction: its trade-offs, T1 to T12, are the vocabulary
  review uses.

## The agent brief

[AGENTS.md](AGENTS.md) is the agent brief, and the only copy of it: amend
AGENTS.md alone. [CLAUDE.md](CLAUDE.md) is not a second copy; its first line is
`@AGENTS.md`, which Claude Code reads as an import of the whole brief, and
anything below that line is for Claude Code alone. The build fails if that
first line is anything else
([cmake/check_agent_brief.cmake](cmake/check_agent_brief.cmake)).

The same check limits AGENTS.md to 28 KiB (28,672 bytes) with Windows line
endings, leaving room below the 32 KiB default agent instruction limit. Move
detailed procedures to their owner documents and link to them from the brief.
It also derives the ctest counts in the brief's preset table from
[tests/ctest_inventory.json](tests/ctest_inventory.json) and fails when one
differs, naming the row, the stated count and the derived count. A commit that
changes how many entries a checked configuration registers therefore changes
the inventory and the brief together. The inventory lists every preset, CI's
and those `ci_gap_report.py` runs, and CI's `wasm-release-null` build. The
check prints the counts it has no source for, such as a `wasm-*` build's
without a browser, which stay a reviewer's to keep true, as do the counts in
README.md.
