import { pressReturnOnSimulatorKeyboard } from './browsers.mjs';
import { FIXTURE_ONLY_PATH } from './fixture.mjs';
import { INTO_VIEW_FROM_TOP, Skip, fetchText } from './context.mjs';
import { INDEX_PATH } from './proxy.mjs';
import { Keys, pressKeys, waitUntil } from './webdriver.mjs';
import {
	ERRATUM_TITLE,
	FIXTURE_ONLY,
	FIXTURE_ONLY_TITLE,
	LATEST,
	OLDEST,
	RELEASES,
	SHARED_PAGE,
	SHARED_TITLE,
	versionPath,
} from './checks-shared.mjs';

const RELEASE_CARDS = `
	const text = (element) => element ? element.textContent.replace(/\\s+/g, ' ').trim() : null;
	return [...document.querySelectorAll('.version-list > .version-card')].map((card) => {
		const paragraphs = [...card.querySelectorAll('.version-commit')];
		const commit = paragraphs.find((p) => /^(Commit|Built from)/.test(text(p)));
		const archive = paragraphs.find((p) => /^Archive/.test(text(p)));
		const codes = archive ? archive.querySelectorAll('code') : [];
		return {
			id: card.querySelector('h2').id,
			heading: text(card.querySelector('h2')),
			facts: text(card.querySelector('.version-facts')),
			badges: [...card.querySelectorAll('.version-badge')].map((badge) => ({ text: text(badge), visible: badge.getBoundingClientRect().height > 0 })),
			links: [...card.querySelectorAll('.version-links a')].map((a) => ({ text: text(a), href: a.getAttribute('href') })),
			commit: commit && commit.querySelector('a') && { text: text(commit.querySelector('a')), href: commit.querySelector('a').getAttribute('href') },
			archive: archive && { name: text(archive.querySelector('a')), href: archive.querySelector('a').getAttribute('href'), sha256: text(codes[codes.length - 1]) },
			errata: [...card.querySelectorAll('.version-errata li')].map((li) => ({ text: text(li), href: li.querySelector('a') && li.querySelector('a').getAttribute('href') })),
		};
	});`;

export async function releaseIndex(context) {
	const page = context.abs('/versions/');
	const served = await fetchText(page);
	context.expect(served.status === 200, `GET /versions/ answered ${served.status}.`);
	const servedOrder = [...served.text.matchAll(/<h2 id="([^"]+)"/g)].map((match) => match[1]).filter((id) => id !== 'starlight__on-this-page');
	const expectedOrder = ['development', ...RELEASES];
	context.expect(servedOrder.join() === expectedOrder.join(), `the served list's headings are ${servedOrder.join()}, expected ${expectedOrder.join()}.`);
	const index = JSON.parse((await fetchText(context.abs(INDEX_PATH))).text);
	const entries = new Map(index.versions.map((version) => [version.label, version]));
	await context.go('/versions/');
	const cards = await context.script(RELEASE_CARDS);
	context.expect(cards.map((card) => card.heading).join() === ['Development', ...RELEASES].join(),
		`the page lists ${cards.map((card) => card.heading).join()}, expected Development, ${RELEASES.join(', ')}.`);
	for (const card of cards) {
		const entry = entries.get(card.heading);
		if (!context.expect(entry, `${card.heading}: /versions/index.json has no such version.`)) continue;
		const where = card.heading;
		const fullCommit = /^[0-9a-f]{40}$/;
		context.expect(card.commit && card.commit.text === entry.commit && fullCommit.test(card.commit.text)
			&& card.commit.href.endsWith(`/commit/${entry.commit}`),
		`${where}: the commit is ${JSON.stringify(card.commit)}, expected the full ${entry.commit} linking to it.`);
		const docs = `${versionPath(card.heading)}docs/`;
		if (card.heading === 'Development') {
			context.expect(card.links.length === 1 && card.links[0].text === 'Documentation for Development' && card.links[0].href === docs,
				`${where}: links ${JSON.stringify(card.links)}, expected only "Documentation for Development" to ${docs}.`);
			context.expect(card.badges.length === 0 && !card.archive, `${where}: shows a badge or an archive.`);
			context.note(`Development: built from ${card.commit?.text}`);
			continue;
		}
		const tag = card.heading;
		context.expect(entry.latest ? card.badges.length === 1 && card.badges[0].text === 'Latest release' && card.badges[0].visible : card.badges.length === 0,
			`${where}: badges ${JSON.stringify(card.badges)}${entry.latest ? ', expected a visible "Latest release"' : ', expected none'}.`);
		context.expect(card.heading !== LATEST || entry.latest, `${LATEST} is not the latest release in /versions/index.json.`);
		context.expect(card.facts.includes(`Published ${entry.published};`) && /source of \d{4}-\d{2}-\d{2}\./.test(card.facts),
			`${where}: the dates read "${card.facts}", expected "Published ${entry.published}; source of <date>."`);
		const expectedLinks = [
			{ text: `Documentation for ${tag}`, href: docs },
			{ text: `Home page of ${tag}`, href: entry.path },
			{ text: `Source at ${tag}`, suffix: `/tree/${tag}` },
		];
		context.expect(card.links.length === expectedLinks.length
			&& expectedLinks.every((expected, at) => card.links[at].text === expected.text
				&& (expected.href ? card.links[at].href === expected.href : card.links[at].href.endsWith(expected.suffix))),
		`${where}: links ${JSON.stringify(card.links)}, expected ${JSON.stringify(expectedLinks)}.`);
		const asset = `labrador-docs-${tag}.tar.gz`;
		context.expect(card.archive && card.archive.name === asset && card.archive.href.endsWith(`/releases/download/${tag}/${asset}`)
			&& card.archive.sha256 === entry.sha256 && /^[0-9a-f]{64}$/.test(card.archive.sha256),
		`${where}: the archive is ${JSON.stringify(card.archive)}, expected ${asset} with SHA-256 ${entry.sha256}.`);
		const errata = card.heading === OLDEST || card.heading === 'v0.4.0' ? 1 : 0;
		context.expect(card.errata.length === errata, `${where}: ${card.errata.length} errata, expected ${errata}.`);
		if (card.heading === OLDEST && card.errata[0]) {
			context.expect(card.errata[0].href === FIXTURE_ONLY_PATH, `${OLDEST}'s erratum links to ${card.errata[0].href}.`);
			context.expect(/^\d{4}-\d{2}-\d{2}: /.test(card.errata[0].text) && card.errata[0].text.includes(ERRATUM_TITLE),
				`${OLDEST}'s erratum reads "${card.errata[0].text}", expected a date and "${ERRATUM_TITLE}".`);
			context.note(`${OLDEST} erratum: ${card.errata[0].text}`);
		}
		if (card.heading === 'v0.4.0' && card.errata[0]) {
			context.expect(card.errata[0].text.includes(`(the v0.4.0 page it corrects)`),
				`v0.4.0's erratum reads "${card.errata[0].text}", expected "(the v0.4.0 page it corrects)".`);
			context.note(`v0.4.0 erratum: ${card.errata[0].text}`);
		}
		context.note(`${tag}: ${card.facts} commit ${card.commit?.text}; ${card.archive?.name} ${card.archive?.sha256}`);
	}
	for (const label of ['Development', ...RELEASES]) {
		const docs = `${versionPath(label)}docs/`;
		const { status } = await fetchText(context.abs(docs));
		context.expect(status === 200, `GET ${docs} answered ${status}.`);
	}
	// The selector on the list, which belongs to no version, opens each
	// release's overview without reporting anything missing.
	const state = await context.openSelector();
	for (const label of RELEASES) {
		const link = state.links.find((candidate) => candidate.label === label);
		context.expect(link && link.rawHref === `${versionPath(label)}docs/` && !link.note,
			`the selector on /versions/ offers ${label} as ${JSON.stringify(link)}.`);
	}
	const docsLink = await context.script(`
		return [...document.querySelectorAll('.version-card')].find((card) => card.querySelector('h2').id === arguments[0])
			.querySelector('.version-links a');`, [OLDEST]);
	await context.hideSidebar();
	// Where the driver cannot touch below the first screen (touchAtPagePoint
	// in browsers.mjs, a WebKit bug), a link down there is not followed: its
	// address and target were checked above, and the tap waits for WebKit's
	// fix. Remove this when the driver touches where it is asked to.
	if (context.flags.touchAtPagePoint) {
		const place = await context.script(INTO_VIEW_FROM_TOP, [docsLink]);
		if (place.scrollY > 0) {
			context.note(`SKIPPED following ${OLDEST}'s documentation link: it is ${place.y} px down the page, below the first screen of `
				+ `${place.height} px, where ${context.target}'s driver places no touch where it is asked to (WebKit bug)`);
			return;
		}
	}
	const location = await context.follow(docsLink, context.abs(`${versionPath(OLDEST)}docs/`));
	context.note(`followed ${OLDEST}'s documentation link to ${location.href}`);
}

// Opens the search box on the current page and returns its input, ready for
// typing.
async function openSearch(context) {
	const button = await context.session.findElement('site-search button[data-open-modal]');
	await waitUntil(async () => !(await context.session.elementProperty(button, 'disabled')), { message: 'search to be enabled' });
	const input = await context.tapUntil(button, async () => {
		const found = await context.session.findElements('site-search dialog[open] .pagefind-ui__search-input');
		return found[0] ?? null;
	}, 'the search box', 15_000);
	if (!input) throw new Error('The search button did not open the search box.');
	// On a phone a reader taps the box before typing into it, and taps again
	// if the box did not take focus: text typed then would go elsewhere.
	if (context.flags.phone) {
		const focused = await context.tapUntil(input, () => context.script('return document.activeElement === arguments[0];', [input]),
			'the search box to take focus', 5_000);
		if (!focused) throw new Error('Tapping the search box did not give it focus.');
	}
	return input;
}

// Searches a version's site through its search box and returns every result,
// loading more until all are shown.
async function search(context, label, query) {
	await context.go(`${versionPath(label)}docs/`);
	const input = await openSearch(context);
	await context.typeAndConfirm(input, query, `the search box on ${label}`);
	const read = () => context.script(`
		const dialog = document.querySelector('site-search dialog');
		const message = dialog.querySelector('.pagefind-ui__message');
		const more = dialog.querySelector('.pagefind-ui__button');
		const links = [...dialog.querySelectorAll('.pagefind-ui__result-link')];
		return {
			message: message ? message.textContent.trim() : '',
			typed: dialog.querySelector('.pagefind-ui__search-input')?.value ?? null,
			more: !!more,
			pages: dialog.querySelectorAll('li.pagefind-ui__result').length,
			links: links.map((a) => ({ href: a.href, text: a.textContent.trim() })),
		};`);
	let last = null;
	let results = await waitUntil(async () => {
		const found = await read();
		last = found;
		if (!found.message.includes(query)) return null;
		if (/^No results/.test(found.message)) return { ...found, count: 0 };
		const count = /^(\d+) results?/.exec(found.message);
		return count && found.links.length > 0 ? { ...found, count: Number(count[1]) } : null;
	}, { timeoutMs: 15_000, message: `search results for "${query}" on ${label}` }).catch((error) => {
		throw new Error(`${error.message} The box held ${JSON.stringify(last?.typed)} and the message read ${JSON.stringify(last?.message)}.`);
	});
	// Each result is a page. The box shows five at a time behind "Load more
	// results", which loses presses while a page of results is arriving, so
	// every result's address is read instead from the Pagefind module the box
	// itself loaded: the same index, so "only this version's pages" covers all
	// of them, not just the first five.
	const index = await context.session.executeAsyncScript(`
		const done = arguments[arguments.length - 1];
		(async () => {
			const pagefind = await import(arguments[0]);
			const found = await pagefind.search(arguments[1]);
			const pages = await Promise.all(found.results.map((result) => result.data()));
			return pages.map((page) => new URL(page.url, location.href).href);
		})().then((urls) => done({ urls }), (error) => done({ error: String(error) }));`,
	[context.abs(`${versionPath(label)}pagefind/pagefind.js`), query]);
	if (index.error) throw new Error(`Pagefind's module on ${label} could not search "${query}": ${index.error}`);
	results = { ...results, all: index.urls };
	await pressKeys(context.session, Keys.Escape).catch(() => {});
	return results;
}

export async function searchPerVersion(context) {
	for (const label of [OLDEST, LATEST, 'Development']) {
		const prefix = context.abs(versionPath(label));
		const inVersion = (link) => link.href.startsWith(prefix)
			&& !(label === 'Development' && link.href.startsWith(context.abs('/versions/')));
		const describe = (results) => `"${results.message}"; ${results.links.map((link) => `"${link.text}" ${link.href}`).join(', ')}`;

		// A page every version has: something is found, and only this version's.
		const shared = await search(context, label, SHARED_TITLE);
		context.expect(shared.count > 0, `${label}: search for "${SHARED_TITLE}" found nothing.`);
		context.expect(shared.all.length === shared.count, `${label}: the index gave ${shared.all.length} results, the box said ${shared.count}.`);
		// Every result, not only those the box shows: it fills its rows as
		// each page's data arrives, so the first rows shown need not be the
		// best matches yet.
		context.expect(shared.all.some((href) => href.split('#')[0] === `${prefix}${SHARED_PAGE}`),
			`${label}: search for "${SHARED_TITLE}" did not find ${prefix}${SHARED_PAGE}.`);
		const outside = [...shared.links, ...shared.all.map((href) => ({ href }))].filter((link) => !inVersion(link));
		context.expect(outside.length === 0, `${label}: results outside the version: ${outside.map((link) => link.href).join(', ')}.`);
		context.note(`${label}, "${SHARED_TITLE}": ${describe(shared)}`);

		// The page only some versions have.
		const only = await search(context, label, FIXTURE_ONLY_TITLE);
		const page = `${prefix}${FIXTURE_ONLY}`;
		const hit = only.all.includes(page);
		const onlyOutside = [...only.links, ...only.all.map((href) => ({ href }))].filter((link) => !inVersion(link));
		context.expect(onlyOutside.length === 0, `${label}: results outside the version: ${onlyOutside.map((link) => link.href).join(', ')}.`);
		if (label === OLDEST) {
			context.expect(!hit && !only.links.some((link) => link.text.startsWith(FIXTURE_ONLY_TITLE)),
				`${label}: search found the fixture-only guide, which ${label} lacks.`);
		} else {
			context.expect(hit, `${label}: search for "${FIXTURE_ONLY_TITLE}" did not find ${page}.`);
		}
		context.note(`${label}, "${FIXTURE_ONLY_TITLE}": ${describe(only)}`);
	}
	// /versions/ is not searchable: its erratum's title, which appears on no
	// other page, finds nothing there.
	const erratum = await search(context, 'Development', ERRATUM_TITLE);
	const listed = erratum.links.filter((link) => link.href.startsWith(context.abs('/versions/')));
	context.expect(listed.length === 0, `search found the release list: ${listed.map((link) => link.href).join(', ')}.`);
	context.note(`Development, "${ERRATUM_TITLE}": "${erratum.message}"`);
}

// Pressing Return, or Go on a phone's keyboard, in the search box keeps the
// reader on the page they searched from, whether the box is empty or holds a
// query. The search form must not submit anywhere: iOS Safari followed the
// form's former action, javascript:void(0), to an empty page (SITE#4), so the
// action is also read. A phone's keyboard is the Simulator's hardware keyboard.
const SEARCH_FORM = `
	const form = document.querySelector('site-search .pagefind-ui__form');
	const dialog = document.querySelector('site-search dialog');
	return {
		href: location.href,
		heading: document.querySelector('main h1')?.textContent.trim() ?? null,
		action: form ? form.getAttribute('action') : null,
		method: form ? form.getAttribute('method') : null,
		open: Boolean(dialog && dialog.open),
		typed: dialog?.querySelector('.pagefind-ui__search-input')?.value ?? null,
	};`;
const SEARCH_SUBMIT_WATCH_MS = 3_000;

export async function searchSubmission(context) {
	if (!context.flags.keyboard && !context.flags.simulatorKeyboard) {
		throw new Skip(`${context.target} delivers no Return key to the page`);
	}
	const page = `${versionPath('Development')}docs/`;
	for (const query of ['', SHARED_TITLE]) {
		const described = query ? `"${query}"` : 'an empty box';
		await context.go(page);
		const input = await openSearch(context);
		if (query) await context.typeAndConfirm(input, query, 'the search box');
		const before = await context.script(SEARCH_FORM);
		context.expect(before.action === null || !/^\s*javascript:/i.test(before.action),
			`the search form's action is ${JSON.stringify(before.action)}, which a phone's Go can follow to an empty page.`);
		if (context.flags.simulatorKeyboard) await pressReturnOnSimulatorKeyboard();
		else await pressKeys(context.session, Keys.Enter);
		// Nothing should happen, so the page is watched for a while instead.
		const deadline = Date.now() + SEARCH_SUBMIT_WATCH_MS;
		let after = before;
		while (Date.now() < deadline) {
			await new Promise((resolve) => setTimeout(resolve, 200));
			after = await context.script(SEARCH_FORM).catch((error) => ({ href: `unreadable (${error.message})` }));
			if (after.href !== before.href || after.heading !== before.heading) break;
		}
		context.expect(after.href === before.href, `Return in ${described} left ${before.href} for ${after.href}.`);
		context.expect(after.heading === before.heading && Boolean(before.heading),
			`Return in ${described} changed the page's heading from ${JSON.stringify(before.heading)} to ${JSON.stringify(after.heading)}.`);
		context.note(`${described}: form action ${JSON.stringify(before.action)}, method ${JSON.stringify(before.method)}; `
			+ `after Return still at ${after.href}, search ${after.open ? 'open' : 'closed'}, box ${JSON.stringify(after.typed)}`);
		await pressKeys(context.session, Keys.Escape).catch(() => {});
	}
}

export async function indexUnavailable(context) {
	const index = context.abs(INDEX_PATH, context.blockedBase);
	const { status } = await fetchText(index);
	context.expect(status === 404, `the blocking proxy answered ${status} for ${INDEX_PATH}.`);
	context.allowed404.push(index);
	await context.go(`/${SHARED_PAGE}`, { base: context.blockedBase });
	for (const attempt of ['first', 'second']) {
		const state = await context.openSelector({ staticOnly: true });
		context.expect(state.summaryText.includes('Development'), `${attempt} opening: the summary reads "${state.summaryText}".`);
		context.expect(state.links.length === 1 && state.links[0].rawHref === '/versions/' && state.links[0].text === 'All documentation versions',
			`${attempt} opening: the list is ${JSON.stringify(state.links)}, not the static link to /versions/.`);
		context.expect(state.items.length === 1, `${attempt} opening: the list has ${state.items.length} items.`);
		const summary = await context.session.findElement('[data-version-select] summary');
		const closed = await context.tapUntil(summary, async () => !(await context.selector()).open, 'the selector to close');
		if (!closed) throw new Error('Tapping the selector summary did not close the selector.');
	}
	await context.openSelector({ staticOnly: true });
	const link = await context.session.findElement('[data-version-select] .version-choices a');
	await context.follow(link, context.abs('/versions/', context.blockedBase));
	context.note('the static link to /versions/ stayed and was followed');
}

// While the index is on its way the list says so and reports itself busy.
export async function indexLoading(context) {
	context.heldIndex.reset();
	try {
		await context.go(`/${SHARED_PAGE}`, { base: context.heldIndex.url });
		const before = await context.countOpenings();
		await context.revealSidebar();
		const summary = await context.session.findElement('[data-version-select] summary');
		const loading = await context.tapUntil(summary, async () => {
			const state = await context.selector();
			return state?.open && state.openings > before && state.checking ? state : null;
		}, 'the list to show that it is checking versions');
		if (context.expect(loading, 'the list never showed that it was checking versions.')) {
			context.expect(loading.busy, 'the list showing "Checking versions" is not aria-busy="true".');
			context.expect(loading.checking === 'Checking versions…', `the status reads "${loading.checking}".`);
			context.expect(loading.open, 'the summary does not report the list as expanded.');
			context.note(`while the index was held: "${loading.checking}", aria-busy ${loading.busy}`);
		}
		context.expect(context.heldIndex.held() > 0, 'no request for the index reached the proxy.');
		context.heldIndex.release();
		const state = await context.waitForList({ after: before });
		context.expect(!state.busy && !state.checking && state.links.length === RELEASES.length + 1,
			`after the index arrived the list is ${JSON.stringify({ busy: state.busy, checking: state.checking, links: state.links.length })}.`);
		context.note(`after release: ${state.items.map((item) => item.text).join(' | ')}`);
	} finally {
		context.heldIndex.release();
	}
}
