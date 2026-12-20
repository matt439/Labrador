# The Labrador website

The public site: a showcase, a getting-started path and the documentation.
Live at **[labradorengine.com](https://labradorengine.com/)** since 8 October 2026.
[docs/website-plan.md](../docs/website-plan.md) is the plan it implements and
says what is decided and what is not.

It is a static site built with [Astro](https://astro.build/) and
[Starlight](https://starlight.astro.build/). Use Node 22.23.4+ in the 22.x line,
or Node 24 or newer; [`.node-version`](.node-version) names the major that CI
and the production build use, 24. Node is the only tool it needs.
Nothing in the engine's CMake build depends on this folder, and nothing here
needs the engine's toolchain.

The [dependency triage](../docs/website-dependency-triage.md) records the
current security repair and its runtime/archive qualification boundaries.
Use a current supported Node patch; the compatibility range is not a promise
that every historical Node patch has current security fixes.

```
npm ci            # once, and after package-lock.json changes
npm run dev       # a local server that reloads on edits, including to the files below
npm run check     # types
npm test          # API indexing, rendered code-link, guide-anchor and acceptance-tool regressions; no browser
npm run build     # the site into dist/, published snapshots under dist/versions/ - fails on any broken internal link
npm run gate      # check, test and build in that order: the whole gate CI runs, and the production build command below
npm run preview   # serve dist/
npm run --silent snapshot:source -- v0.3.0  # verify candidate release source; no build or publication
npm run snapshot:build -- v0.3.0  # verified candidate in dist/snapshot/; no publication
npm run snapshot:pack -- v0.3.0   # that candidate as release-assets/labrador-docs-v0.3.0.tar.gz, and its manifest entry
npm run versions:verify -- --base <commit>  # CI's manifest, GitHub release and live-index check; needs history and network
npm run versions:verify -- --base <commit> --dist dist  # after the build: appended errata link to something that exists
npm run acceptance:fixture -- <out-dir> [--force] [--repo <checkout>]  # two synthetic releases built from HEAD; prints its dist
npm run acceptance:serve -- <dist> [port] [host]  # that dist with the host's 404 pages, on 127.0.0.1:4321 by default
npm run acceptance -- --target chrome|firefox|safari|ios (--serve-dist <dist> | --base <url>) [--driver <path>]  # the selector, release index and notice checks in a real browser
```

The acceptance commands check the documentation-version selector, the release
index and the arrival notice that
[docs/website-versioning.md](../docs/website-versioning.md) describes, through
W3C WebDriver against a fixture with two releases. They need the browser's
driver (`chromedriver`, `geckodriver` or `safaridriver`) on `PATH`, in the
folder `CHROMEWEBDRIVER` or `GECKOWEBDRIVER` names, or given with `--driver`;
Chrome and Firefox run headless. `acceptance/suite.mjs` explains each check,
and `acceptance/browsers.mjs` each target. The engine's browser page runners
import from this folder too: `tests/render/web/run_safari.mjs` drives Safari
with `webdriver.mjs`'s client and `browsers.mjs`'s driver start, and all three
runners serve with `server.mjs`'s `CONTENT_TYPES`, so a change to those
exports is checked by `BrowserProtocolTests` as well.

## It reads the rest of the repository

The site is built from the checkout it sits in, not from copies. At build time
it reads:

| What | From | Into |
| --- | --- | --- |
| The three design documents, as written | `docs/design/*.md` | `/docs/design/...` |
| A reference page for every public header | `engine/<module>/*.h` | `/docs/reference/<module>/...` |
| An overview listing each module's public headers | `src/lib/published.ts` | `/docs/reference/<module>/` |
| Which samples and tests include each header | `samples/`, `tests/` | the foot of its reference page |
| Quoted passages of code | `samples/`, `tests/`, bounded examples in `tools/` | wherever a page uses `<SourceFile>` |
| The `vcpkg.json` a new project needs | `vcpkg.json` | Get Started |
| The include lines a copied sample must change | `samples/minimal/` | Get Started |
| The revision all of it describes | `git rev-parse HEAD` | every page's footer |

So **a change outside `website/` can break the site build**, and it is meant
to. Each of these fails naming the file rather than publishing a page that is
wrong (PHILOSOPHY T6):

- a quoted passage whose first or last line is gone, or whose first line is no
  longer unique (`src/lib/excerpt.ts`);
- a relative link in a published design document to a file that does not
  exist (`src/lib/markdown-plugins.ts`);
- a header the reference reader does not understand (`src/lib/cpp-header.ts`);
- a header path written as code in a page, such as `engine/scene/scene.h`, that the checkout
  does not have (`src/lib/reference.ts`, `codeLink`);
- a public header that `src/lib/published.ts` neither publishes nor leaves out
  by name (`src/lib/reference.ts`, `unlistedHeaders`);
- any internal link or `#anchor` that does not resolve
  ([starlight-links-validator](https://github.com/HiDeoo/starlight-links-validator)).

`npm test` fails, naming the page and line, on a guide step's 'search for `...`',
'Search with **Ctrl+F** for `...`', 'find the line `...`' or 'find the next `...`'
text that is in no file the starter's project holds
(`samples/minimal/` with its includes edited, `src/walkthrough/`), no component
the components guide copies, and no code block earlier on its page or on the guide
it continues (`tests/guide-anchors.test.mjs`).

A page quotes a public declaration with a `SourceFile` excerpt. A listing that
cannot be one, because it picks members out of a class or gathers several
scopes, is a `cpp` code block titled with its header's path
(`title="engine/assets/json.h"`). `npm test` fails, naming the page and line,
on a declaration in such a listing that the header, read by
`src/lib/cpp-header.ts`, does not declare in the same words apart from
whitespace and comments (`tests/declaration-listings.test.mjs`).

`.github/workflows/website.yml` runs `versions:verify`, then `npm run gate`
(the check, the tests and the build), then checks appended errata links with
`versions:verify -- --dist dist`, on every pull request and on pushes to
master and `review-*` branches. A push to master whose tree its merged pull
request's run already passed skips those steps and keeps no artifact.

## Where things are

```
astro.config.ts           Starlight, the sidebar, and the three Markdown plugins
ec.config.mjs             shared code-block API links (Markdown and SourceFile)
src/content.config.ts     one collection, filled by src/lib/content-loader.ts
src/content/docs/         pages written for the site (.mdx)
  index.mdx, why.mdx, examples.mdx    the three splash pages
  docs/                               everything under /docs/: get-started/,
                                      concepts/, guides/, troubleshooting.mdx,
                                      and the reference's introduction
src/lib/
  repository.ts           where the checkout is, its revision, GitHub links
  site-path.ts            the selected documentation version's URL prefix
  published.ts            THE list of documents and headers the site publishes
  content-loader.ts       adds those to the collection beside the site's pages
  markdown-plugins.ts     relative links in published documents, diagrams, and
                          code-formatted names linked to the reference
  cpp-header.ts           the line reader behind the reference pages
  reference.ts            a parsed header as a page, and the index of names
                          and members every page links through; module overviews
                          list the same headers as the sidebar
  quick-reference.ts      curated common tasks and names; declarations and
                          contract anchors come from the same reference reader
  code-links.ts           C++ tokens linked without changing highlighted or copied code
  excerpt.ts              a passage of a file, found by its text
  emscripten.ts           the pinned Emscripten version, read from CI's wasm job
src/components/           SourceFile, RepoLink, Capture and friends;
                          overrides/ holds the Starlight components the site
                          replaces
src/assets/captures/      frames of LineSweeper, written by
                          tools/linesweeper_capture/ and never edited by hand
src/assets/footage/       the encoded LineSweeper video, served on Home and Examples
scripts/encode-footage.mjs  offline PNG-to-MP4 encoding and format verification
scripts/build-snapshot.mjs  source-gated release candidate build and output verification
scripts/snapshot-output.mjs  isolated HTML/assets/source/search checks
scripts/published-versions.mjs  the published-release manifest's format and append-only rule
scripts/snapshot-archive.mjs  the release asset's archive writer and strict reader
scripts/pack-snapshot.mjs   a verified candidate packed as its release asset
scripts/assemble-versions.mjs  published snapshots mounted into dist/versions/ after astro build
scripts/verify-published-versions.mjs  CI's check of a manifest change
published-versions.json   THE list of published release snapshots, append-only
src/lib/version-switch.mjs  the selector's index reader and link targets
src/pages/versions/       the release index at /versions/, development only
src/route-data.ts         version paths for hero and pagination frontmatter
src/walkthrough/          the files Get Started tells a reader to create
src/styles/site.css       colours and the few layouts Starlight lacks
```

## Doing the common things

**Quote code.** Use `<SourceFile path="samples/minimal/main.cpp" from="..." to="..." />`,
where `from` and `to` are the beginnings of the first and last lines wanted -
never line numbers, which would quietly quote the wrong lines after an edit. A
`to` that starts with `}` means the brace at the same depth as `from`.

**Link to the API reference.** Write the name as code: `` `Scene` ``,
`` `StateContext::push` ``, `` `labrador::resolve_walls` `` or
`` `engine/scene/scene.h` ``. The first mention in
each section links to its place in the reference by itself, a member to its own
section where it has one. Nothing written by hand has to track the anchors.

**Change the common-task quick reference.** Curate tasks, guide links and public
names in `src/lib/quick-reference.ts`. It reads every selected declaration and
overload through `cpp-header.ts` and resolves contracts through `reference.ts`.
Keep signatures and default values in the engine header. A missing or private
name, an unpublished game-code header or a missing contract fails the build;
`tests/quick-reference.test.mjs` also checks source drift and destinations.

C++ fenced blocks and `<SourceFile>` excerpts link the first occurrence of
each known target in that block. Links preserve syntax colours, selection and
copied text; they have an underline and a visible keyboard focus ring. Function
overloads in one header share a destination. Ambiguous names, comments, string
literals and calls through an object are left alone. This is lexical navigation,
not compiler name resolution: it does not infer local variable types or overloads.
The Expressive Code config loads the TypeScript index directly with Node's
native type stripping, which is enabled by default in the supported Node versions.

**Link to a file in the repository.** Use `<RepoLink path="...">`, which links
to it at the built revision and fails the build if it is not there. For an
engine header, write its path as code instead, which reaches its reference page.

**Publish another design document or header.** Add it to `src/lib/published.ts`:
a design document to `DESIGN_DOCUMENTS`, a header to its module in
`REFERENCE_MODULES` with the label the sidebar shows. That is the whole of it:
the loader, module overviews, link rewriting and sidebar all read those lists. A new
public header that is in neither `REFERENCE_MODULES` nor `UNPUBLISHED_HEADERS`
fails the build. A header that the reader rejects names its file and line; see
the reference's own introduction page for what the reader does and does not
understand, and why it was chosen over Doxygen and Clang.

**Show a frame of the sample.** Import it from `src/assets/captures/` and use
`<Capture>`, which serves the PNG as it is. The frames are made by
`tools/linesweeper_capture/`, whose README says how to change the script and
regenerate them; regenerate rather than edit, and look at every image that
changes.

**Repository and link-preview image.** The repository README and
`src/components/overrides/Head.astro` use the same `linesweeper-play.png`.
The README's relative path resolves in the repository; the site imports it
through Astro's existing asset pipeline, serving the exact PNG bytes with a
content hash and the selected documentation base. The image and alternative
text identify the scripted October 2026 LineSweeper frame; the review context
is in [website-plan.md](../docs/website-plan.md).

`npm run build` checks the README's path/dimensions and every development
page's Open Graph/Twitter image URL, original bytes, dimensions and alternative
text before assembling immutable release snapshots. Those snapshots retain
their original metadata. New candidate snapshots keep the existing
snapshot verifier's image-URL and version-prefix checks. A later capture
replacement updates its description/review context as well as the image;
no crop or resize is used for these placements.

**Regenerate the video.** Build `LineSweeperCapture` with `x64-release`, then
run these from the repository root with FFmpeg (`ffmpeg` and `ffprobe`) on
`PATH`:

```powershell
out\build\x64-release\tools\linesweeper_capture\LineSweeperCapture.exe out\website-footage tools\linesweeper_capture\footage.txt --sequence
if ($LASTEXITCODE -eq 0) {
    node website/scripts/encode-footage.mjs out/website-footage/frames
} else {
    throw 'Capture failed; do not encode its partial frames.'
}
```

Choose a fresh capture output directory for each run: the tool refuses a
nonempty `frames/` folder so old frames cannot become part of the next clip.
Encode only after capture exits successfully; a refused script can leave a
partial sequence, which is useful for diagnosis but is not the finished video.
The script and the capture tool's README describe the match. Each PNG is one
presentation update at 1/60 second, including the particles after top-out;
the encoder verifies that every frame reached a silent 1280×720, 60 fps H.264
MP4. It uses CRF 20 and YUV 4:2:0, so the video is compressed rather than an
exact pixel contract. PNG decoding and filtering use one thread each, and
H.264 encoding uses two. The four PNG stills remain the exact frames.

A change under `samples/linesweeper/presentation/` or
`samples/linesweeper/states/`, or a font/text change elsewhere, that changes the
website's imagery regenerates the MP4 and every affected PNG still in the same
commit as the source change. Review every changed still.

Watch the whole clip before keeping a regeneration, including the clear and
top-out effects. Encoding needs FFmpeg only when replacing the checked-in
MP4: `npm ci`, `npm run gate` and CI still need only Node.
To prepare a candidate without replacing the checked-in asset, pass an output
filename as the encoder's second argument, for example
`node website/scripts/encode-footage.mjs out/website-footage/frames out/website-footage/review.mp4`.
The same format and frame-count checks apply. Review that whole candidate
before copying it to `src/assets/footage/linesweeper.mp4`; an encoded candidate
and its selected stills alone do not establish playback acceptance.
`LineSweeperFootage` shares the player across Home and Examples, with an
existing still as its poster, native controls, a download link and a text
description. It neither autoplays nor preloads the video.

**Change the Get Started project files.** Edit them in `src/walkthrough/`. CI's
`consumer` job builds the project they make on the pull request, installs its
release folder and holds it to `src/walkthrough/release-files.txt`, and its
`wasm-consumer` job builds the same project's browser preset and loads its page;
`src/walkthrough/README.md` says what that job does not do, and a change to
one of those steps is followed by hand again before publishing.

## Identity and documentation versions

The visual identity is settled: the amber four-cell L mark with the Labrador
wordmark, neutral light and dark surfaces, and system sans-serif and monospace
type. The mark appears in the header and favicon. Its orange is LineSweeper's
`#f09800`; link text uses the theme's darker or lighter contrast-safe shade.
Actual sample captures and footage supply the imagery. The design uses no
downloaded fonts. Keep `src/assets/mark.svg` and `public/favicon.svg` identical
when changing the mark, and review both themes at desktop and phone widths.

The default build labels every page development documentation and shows its source commit.
A preview with local changes says so, including changes to the website itself.
[The versioning policy](../docs/website-versioning.md) defines complete,
commit-bound snapshots. The owner chose `v0.3.0` as the first snapshot;
`v0.1.0` and `v0.2.0` are not backfilled. Implement and verify versioning before
`v0.3.0` is cut, while keeping the current site as development documentation.
No release date is set. The release index at `/versions/` and the version
selector exist; `published-versions.json` currently lists the published
releases (`v0.3.0`, `v0.4.0` and `v0.5.0`).

The first versioning gate is `npm run --silent snapshot:source -- <tag>`.
It verifies a clean Git checkout at the exact annotated release tag, checks
the package version and tracked lockfile, and emits candidate source metadata
as JSON. It requires `v0.3.0` or later and refuses archive commit overrides.
It does not build a snapshot or add a published release; the
[source-verification policy](../docs/website-versioning.md#release-source-verification)
owns its checks.

`npm run snapshot:build -- <tag>` uses that gate and builds the release's own
checkout under `/versions/<tag>/`, with release labels and commit-bound source
links. It validates the emitted HTML/assets and Pagefind search before writing
candidate metadata to `dist/snapshot/snapshot-build.json`. This flat directory
must be hosted at its recorded prefix. It is disposable output: a development
build replaces `dist/`, so pack a reviewed candidate first. The command
does not deploy, retain published versions or add a release-index entry.
[Candidate-build checks and evidence](../docs/website-versioning.md#candidate-snapshot-builds)
describe the isolated fixture qualification.

`npm run snapshot:pack -- <tag>` verifies the source and candidate again and
writes the release asset to `release-assets/`, which Git ignores; it prints the
entry that would publish it and changes nothing else. `published-versions.json`
is the record of published snapshots: canonical LF text, append-only, never
edited in place. `npm run build` runs `astro build` and then mounts every
listed release from its GitHub release asset under `dist/versions/<tag>/`,
writing `dist/versions/index.json`. With no listed release it makes no network
request; once one is listed the build needs GitHub, or a folder named by
`LABRADOR_SNAPSHOT_CACHE` holding the assets, and fails rather than build a
site without it. [The versioning policy](../docs/website-versioning.md#publishing-a-releases-documentation)
owns the manifest, the checks and the owner's publication procedure.

## Hosting and deployment

Cloudflare Workers Static Assets serves the site at
[https://labradorengine.com/](https://labradorengine.com/). The domain is
purchased, and the owner selected the Workers Paid plan. The launch was
confirmed on 8 October 2026; the public HTTPS homepage and its MP4 were fetched
successfully. This launch check does not repeat the full browser validation
recorded in the plan.

Cloudflare Workers Builds connects to `matt439/Labrador` and deploys `master`.
The dashboard build settings this checkout expects are:

| Setting | Value |
| --- | --- |
| Root directory | `website` |
| Production branch | `master` |
| Build variable | None. Node comes from [`.node-version`](.node-version) in the root directory |
| Build command | `npm ci && npm run gate` |
| Deploy command | `npx wrangler deploy` |
| Preview builds | Off. GitHub's website job already builds every branch and pull request; Cloudflare's per-branch builds ran from the repository root with no build command and failed on every one |

Keep the complete checkout available and build on changes throughout the
repository: the site reads engine headers, design documents, samples and tests
outside `website/`. The build creates `website/dist/`;
[`wrangler.jsonc`](wrangler.jsonc) tells Wrangler to upload that output, serve
it as static files and use the generated 404 page for missing routes. Running
only the deploy command in a fresh checkout does not build the site. Once a
release is listed, the build downloads its snapshot from GitHub; a failed
download or verification fails the build, so nothing deploys and the previous
deployment stays live. This preserves production after a failed build; recovering
from a regression that already deployed is a separate action in the
[preview and recovery procedure](#preview-and-recovery).

The build command names one script, `npm run gate`, which the website workflow
also runs, so a check added to that script in `package.json` reaches
production with no dashboard edit. Cloudflare reads `.node-version` in the
root directory, but its documentation does not say which wins against a
`NODE_VERSION` build variable, so that variable must be absent for the file to
decide. The earlier settings record used
`npm ci && npm run check && npm test && npm run build` with `NODE_VERSION=24`;
that record is not a current dashboard query.

**Approved 2026-11-16 (`SM-30`):** this is reconciliation work with its scope
settled. Read the current settings for this documentation site
before writing, then change only differences from the table: the one gate
command, Node from `.node-version`, and no `NODE_VERSION` override. Retain a
dated result, including an already-correct configuration if no change is
needed. The next normal production build's log must show Node 24 and the
gate before the story closes. No forced deploy is needed for this settings
action; this planning amendment changes no dashboard setting or deployment.

### SM-30 access check, 2026-11-16

The existing Wrangler OAuth session identifies the `labrador` Worker through
`GET /accounts/{account_id}/workers/scripts`. The documented settings read,
`GET /accounts/{account_id}/builds/workers/{worker_tag}`, returns HTTP 403 and
Cloudflare error 10000, `Authentication error`, with that credential.
[Cloudflare's Builds API reference](https://developers.cloudflare.com/workers/ci-cd/builds/api-reference/)
requires a user-scoped token with Workers Builds Configuration access for
these settings; working Worker access alone does not establish it.

The available Edge window is blocked by its browser-settings modal, so the
dashboard was not reached and no UI input was made. Neither the production
build command nor the presence of a `NODE_VERSION` override is verified.
No build setting or deployment was changed, and no new credential was created.

`SM-30` is blocked on an accessible authenticated settings route. Once access
is available, read the configuration before changing only differences from
the table above. Then retain the next normal production build log showing
file-selected Node 24 and `npm run gate`; a forced build is outside this
action, and the story remains open until that log exists.

These build settings live in Cloudflare's dashboard. The separate
`.github/workflows/website.yml` checks, builds and retains an artifact for each pull request;
Cloudflare performs production deployment.

## Preview and recovery

This procedure is for **labradorengine.com**, the `labrador` Worker and this
repository's `website/dist/`. The playable LineSweeper demo on
`mattharding.dev/demo/linesweeper/` belongs to the separate personal-site
repository; its bundle and deployment procedure are not this site's artifact.

### Review the CI artifact before merging

1. Choose the successful `website` workflow run for the proposed change and
   download its `website` artifact. The workflow retains it for **14 days**.
   Record the run and the source revision it built. If the artifact has expired,
   obtain a new successful build and review that artifact before merging.
2. Use a separate review checkout with the source and configuration for that
   run, keeping the whole repository available. Install that checkout's website
   dependencies from its lockfile if needed. Extract the artifact separately,
   find the directory containing its `index.html`, and place only those built
   contents in a fresh, empty `website/dist/` in the review checkout. Use a new
   review folder instead of overlaying an existing dist, preserving existing
   work and build output in the working checkout.
3. From the review checkout's `website/`, run `npm run preview` and open the
   local URL it prints. This serves the downloaded built files. `npm run dev`
   serves a source preview instead; running `npm run build` here would replace
   the artifact being reviewed. Confirm the footer's source revision and
   investigate an unexpected revision or uncommitted-changes marker. A pull
   request artifact describes its workflow checkout, which need not be the
   branch tip alone.
4. Review the changed pages and representative Home, Why, Get Started and API
   reference pages. Follow navigation, internal links and heading anchors, and
   use search. Check light and dark themes, narrow layouts, keyboard navigation
   and visible focus. Review changed images, video playback and download links
   where relevant. Record the artifact/run, revision, pages and observations
   before merging; a successful build alone does not establish these checks.

Cloudflare preview builds and preview URLs remain off. The local artifact review
is the preview before production. The GitHub workflow uploads the artifact;
Cloudflare independently builds and deploys `master` after merging. Keep the
identity and source revision of a known working production deployment before a
new deployment.

### Check production after deployment

Check `https://labradorengine.com/` and the affected routes over HTTPS. Confirm
the footer identifies the intended source revision, then check navigation,
links/anchors, search, changed content and assets. Check an unknown route reaches
the site's 404 page. Confirm canonical links and `sitemap-index.xml` name
`labradorengine.com`; check themes, narrow layouts, keyboard/focus and media when
the change affects them. Check `/versions/` and the version selector, including
listed release snapshots when any are published. Record the actual production
deployment/revision and observations; a local artifact or a successful build is
not that live check.

### Recover from an already deployed regression

Cloudflare keeps the `labrador` Worker's versions. A version holds the Worker's
code, static assets, bindings and compatibility settings, so rolling back to a
version also serves that version's `dist/`. A rollback immediately creates a new
deployment of the chosen version on every route and domain. Only the 100 most
recently published versions can be chosen. Sources:
[Versions and deployments](https://developers.cloudflare.com/workers/versions-and-deployments/),
[Rollbacks](https://developers.cloudflare.com/workers/versions-and-deployments/rollbacks/)
and the [Wrangler `rollback` command](https://developers.cloudflare.com/workers/wrangler/commands/workers/).

1. Identify the bad deployment and its source revision from the live footer,
   and the previous known working version and its source revision. From
   `website/`, `npx wrangler deployments list` and `npx wrangler versions list`
   show the ten most recent of each, with version IDs, times and messages;
   the dashboard's **Deployments** tab shows the same history.
2. Roll back by one of two routes. In the dashboard, open **Workers & Pages**,
   select `labrador`, then **Deployments**; on the known working version,
   select the three-dot menu, then **Rollback**. With Wrangler, signed in by
   `npx wrangler login`, run from `website/`:
   `npx wrangler rollback <VERSION_ID> --message "<reason>"`. Without a version
   ID it rolls back to the version uploaded before the latest; `--message`
   skips the interactive confirmation; outside `website/`, add
   `--name labrador`.
3. Repeat the production checks above against the restored revision and record
   the result. An older footer is expected after a rollback; record which
   revision is intentionally live.
4. Fix or revert the regression on `master`. Workers Builds deploys the next
   `master` commit, which replaces the rolled-back version.

A failed build that leaves the previous deployment serving requests has
prevented replacement, but has not performed this recovery action.

## One host

`labradorengine.com` is the site's only host. `astro.config.ts` names it as
`site`, so every page carries a canonical link to it and the build writes
`sitemap-index.xml`; `wrangler.jsonc` sets `workers_dev` and `preview_urls`
to `false`, so the Worker serves no copy at a `workers.dev` address to compete
with it.
