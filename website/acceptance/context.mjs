import { DEFAULT_WINDOW, typeOnSimulatorKeyboard } from './browsers.mjs';
import { Keys, WebDriverError, pressKeys, tap, waitUntil } from './webdriver.mjs';

const PHONE_HEIGHT = 800;
const MIN_TARGET_PX = 44;
const MAX_TAB_PRESSES = 250;
// Where taps can be lost (retryLostInput in browsers.mjs): how many times a
// reader taps, and how long each tap but the last is given to take effect.
const LOST_TAP_ATTEMPTS = 3;
const LOST_TAP_WAIT_MS = 6_000;
// How long typed text is given to appear in a field before it is typed again.
const TYPED_TEXT_WAIT_MS = 3_000;

export class Skip extends Error {}

// ---------------------------------------------------------------------------
// Scripts run in the page.

const INSTALL_ERROR_LISTENER = `
	if (!window.__acceptanceErrors) {
		const errors = window.__acceptanceErrors = [];
		addEventListener('error', (event) => {
			const target = event.target && event.target !== window ? event.target : null;
			// Leaving a page cancels the prefetches Astro started on it, and
			// Firefox reports each as a failed load; no reader sees that.
			if (target && target.matches && target.matches('link[rel~="prefetch"]')) return;
			errors.push(target ? 'failed to load ' + (target.src || target.href || target.tagName) : 'error: ' + event.message);
		}, true);
		addEventListener('unhandledrejection', (event) => {
			errors.push('unhandled rejection: ' + String(event.reason && event.reason.message || event.reason));
		});
	}`;

const TAKE_ERRORS = `
	const errors = window.__acceptanceErrors || [];
	return errors.splice(0, errors.length);`;

// Counts the selector's openings. Added after the page's own toggle listener,
// it runs after that listener has rebuilt the list or started loading it, so
// a count above the one read before an opening means that opening's list is
// the one now in the page. Returns the count so far.
const COUNT_OPENINGS = `
	const details = document.querySelector('[data-version-select] details');
	if (!details) return -1;
	if (!details.__acceptanceOpenings) {
		details.__acceptanceOpenings = { count: 0 };
		details.addEventListener('toggle', () => { if (details.open) details.__acceptanceOpenings.count += 1; });
	}
	return details.__acceptanceOpenings.count;`;

export const LOCATION = 'return { href: location.href, search: location.search, hash: location.hash, ready: document.readyState };';

// The selector's state as a reader would perceive it.
const SELECTOR_STATE = `
	const roots = document.querySelectorAll('[data-version-select]');
	const root = roots[0];
	if (!root) return null;
	const details = root.querySelector('details');
	const summary = root.querySelector('summary');
	const list = root.querySelector('.version-choices');
	const current = list.querySelector('.current');
	const status = list.querySelector('.status');
	const height = (element) => element.getBoundingClientRect().height;
	return {
		count: roots.length,
		openings: details.__acceptanceOpenings ? details.__acceptanceOpenings.count : 0,
		open: details.open,
		busy: list.getAttribute('aria-busy') === 'true',
		checking: status ? status.textContent.trim() : null,
		summaryText: summary.textContent.replace(/\\s+/g, ' ').trim(),
		summaryHeight: height(summary),
		current: current && {
			text: current.textContent.trim(),
			tag: current.tagName,
			ariaCurrent: current.getAttribute('aria-current'),
			insideLink: !!current.closest('a'),
		},
		items: [...list.children].map((li) => {
			const content = li.firstElementChild;
			return { tag: content ? content.tagName : null, text: li.innerText.replace(/\\s+/g, ' ').trim(), height: content ? height(content) : 0 };
		}),
		links: [...list.querySelectorAll('a')].map((a) => {
			const note = a.querySelector('.note');
			const style = note && getComputedStyle(note);
			return {
				label: (a.firstElementChild || a).textContent.trim().split(' (')[0],
				text: a.innerText.replace(/\\s+/g, ' ').trim(),
				href: a.href,
				rawHref: a.getAttribute('href'),
				note: note && {
					text: note.textContent.trim(),
					visible: note.getBoundingClientRect().height > 0 && style.visibility === 'visible' && style.display !== 'none',
				},
			};
		}),
	};`;

const VERSION_LINK = `
	const root = document.querySelector('[data-version-select]');
	return [...root.querySelectorAll('.version-choices a')]
		.find((a) => (a.firstElementChild || a).textContent.trim().split(' (')[0] === arguments[0]) || null;`;

export const FOCUS = `
	const root = document.querySelector('[data-version-select]');
	const summary = root.querySelector('summary');
	const stops = [summary, ...root.querySelectorAll('.version-choices a')];
	const active = document.activeElement;
	const style = active ? getComputedStyle(active) : null;
	return {
		index: stops.indexOf(active),
		stops: stops.length,
		inside: root.contains(active),
		open: root.querySelector('details').open,
		tag: active ? active.tagName : null,
		text: active ? (active.textContent || '').replace(/\\s+/g, ' ').trim().slice(0, 60) : null,
		label: active && active.matches('.version-choices a') ? (active.firstElementChild || active).textContent.trim().split(' (')[0] : null,
		focusVisible: active ? active.matches(':focus-visible') : false,
		outlineWidth: style ? parseFloat(style.outlineWidth) || 0 : 0,
		devicePixelRatio,
		outlineStyle: style ? style.outlineStyle : null,
	};`;

export const OVERFLOW = `
	const doc = document.documentElement;
	const pane = document.querySelector('#starlight__sidebar');
	return {
		innerWidth,
		clientWidth: doc.clientWidth,
		scrollWidth: Math.max(doc.scrollWidth, document.body.scrollWidth),
		pane: pane ? { clientWidth: pane.clientWidth, scrollWidth: pane.scrollWidth } : null,
		theme: doc.dataset.theme || null,
	};`;

// Where the selector sits among the sidebar's (or phone menu's) visible parts.
export const SIDEBAR_ORDER = `
	const roots = document.querySelectorAll('[data-version-select]');
	const content = document.querySelector('#starlight__sidebar .sidebar-content');
	const root = roots[0];
	if (!content || !root) return { count: roots.length, inSidebar: false };
	// A link in a collapsed group still has a box in some browsers, so it is
	// shown only outside every closed <details> but that group's summary.
	const shown = (element) => {
		if (element.closest('details:not([open]) > :not(summary)')) return false;
		const r = element.getBoundingClientRect();
		return r.width > 0 && r.height > 0;
	};
	const origin = content.getBoundingClientRect().top;
	const top = (element) => element.getBoundingClientRect().top - origin;
	const others = [...content.querySelectorAll('a, summary, button, select, input')]
		.filter((element) => !root.contains(element)).filter(shown);
	const pages = others.filter((element) => element.matches('a[href]'));
	const below = others.filter((element) => top(element) > top(root));
	const describe = (element) => element.tagName + ' ' + (element.textContent || '').replace(/\\s+/g, ' ').trim().slice(0, 40);
	return {
		count: roots.length,
		inSidebar: content.contains(root),
		selectorTop: Math.round(top(root)),
		pages: pages.length,
		pagesAbove: pages.filter((element) => top(element) < top(root)).length,
		itemsBelow: below.length,
		firstBelow: below[0] ? describe(below[0]) + ' at y=' + Math.round(top(below[0])) : null,
	};`;

export const MENU_OPEN = `
	const pane = document.querySelector('#starlight__sidebar');
	return !!pane && pane.matches(':popover-open');`;

// True when the page shows a menu button and its menu is closed.
const MENU_HIDDEN = `
	const button = document.querySelector('button.sl-menu-button');
	const pane = document.querySelector('#starlight__sidebar');
	if (!button || !pane || pane.matches(':popover-open')) return false;
	const box = button.getBoundingClientRect();
	return box.width > 0 && box.height > 0 && getComputedStyle(button).visibility !== 'hidden';`;

const SCROLL_INTO_VIEW = 'arguments[0].scrollIntoView({ block: "center", inline: "nearest" });';

const CLEAR_SELECTION = `
	const selection = window.getSelection();
	const text = selection ? selection.toString().trim().replace(/\\s+/g, ' ').slice(0, 60) : '';
	if (selection) selection.removeAllRanges();
	return text;
`;

// Brings the element into view with the page scrolled to its top, so far as
// it can be: the page is scrolled only when the element lies below the first
// screen. Returns where the element is and how far the page scrolled.
export const INTO_VIEW_FROM_TOP = `
	const element = arguments[0];
	window.scrollTo(0, 0);
	element.scrollIntoView({ block: 'nearest', inline: 'nearest' });
	const box = element.getBoundingClientRect();
	return {
		y: Math.round(box.top + box.height / 2 + scrollY),
		scrollY,
		height: innerHeight,
		text: (element.textContent || '').replace(/\\s+/g, ' ').trim().slice(0, 40),
	};`;

export const NOTICE = `
	const notice = document.querySelector('[data-version-notice]');
	if (!notice) return null;
	const rect = notice.getBoundingClientRect();
	return { text: notice.textContent, role: notice.getAttribute('role'), height: rect.height };`;

export const CANONICAL = `
	const link = document.querySelector('link[rel="canonical"]');
	return link ? link.getAttribute('href') : null;`;

// The site's theme menu keeps the reader's choice under this key.
const SET_THEME = 'localStorage.setItem("starlight-theme", arguments[0]);';

// How long after the load event the notice was filled, in milliseconds.
export const SINCE_LOAD = `
	const navigation = performance.getEntriesByType('navigation')[0];
	return navigation && navigation.loadEventEnd > 0 ? performance.now() - navigation.loadEventEnd : null;`;

// Resolves once the load event has ended and the given time has passed since.
export const AFTER_LOAD = `
	const done = arguments[arguments.length - 1];
	const wait = () => {
		const navigation = performance.getEntriesByType('navigation')[0];
		if (!navigation || navigation.loadEventEnd === 0) return requestAnimationFrame(wait);
		setTimeout(() => requestAnimationFrame(() => done(performance.now() - navigation.loadEventEnd)),
			Math.max(0, navigation.loadEventEnd + arguments[0] - performance.now()));
	};
	wait();`;

// ---------------------------------------------------------------------------
// The context each check runs in.

export class Context {
	constructor({ session, target, flags, base, blockedBase, heldIndex, log }) {
		this.session = session;
		this.target = target;
		this.flags = flags;
		this.base = base;
		this.blockedBase = blockedBase;
		this.heldIndex = heldIndex;
		this.log = log;
		this.frame = null;
		this.chromeLog = target === 'chrome';
		this.touchInput = false;
		this.reset();
	}

	reset() {
		this.failures = [];
		this.details = [];
		this.pageErrors = [];
		this.allowed404 = [];
	}

	abs(urlPath, base = this.base) {
		return new URL(urlPath, base).href;
	}

	note(text) {
		this.details.push(text);
	}

	// A soft assertion: the check goes on and fails at the end.
	expect(condition, message) {
		if (!condition) this.failures.push(message);
		return Boolean(condition);
	}

	script(source, args = []) {
		return this.session.executeScript(source, args);
	}

	async takePageErrors() {
		try {
			const errors = await this.script(TAKE_ERRORS);
			if (Array.isArray(errors)) this.pageErrors.push(...errors);
		} catch {
			// The page is between documents; its listener went with it.
		}
	}

	async consoleErrors() {
		if (!this.chromeLog) return [];
		const entries = await this.session.send('POST', '/se/log', { type: 'browser' });
		return entries
			.filter((entry) => entry.level === 'SEVERE')
			.filter((entry) => !(entry.source === 'network' && this.allowed404.some((url) => entry.message.includes(url))))
			.map((entry) => `console (${entry.source}): ${entry.message}`);
	}

	async drainConsole() {
		if (this.chromeLog) await this.session.send('POST', '/se/log', { type: 'browser' });
	}

	// Waits until the page has loaded, at expectedHref when one is given or
	// anywhere but leaving when { leaving } names the address being left.
	async settle(expectedHref, { leaving, timeoutMs = 15_000 } = {}) {
		const where = await waitUntil(async () => {
			try {
				const location = await this.script(LOCATION);
				// A frame being replaced can answer null.
				if (!location || location.ready !== 'complete') return null;
				if (expectedHref !== undefined && location.href !== expectedHref) return null;
				if (leaving !== undefined && location.href === leaving) return null;
				return location;
			} catch (error) {
				if (error instanceof WebDriverError && error.code !== 'no such window') return null;
				// Safari answers "no such window" for a frame whose document is
				// being replaced; the frame is entered again and asked again.
				if (error instanceof WebDriverError && this.frame) {
					await this.enterFrame().catch(() => {});
					return null;
				}
				throw error;
			}
		}, { timeoutMs, message: expectedHref ? `the page at ${expectedHref}` : 'the page to load' }).catch(async (error) => {
			const location = await this.script(LOCATION).catch(() => null);
			throw new Error(`${error.message} The page is at ${location?.href ?? 'an unknown address'}.`);
		});
		await this.script(INSTALL_ERROR_LISTENER);
		return where;
	}

	// The phone-width frame that loadAtWidth made, when the session is in it.
	async enterFrame() {
		await this.session.send('POST', '/frame', { id: null });
		const element = await this.session.findElement(this.frame);
		await this.session.send('POST', '/frame', { id: element });
	}

	// On the iOS Simulator a navigation is sometimes never answered; the
	// driver's command times out with the page still where it was, and asking
	// once more loads it.
	async go(urlPath, { base } = {}) {
		await this.takePageErrors();
		const href = this.abs(urlPath, base);
		try {
			await this.session.navigate(href);
		} catch (error) {
			if (!(this.flags.retryLostInput && error instanceof WebDriverError && error.code === 'client timeout')) throw error;
			this.note(`the navigation to ${href} was not answered; it was asked for again`);
			await this.session.navigate(href);
		}
		return this.settle();
	}

	// Chooses a colour theme for this origin and loads the current page again
	// in it.
	async useTheme(theme) {
		await this.script(SET_THEME, [theme]);
		await this.takePageErrors();
		await this.session.refresh();
		await this.settle();
	}

	async selector() {
		return this.script(SELECTOR_STATE);
	}

	// A finger's tap on a phone, and at phone widths where the target has
	// touch. On the iOS Simulator safaridriver's element click does not open
	// Starlight's menu at all, and its touches land where they are asked to
	// only while the page is scrolled to its top (touchAtPagePoint in
	// browsers.mjs), so there the page goes back to its top first and an
	// element below the first screen cannot be tapped. Its touch generator is
	// slow enough that a held finger can become a long press, so its taps
	// lift without a pause.
	async activate(element) {
		if (this.flags.touchAtPagePoint) {
			const place = await this.script(INTO_VIEW_FROM_TOP, [element]);
			if (place.scrollY > 0) {
				throw new Error(`"${place.text}" is ${place.y} px down the page, below its first screen of ${place.height} px, `
					+ `where ${this.target}'s driver places no touch where it is asked to.`);
			}
			await tap(this.session, element, { pauseMs: 0 });
		} else if (this.flags.phone || this.touchInput) {
			await this.script(SCROLL_INTO_VIEW, [element]);
			await tap(this.session, element);
		} else {
			await this.session.click(element);
		}
	}

	// Taps `element` and waits until `done` returns something truthy, which is
	// returned, or false after the wait, which after the last tap is
	// lastWaitMs or waitUntil's default. Where taps can be lost, a tap after
	// which `done` is still false is repeated.
	async tapUntil(element, done, message, lastWaitMs = undefined) {
		const taps = this.flags.retryLostInput ? LOST_TAP_ATTEMPTS : 1;
		for (let tapAt = 1; ; tapAt += 1) {
			await this.activate(element);
			const result = await waitUntil(done, { timeoutMs: tapAt < taps ? LOST_TAP_WAIT_MS : lastWaitMs, message }).catch(() => false);
			if (result || tapAt >= taps) return result;
			const selected = await this.clearLongPress();
			this.note(`tap ${tapAt} did not bring ${message}${selected ? `, and became a long press that selected "${selected}"` : ''}; it was tapped again`);
		}
	}

	// A tap the simulator stretches into a long press selects text instead
	// of activating; while that selection stands, the next tap only dismisses
	// it. Clears any selection and returns its text, or '' when there was none.
	async clearLongPress() {
		return this.script(CLEAR_SELECTION).catch(() => '');
	}

	// Types into a field that has focus: on the target's keyboard where its
	// driver cannot type, otherwise through the driver.
	async type(element, text) {
		if (this.flags.simulatorKeyboard) await typeOnSimulatorKeyboard(text);
		else await this.session.sendKeys(element, text);
	}

	// Types into a field that has focus and waits until the field holds
	// something. The simulator can drop the first text sent to a box it is
	// still focusing; a reader whose text did not appear types it again, and
	// the second text is given waitUntil's default time to arrive.
	async typeAndConfirm(element, text, where) {
		await this.type(element, text);
		const typed = async () => (await this.script('return arguments[0].value;', [element])) === text;
		if (await waitUntil(typed, { timeoutMs: TYPED_TEXT_WAIT_MS, message: 'the typed text' }).catch(() => false)) return;
		this.note(`the first text sent to ${where} did not arrive intact; clearing and sending it again`);
		await this.script("arguments[0].value = ''; arguments[0].dispatchEvent(new Event('input', { bubbles: true }));", [element]);
		await this.type(element, text);
		await waitUntil(typed, { message: `the text typed again into ${where}` });
	}

	// The number of openings so far; pass it to waitForList after opening.
	async countOpenings() {
		const count = await this.script(COUNT_OPENINGS);
		if (count < 0) throw new Error('The page has no version selector.');
		return count;
	}

	// At a phone's width the sidebar, and the selector in it, is the menu
	// behind the header's menu button: a reader opens that first.
	// A tap on the sticky header button of a page scrolled to a heading can
	// miss on iOS, so the reader's way is taken: back to the top, then tap,
	// and tap again if the menu has not opened.
	async revealSidebar() {
		if (!(await this.script(MENU_HIDDEN))) return;
		await this.script('window.scrollTo(0, 0);');
		for (let tapAt = 1; tapAt <= 3; tapAt += 1) {
			const menu = await this.session.findElement('button.sl-menu-button');
			await this.activate(menu);
			const opened = await waitUntil(() => this.script(MENU_OPEN), { timeoutMs: 5_000, message: 'the phone menu to open' }).catch(() => false);
			if (opened) return;
			await this.clearLongPress();
		}
		throw new Error('Three taps of the menu button did not open the phone menu.');
	}

	// Closes the phone menu, which covers the page, before a tap on the page.
	async hideSidebar() {
		if (!(await this.script(MENU_OPEN))) return;
		const menu = await this.session.findElement('button.sl-menu-button');
		const closed = await this.tapUntil(menu, async () => !(await this.script(MENU_OPEN)), 'the phone menu to close');
		if (!closed) throw new Error('Tapping the menu button did not close the phone menu.');
	}

	// Opens the selector by clicking or tapping its summary and waits until
	// the version list is shown, or with { staticOnly } until loading ends.
	// On the iOS Simulator a tap is sometimes lost; a reader whose tap did not
	// open the selector taps it again, but never taps an open one, which
	// would close it.
	async openSelector({ staticOnly = false } = {}) {
		const before = await this.countOpenings();
		await this.revealSidebar();
		const summary = await this.session.findElement('[data-version-select] summary');
		const taps = this.flags.retryLostInput ? LOST_TAP_ATTEMPTS : 1;
		for (let tapAt = 1; ; tapAt += 1) {
			await this.activate(summary);
			try {
				return await this.waitForList({ staticOnly, after: before, timeoutMs: tapAt < taps ? LOST_TAP_WAIT_MS : undefined });
			} catch (error) {
				const state = await this.selector().catch(() => null);
				if (tapAt >= taps || !state || state.open) throw error;
				this.note(`tap ${tapAt} on the selector's summary did not open it; it was tapped again`);
			}
		}
	}

	// Waits for the list that the opening after `after` built: the page builds
	// it again in the toggle event, which replaces any link found before it.
	async waitForList({ staticOnly = false, after, timeoutMs }) {
		const state = await waitUntil(async () => {
			const current = await this.selector();
			if (!current?.open || current.openings <= after || current.busy || current.checking) return null;
			if (!staticOnly && !current.current) return null;
			return current;
		}, { timeoutMs, message: staticOnly ? 'the selector to finish loading' : 'the selector to list the versions' });
		this.expect(state.count === 1, `the page has ${state.count} version selectors, not one.`);
		return state;
	}

	async versionLink(label) {
		const link = await this.script(VERSION_LINK, [label]);
		if (!link) throw new Error(`The selector has no link to ${label}.`);
		return link;
	}

	// Follows a link the way a reader does and waits for the page it opens.
	// Where taps can be lost, a tap after which the page is still where it
	// was is repeated, as a reader would.
	async follow(element, expectedHref, { leaving } = {}) {
		await this.takePageErrors();
		if (!this.flags.retryLostInput) {
			await this.activate(element);
			return this.settle(expectedHref, { leaving });
		}
		const from = (await this.script(LOCATION))?.href;
		for (let tapAt = 1; ; tapAt += 1) {
			await this.activate(element);
			try {
				return await this.settle(expectedHref, { leaving, timeoutMs: tapAt < LOST_TAP_ATTEMPTS ? LOST_TAP_WAIT_MS : undefined });
			} catch (error) {
				const now = await this.script(LOCATION).catch(() => null);
				if (tapAt >= LOST_TAP_ATTEMPTS || !now || now.href !== from) throw error;
				this.note(`tap ${tapAt} on a link left the page at ${from}; it was tapped again`);
			}
		}
	}

	async switchTo(label, expectedHref) {
		const state = await this.openSelector();
		const link = await this.versionLink(label);
		return { state, location: await this.follow(link, expectedHref) };
	}

	// Presses the target's Tab, or with { backward } Shift with it, until the
	// selector's summary has focus.
	async tabToSummary({ backward = false } = {}) {
		const tab = this.flags.tabKey;
		const key = backward ? [Keys.Shift, ...(Array.isArray(tab) ? tab : [tab])] : tab;
		for (let presses = 1; presses <= MAX_TAB_PRESSES; presses += 1) {
			await pressKeys(this.session, key);
			const focus = await this.script(FOCUS);
			if (focus.index === 0) return { presses, focus, key: this.tabName({ backward }) };
		}
		throw new Error(`${MAX_TAB_PRESSES} presses of ${this.tabName({ backward })} never reached the selector's summary.`);
	}

	tabName({ backward = false } = {}) {
		return `${backward ? 'Shift-' : ''}${Array.isArray(this.flags.tabKey) ? 'Option-Tab' : 'Tab'}`;
	}
}

export async function fetchText(url) {
	const response = await fetch(url, { redirect: 'manual', signal: AbortSignal.timeout(15_000) });
	return { status: response.status, text: await response.text() };
}

export function canonicalOf(html) {
	const match = /<link\b[^>]*\brel="canonical"[^>]*>/.exec(html);
	const href = match && /\bhref="([^"]*)"/.exec(match[0]);
	return href ? href[1] : null;
}

// ---------------------------------------------------------------------------
// Viewports. A phone width is the device's own on a phone. A desktop browser
// window cannot be made that narrow (headless Chrome and Firefox stop near
// 500 CSS pixels), so there the page is loaded into an iframe exactly that
// wide, whose document lays out, scrolls and matches media queries at that
// width. The frame is no taller than the host's viewport, so that every
// point of it can be clicked.

export async function topFrame(context) {
	context.frame = null;
	await context.session.send('POST', '/frame', { id: null });
}

// Loads a page in the window itself with the theme chosen before it loads:
// a reload to apply the theme would lose the arrival notice, which shows only
// on the first load.
export async function loadInTheme(context, urlPath, theme, landsAt = urlPath) {
	await topFrame(context);
	await context.go('/404.html');
	await context.script(SET_THEME, [theme]);
	await context.go(urlPath);
	await context.settle(context.abs(landsAt));
}

// landsAt names the address the page settles on when it rewrites its own
// (the arrival notice drops its query); it defaults to urlPath. A null width
// is the window's own.
export async function loadAtWidth(context, width, urlPath, theme, landsAt = urlPath) {
	if (width === null) {
		await loadInTheme(context, urlPath, theme, landsAt);
		return;
	}
	await context.takePageErrors();
	await topFrame(context);
	// The host is a page of the same site, because Chrome refuses to load a
	// loopback page into a frame of about:blank. The frame covers the host,
	// which is left as it loaded, so its own scripts find what they expect.
	await context.session.navigate(context.abs('/404.html'));
	await context.settle();
	await context.script(SET_THEME, [theme]);
	await context.script(`
		const frame = document.createElement('iframe');
		frame.id = 'acceptance-viewport';
		frame.style.cssText = 'position:fixed;top:0;left:0;z-index:2147483647;display:block;border:0;background:white;'
			+ 'width:' + arguments[0] + 'px;height:' + Math.min(arguments[1], innerHeight) + 'px';
		frame.src = arguments[2];
		document.body.append(frame);`, [width, PHONE_HEIGHT, context.abs(urlPath)]);
	context.frame = '#acceptance-viewport';
	await context.enterFrame();
	await context.settle(context.abs(landsAt));
}

export async function restoreWindow(context) {
	await topFrame(context).catch(() => {});
	if (context.flags.setWindowRect) await context.session.setWindowRect({ ...DEFAULT_WINDOW });
}

// Puts the theme back to following the system, on the origin checked.
export async function restoreTheme(context) {
	await context.takePageErrors().catch(() => {});
	await topFrame(context).catch(() => {});
	await context.go('/404.html');
	await context.script(SET_THEME, ['']);
}

export function checkTheme(context, overflow, theme, where) {
	context.expect(overflow.theme === theme, `${where}: the page is in the ${overflow.theme} theme, not ${theme}.`);
}

export function checkOverflow(context, overflow, where) {
	context.expect(overflow.scrollWidth <= overflow.clientWidth,
		`${where}: the page scrolls sideways (scrollWidth ${overflow.scrollWidth} > clientWidth ${overflow.clientWidth}).`);
	if (overflow.pane && overflow.pane.clientWidth > 0) {
		context.expect(overflow.pane.scrollWidth <= overflow.pane.clientWidth,
			`${where}: the sidebar scrolls sideways (scrollWidth ${overflow.pane.scrollWidth} > clientWidth ${overflow.pane.clientWidth}).`);
	}
}

export function checkTargets(context, state, where) {
	context.expect(state.summaryHeight >= MIN_TARGET_PX,
		`${where}: the selector's summary is ${state.summaryHeight.toFixed(1)} px tall, below ${MIN_TARGET_PX}.`);
	for (const item of state.items) {
		context.expect(item.height >= MIN_TARGET_PX,
			`${where}: the version item "${item.text}" is ${item.height.toFixed(1)} px tall, below ${MIN_TARGET_PX}.`);
	}
}

// Once per page, in the sidebar (which is also the phone menu), after every
// page link and with nothing below it.
export function checkSelectorPlacement(context, order, where, place) {
	context.expect(order.count === 1, `${where}: the page has ${order.count} version selectors, not one.`);
	if (!context.expect(order.inSidebar, `${where}: the selector is not inside the ${place}.`)) return;
	context.expect(order.pages > 0 && order.pagesAbove === order.pages,
		`${where}: the selector at y=${order.selectorTop} does not follow the ${place}'s pages: ${order.pagesAbove} of ${order.pages} page links are above it.`);
	context.expect(order.itemsBelow === 0,
		`${where}: the selector at y=${order.selectorTop} is not last in the ${place}: ${order.itemsBelow} items follow it, the first being ${order.firstBelow}.`);
}
