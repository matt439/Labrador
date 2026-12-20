import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { FIXTURE_ONLY_HEADING, FIXTURE_ONLY_PATH } from './fixture.mjs';
import {
	AFTER_LOAD,
	CANONICAL,
	LOCATION,
	NOTICE,
	OVERFLOW,
	SINCE_LOAD,
	canonicalOf,
	checkTheme,
	fetchText,
	loadAtWidth,
	loadInTheme,
	restoreTheme,
	restoreWindow,
	topFrame,
} from './context.mjs';
import { waitUntil } from './webdriver.mjs';
import {
	CANONICAL_ORIGIN,
	DESKTOP_WINDOW,
	EXPECTED_NOTICE,
	FIXTURE_ONLY,
	LATEST,
	OLDEST,
	SHARED_HEADING,
	SHARED_PAGE,
	THEMES,
	accessibleName,
	versionPath,
} from './checks-shared.mjs';

export async function sharedPage(context) {
	const route = SHARED_PAGE;
	await context.go(`/${route}${SHARED_HEADING}`);
	const title = await context.session.title();
	const order = [LATEST, OLDEST, 'Development', OLDEST, LATEST, 'Development'];
	for (const label of order) {
		const expected = context.abs(`${versionPath(label)}${route}${SHARED_HEADING}`);
		const { location } = await context.switchTo(label, expected);
		const landed = await context.script(`
			return { title: document.title, heading: !!document.getElementById(arguments[0]),
				current: (document.querySelector('[data-version-select] summary strong') || {}).textContent };`, [SHARED_HEADING.slice(1)]);
		context.expect(landed.title === title, `${label}: the title is "${landed.title}", not "${title}".`);
		context.expect(landed.heading, `${label}: the page has no heading ${SHARED_HEADING}.`);
		context.expect(landed.current === label, `${label}: the selector names "${landed.current}".`);
		context.note(`switched to ${label}: ${location.href}`);
	}
}

export async function absentPage(context) {
	// From the fixture-only guide's heading, the versions that have the page
	// keep the page and the heading; the one that lacks it does not.
	const heading = `#${FIXTURE_ONLY_HEADING}`;
	await context.go(`/${FIXTURE_ONLY}${heading}`);
	for (const label of [LATEST, 'Development']) {
		const { location } = await context.switchTo(label, context.abs(`${versionPath(label)}${FIXTURE_ONLY}${heading}`));
		const present = await context.script('return !!document.getElementById(arguments[0]);', [FIXTURE_ONLY_HEADING]);
		context.expect(present, `${label}: the page has no heading ${heading}.`);
		context.note(`from the heading, switched to ${label}: ${location.href}`);
	}
	const fromHeading = await context.openSelector();
	const oldestFromHeading = fromHeading.links.find((candidate) => candidate.label === OLDEST);
	context.expect(oldestFromHeading?.href.startsWith(`${context.abs(`${versionPath(OLDEST)}docs/`)}?`),
		`from the heading, the ${OLDEST} link goes to ${oldestFromHeading?.href}, not its overview.`);

	for (const from of ['Development', LATEST]) {
		const fromPath = `${versionPath(from)}${FIXTURE_ONLY}`;
		await context.go(fromPath);
		const state = await context.openSelector();
		const link = state.links.find((candidate) => candidate.label === OLDEST);
		if (!context.expect(link, `from ${from}: the selector offers no ${OLDEST}.`)) continue;
		const noteText = `This page is not in ${OLDEST}`;
		context.expect(link.note?.visible, `from ${from}: the ${OLDEST} link shows no visible absent-page note.`);
		context.expect(link.text.includes(noteText), `from ${from}: the ${OLDEST} link reads "${link.text}", without "${noteText}".`);
		const element = await context.versionLink(OLDEST);
		const name = await accessibleName(context, element);
		if (name === null) {
			context.note(`from ${from}: the driver cannot compute accessible names; the note is inside the link: ${link.text}`);
		} else {
			context.expect(typeof name === 'string' && name.includes(noteText),
				`from ${from}: the ${OLDEST} link's accessible name is ${JSON.stringify(name)}, without the note.`);
			context.note(`from ${from}: the ${OLDEST} link's accessible name is "${name}"`);
		}
		const overview = context.abs(`${versionPath(OLDEST)}docs/`);
		context.expect(link.href.startsWith(`${overview}?`), `from ${from}: the ${OLDEST} link goes to ${link.href}, not its overview.`);
		await context.follow(element, undefined, { leaving: context.abs(fromPath) });
		const landed = await waitUntil(async () => {
			const location = await context.script(LOCATION);
			return location.search === '' && location.href.startsWith(overview) ? location : null;
		}, { message: `the query to leave the address on ${overview}` }).catch((error) => {
			context.expect(false, `from ${from}: ${error.message}`);
			return null;
		});
		if (landed) context.expect(landed.href === overview, `from ${from}: landed on ${landed.href}, not ${overview}.`);
		const served = canonicalOf((await fetchText(overview)).text);
		const canonical = await context.script(CANONICAL);
		context.expect(canonical === served && served === `${CANONICAL_ORIGIN}${versionPath(OLDEST)}docs/`,
			`from ${from}: the canonical link is ${canonical}; the served page has ${served}.`);
		const expectedNotice = EXPECTED_NOTICE[from];
		const notice = await waitUntil(async () => {
			const current = await context.script(NOTICE);
			return current?.text ? current : null;
		}, { message: 'the arrival notice' }).catch(() => null);
		if (context.expect(notice, `from ${from}: no arrival notice appeared on ${OLDEST}'s overview.`)) {
			context.expect(notice.role === 'status', `from ${from}: the notice's role is ${notice.role}.`);
			context.expect(notice.height > 0, `from ${from}: the notice is not visible.`);
			context.expect(notice.text === expectedNotice, `from ${from}: the notice reads "${notice.text}", not "${expectedNotice}".`);
			context.note(`from ${from}: notice "${notice.text}"`);
		}
		// Back from the overview, which every version has.
		const back = context.abs(`${versionPath(from)}docs/`);
		const { location } = await context.switchTo(from, back);
		const after = await context.script(NOTICE);
		context.expect(!after?.text, `back in ${from}: a notice is shown: "${after?.text}".`);
		context.note(`from ${from}: back to ${location.href}`);
	}
}

export async function noticeAnnounceable(context) {
	const arrival = `${versionPath(OLDEST)}docs/?version-missing=${encodeURIComponent(FIXTURE_ONLY)}&from=development`;
	const served = await fetchText(context.abs(arrival));
	context.expect(served.status === 200, `GET ${arrival} answered ${served.status}.`);
	const element = /<p\b[^>]*\bdata-version-notice\b[^>]*>([\s\S]*?)<\/p>/.exec(served.text);
	if (context.expect(element, 'the served overview has no [data-version-notice] element.')) {
		context.expect(/\brole="status"/.test(element[0]), `the served notice element is ${element[0].slice(0, 160)}, without role="status".`);
		context.expect(element[1] === '', `the served notice is not empty: "${element[1].slice(0, 160)}".`);
		context.note(`served: ${element[0].replace(/>[\s\S]*$/, '>')}, empty`);
	}
	await context.session.navigate(context.abs(arrival));
	const first = await context.script(NOTICE);
	context.note(`when the driver's navigation returned the notice read "${first?.text ?? ''}"`);
	await context.settle();
	const filled = await waitUntil(async () => {
		const current = await context.script(NOTICE);
		return current?.text ? current : null;
	}, { message: 'the notice to be filled' }).catch(() => null);
	const filledAfter = await context.script(SINCE_LOAD);
	const expected = EXPECTED_NOTICE.Development;
	if (context.expect(filled, 'the notice was never filled after load.')) {
		context.expect(filled.text === expected, `the notice reads "${filled.text}", not "${expected}".`);
		context.expect(filled.role === 'status', `the notice's role is ${filled.role}.`);
		context.note(`filled within ${Math.round(filledAfter ?? 0)} ms of the load event`);
	}
	const location = await context.script(LOCATION);
	context.expect(location.search === '', `the address still carries ${location.search}.`);
	// A reload, with the query gone, repeats nothing. The notice is filled a
	// fixed time after the load event, so twice the time it took above, and
	// at least a second, is past any fill this load could have scheduled.
	await context.takePageErrors();
	await context.session.refresh();
	const reloadedAt = await context.settle();
	context.expect(reloadedAt.search === '', `after the reload the address carries ${reloadedAt.search}.`);
	const waited = await context.session.executeAsyncScript(AFTER_LOAD, [Math.max(1_000, 2 * (filledAfter ?? 1_000))]);
	const reloaded = await context.script(NOTICE);
	context.expect(!reloaded?.text, `after a reload the notice reads "${reloaded?.text}".`);
	context.note(`after the reload the notice was still empty ${Math.round(waited)} ms after the load event`);
}

export async function notFound(context) {
	const missing = `${versionPath(OLDEST)}nope/`;
	const href = context.abs(missing);
	const served = await fetchText(href);
	context.expect(served.status === 404, `GET ${missing} answered ${served.status}, not 404.`);
	context.expect(served.text.includes(`Documentation for Labrador ${OLDEST}.`), `the 404 body is not ${OLDEST}'s 404 page.`);
	context.allowed404.push(href);
	await context.go(missing);
	const seen = await context.script(`
		const revision = document.querySelector('.site-revision');
		const heading = document.querySelector('h1');
		return { title: document.title, revision: revision ? revision.innerText.trim() : null, heading: heading ? heading.textContent.trim() : null,
			canonical: (document.querySelector('link[rel="canonical"]') || {}).href || null };`);
	context.expect(seen.title.startsWith('404'), `the page's title is "${seen.title}".`);
	context.expect(seen.revision?.includes(`Documentation for Labrador ${OLDEST}.`), `the page's version line reads "${seen.revision}".`);
	context.expect(seen.canonical === `${CANONICAL_ORIGIN}${versionPath(OLDEST)}404/`, `the page's canonical is ${seen.canonical}.`);
	context.note(`shown: "${seen.heading}"; "${seen.revision}"`);
}

// What a browser without JavaScript gets is the served markup itself.
export async function staticMarkup(context) {
	const selectors = (html) => [...html.matchAll(/<div\b[^>]*\bdata-version-select\b[^>]*>/g)].length;
	const footerLink = (html) => /<p class="site-versions\b[^"]*"[^>]*><a href="\/versions\/" data-version-index\b/.test(html);
	for (const { path: urlPath, label } of [
		{ path: `/${SHARED_PAGE}`, label: 'Development' },
		{ path: `${versionPath(OLDEST)}${SHARED_PAGE}`, label: OLDEST },
		{ path: `${versionPath(LATEST)}${FIXTURE_ONLY}`, label: LATEST },
		{ path: '/versions/', label: 'Development' },
	]) {
		const { status, text } = await fetchText(context.abs(urlPath));
		if (!context.expect(status === 200, `GET ${urlPath} answered ${status}.`)) continue;
		context.expect(selectors(text) === 1, `${urlPath}: the served page has ${selectors(text)} version selectors, not one.`);
		const root = /<div\b[^>]*\bdata-version-select\b[^>]*>([\s\S]*?)<\/details>/.exec(text);
		if (context.expect(root, `${urlPath}: no <details> inside the selector.`)) {
			const summary = /<summary\b[^>]*>([\s\S]*?)<\/summary>/.exec(root[1]);
			const named = summary && /<strong\b[^>]*>([^<]*)<\/strong>/.exec(summary[1]);
			context.expect(named?.[1] === label, `${urlPath}: the served summary names ${named?.[1]}, not ${label}.`);
			const list = /<ul\b[^>]*class="version-choices\b[^"]*"[^>]*>([\s\S]*?)<\/ul>/.exec(root[1]);
			const items = list ? [...list[1].matchAll(/<li\b/g)].length : 0;
			const links = list ? [...list[1].matchAll(/<a\b[^>]*>/g)].map((match) => match[0]) : [];
			context.expect(items === 1 && links.length === 1 && /\bhref="\/versions\/"/.test(links[0]) && /\bdata-version-index\b/.test(links[0]),
				`${urlPath}: the served list has ${items} items and links ${JSON.stringify(links)}, not only the link to /versions/.`);
		}
		context.expect(footerLink(text), `${urlPath}: the footer has no link to /versions/.`);
	}
	// The splash pages have no sidebar, so no selector, but keep the footer link.
	for (const splash of ['/', `${versionPath(OLDEST)}`]) {
		const { status, text } = await fetchText(context.abs(splash));
		if (!context.expect(status === 200, `GET ${splash} answered ${status}.`)) continue;
		context.expect(!/\bid="starlight__sidebar"/.test(text), `${splash}: the splash page has a sidebar.`);
		context.expect(selectors(text) === 0, `${splash}: the splash page has a version selector.`);
		context.expect(footerLink(text), `${splash}: the footer has no link to /versions/.`);
	}
	// The list is not searchable; a documentation page is.
	const list = (await fetchText(context.abs('/versions/'))).text;
	const docs = (await fetchText(context.abs(`/${SHARED_PAGE}`))).text;
	context.expect(!/\bdata-pagefind-body\b/.test(list), '/versions/ is marked for the search index.');
	context.expect(/\bdata-pagefind-body\b/.test(docs), `/${SHARED_PAGE} is not marked for the search index, so the comparison proves nothing.`);
	// A browser shows the list's link as it was served.
	await context.go('/');
	const footer = await context.script(`
		const link = document.querySelector('.site-versions a[href="/versions/"]');
		return link ? { visible: link.getBoundingClientRect().height > 0, text: link.textContent.trim() } : null;`);
	context.expect(footer?.visible, `the home page's footer link to /versions/ is ${JSON.stringify(footer)}.`);
	context.note('served markup: one selector per page with only the /versions/ link; footer links on docs, list and splash pages');
}

// axe-core's WCAG 2.x A and AA rules, run in the page itself. The scan covers
// every state the selector and notice add to a page: the open list with an
// absent page's note, the arrival notice, and the release index with the list
// open, each at a phone's width and at 1440 pixels in both themes. Rules
// beyond A and AA (axe's best practices) are left out: they judge Starlight's
// page structure rather than what versioning adds. The header names
// Starlight's search button by what it shows, "Search Ctrl K", so its label
// is in its name (label-content-name-mismatch). A published snapshot keeps the
// header it was built with, and v0.3.0's predates that, so on a frozen page
// the search button is left out of the scan; every page built from this
// checkout includes it.
const AXE_SOURCE = readFileSync(createRequire(import.meta.url).resolve('axe-core/axe.min.js'), 'utf8');
const AXE_TAGS = ['wcag2a', 'wcag2aa', 'wcag21a', 'wcag21aa', 'wcag22aa'];
const AXE_RUN = `
	const done = arguments[arguments.length - 1];
	window.axe.run(arguments[1] ? { exclude: [['site-search']] } : document, { runOnly: { type: 'tag', values: arguments[0] }, resultTypes: ['violations'] })
		.then((result) => done({
			version: window.axe.version,
			violations: result.violations.map((violation) => ({
				id: violation.id,
				impact: violation.impact,
				nodes: violation.nodes.slice(0, 5).map((node) => ({ target: node.target.join(' '), summary: node.failureSummary })),
			})),
		}), (error) => done({ error: String(error) }));`;

async function axeScan(context, where, { frozen = false } = {}) {
	await context.script(`${AXE_SOURCE}
return typeof window.axe;`);
	const result = await context.session.executeAsyncScript(AXE_RUN, [AXE_TAGS, frozen]);
	if (result.error) throw new Error(`${where}: axe failed: ${result.error}`);
	for (const violation of result.violations) {
		context.expect(false, `${where}: ${violation.id} (${violation.impact}) at ${violation.nodes.map((node) => `${node.target}: ${node.summary}`).join(' | ')}`);
	}
	context.note(`${where}: axe ${result.version}, ${result.violations.length} violations`);
}

export async function accessibilityScan(context) {
	const viewports = [];
	if (context.flags.phone) viewports.push({ width: null, label: 'the device width' });
	else viewports.push({ width: 360, label: '360 px' });
	if (!context.flags.phone && context.flags.setWindowRect) viewports.push({ width: DESKTOP_WINDOW.width, label: '1440 px', desktop: true });
	try {
		for (const theme of THEMES) {
			for (const viewport of viewports) {
				const load = async (urlPath, landsAt) => {
					if (viewport.desktop) {
						await topFrame(context);
						await context.session.setWindowRect({ ...DESKTOP_WINDOW });
						await loadInTheme(context, urlPath, theme, landsAt);
					} else {
						await loadAtWidth(context, viewport.width, urlPath, theme, landsAt);
					}
					checkTheme(context, await context.script(OVERFLOW), theme, `${viewport.label}, ${urlPath}`);
				};
				const at = `${viewport.label}, ${theme}`;

				// The open list, with the absent page's note on v0.3.0.
				await load(`/${FIXTURE_ONLY}`);
				const open = await context.openSelector();
				const missing = open.links.find((link) => link.label === OLDEST);
				context.expect(missing?.note, `${at}: the ${OLDEST} link carries no note to scan.`);
				await axeScan(context, `${at}, ${FIXTURE_ONLY_PATH} with the list open`);

				// The arrival notice, reached through that link's address.
				if (missing?.rawHref) {
					await load(missing.rawHref, missing.rawHref.split('?')[0]);
					await waitUntil(async () => (await context.script(NOTICE))?.text, { message: 'the arrival notice' });
					await axeScan(context, `${at}, ${OLDEST}'s overview with the arrival notice`, { frozen: true });
				} else {
					context.expect(false, `${at}: the ${OLDEST} link has no href to scan.`);
				}

				// The release index with the list open.
				await load('/versions/');
				await context.openSelector();
				await axeScan(context, `${at}, /versions/ with the list open`);
			}
		}
	} finally {
		await topFrame(context).catch(() => {});
		await restoreWindow(context);
		await restoreTheme(context);
	}
}
