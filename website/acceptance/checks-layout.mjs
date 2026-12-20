import {
	FOCUS,
	MENU_OPEN,
	OVERFLOW,
	SIDEBAR_ORDER,
	Skip,
	checkOverflow,
	checkSelectorPlacement,
	checkTargets,
	checkTheme,
	loadAtWidth,
	restoreTheme,
} from './context.mjs';
import { Keys, pressKeys } from './webdriver.mjs';
import {
	DESKTOP_WINDOW,
	FIXTURE_ONLY,
	LATEST,
	MIN_OUTLINE_PX,
	OLDEST,
	PHONE_WIDTHS,
	SHARED_HEADING,
	SHARED_PAGE,
	THEMES,
	versionPath,
} from './checks-shared.mjs';

export async function keyboard(context) {
	if (!context.flags.keyboard) throw new Skip(`${context.target} delivers no hardware key actions to the page`);
	const tab = context.flags.tabKey;
	await context.go(`/${SHARED_PAGE}`);
	const reached = await context.tabToSummary();
	context.note(`${context.tabName()} reached the summary after ${reached.presses} presses`);
	// A browser draws a line in whole device pixels and reports the width it
	// drew, so at a fractional device pixel ratio 2 CSS pixels become the
	// whole device pixels below them: 1.83px at 1.09. The comparison is in
	// device pixels.
	const outline = (focus, what) => {
		const drawn = Math.round(focus.outlineWidth * focus.devicePixelRatio * 100) / 100;
		const needed = Math.floor(MIN_OUTLINE_PX * focus.devicePixelRatio);
		context.expect(focus.outlineStyle !== 'none' && drawn >= needed,
			`${what}: the focus outline is ${focus.outlineWidth}px ${focus.outlineStyle} at device pixel ratio ${focus.devicePixelRatio}, `
			+ `${drawn} device pixels where ${MIN_OUTLINE_PX}px needs ${needed}.`);
		context.note(`${what}: focus outline ${focus.outlineWidth}px ${focus.outlineStyle} at device pixel ratio ${focus.devicePixelRatio}`);
	};
	outline(reached.focus, 'the summary');
	context.expect(reached.focus.focusVisible, `the summary reached by ${context.tabName()} does not match :focus-visible.`);

	let before = await context.countOpenings();
	await pressKeys(context.session, Keys.Space);
	const state = await context.waitForList({ after: before }).catch(() => null);
	context.expect(state, 'Space did not open the selector.');
	await pressKeys(context.session, Keys.Escape);
	let focus = await context.script(FOCUS);
	context.expect(!focus.open && focus.index === 0, `after Escape the list is ${focus.open ? 'open' : 'closed'} and focus is on ${focus.tag} "${focus.text}".`);

	before = await context.countOpenings();
	await pressKeys(context.session, Keys.Enter);
	const opened = await context.waitForList({ after: before }).catch(() => null);
	if (!context.expect(opened, 'Enter did not open the selector.')) return;
	context.expect(opened.current?.text.startsWith('Development') && opened.current.ariaCurrent === 'page'
		&& opened.current.tag === 'SPAN' && !opened.current.insideLink,
	`the current version is ${JSON.stringify(opened.current)}, not plain text marked aria-current="page".`);
	context.expect(!opened.links.some((link) => link.label === 'Development'), 'the current version is also a link.');

	const stops = (await context.script(FOCUS)).stops;
	const down = [];
	for (let press = 0; press < stops; press += 1) {
		await pressKeys(context.session, Keys.ArrowDown);
		down.push(await context.script(FOCUS));
	}
	const expectedDown = [...Array(stops - 1).keys()].map((index) => index + 1).concat([stops - 1]);
	context.expect(down.map((entry) => entry.index).join() === expectedDown.join(),
		`ArrowDown moved focus through stops ${down.map((entry) => entry.index).join()}, expected ${expectedDown.join()}.`);
	outline(down[0], `the link "${down[0].text}"`);
	const up = [];
	for (let press = 0; press < stops; press += 1) {
		await pressKeys(context.session, Keys.ArrowUp);
		up.push((await context.script(FOCUS)).index);
	}
	const expectedUp = [...Array(stops - 1).keys()].map((index) => stops - 2 - index).concat([0]);
	context.expect(up.join() === expectedUp.join(), `ArrowUp moved focus through stops ${up.join()}, expected ${expectedUp.join()}.`);
	context.note(`${stops} stops; ArrowDown ${down.map((entry) => entry.index).join()}; ArrowUp ${up.join()}`);

	await pressKeys(context.session, Keys.Escape);
	focus = await context.script(FOCUS);
	context.expect(!focus.open && focus.index === 0, `after Escape from a link the list is ${focus.open ? 'open' : 'closed'} and focus is on ${focus.tag} "${focus.text}".`);

	before = await context.countOpenings();
	await pressKeys(context.session, Keys.Enter);
	if (!context.expect(await context.waitForList({ after: before }).catch(() => null), 'Enter did not reopen the selector.')) return;
	let left = null;
	for (let press = 0; press <= stops && !left; press += 1) {
		await pressKeys(context.session, tab);
		focus = await context.script(FOCUS);
		if (!focus.inside) left = focus;
		else context.expect(focus.open, `${context.tabName()} within the list closed it at ${focus.tag} "${focus.text}".`);
	}
	if (context.expect(left, `${context.tabName()} never left the selector.`)) {
		context.expect(!left.open, `focus left for ${left.tag} "${left.text}" but the list stayed open.`);
	}
}

// Qualification's "switched through all three versions in both directions
// with Tab, Enter and the arrow keys alone": no click anywhere.
export async function keyboardSwitching(context) {
	if (!context.flags.keyboard) throw new Skip(`${context.target} delivers no hardware key actions to the page`);
	const route = SHARED_PAGE;
	await context.go(`/${route}${SHARED_HEADING}`);
	const order = [LATEST, OLDEST, 'Development', OLDEST, LATEST, 'Development'];
	// A page opened at a heading starts keyboard focus at that heading, after
	// the sidebar, so a reader goes back to the selector with Shift-Tab.
	// Going forward instead leaves the page for the browser's own controls,
	// where a window without focus ignores Enter on the summary.
	for (const label of order) {
		const { presses, key } = await context.tabToSummary({ backward: true });
		const before = await context.countOpenings();
		await pressKeys(context.session, Keys.Enter);
		const state = await context.waitForList({ after: before });
		let focus = null;
		for (let press = 0; press < state.links.length && focus?.label !== label; press += 1) {
			await pressKeys(context.session, Keys.ArrowDown);
			focus = await context.script(FOCUS);
		}
		if (focus?.label !== label) throw new Error(`ArrowDown never reached the ${label} link; focus is on ${focus?.tag} "${focus?.text}".`);
		const expected = context.abs(`${versionPath(label)}${route}${SHARED_HEADING}`);
		await context.takePageErrors();
		await pressKeys(context.session, Keys.Enter);
		const location = await context.settle(expected);
		const landed = await context.script(`
			return { heading: !!document.getElementById(arguments[0]),
				current: (document.querySelector('[data-version-select] summary strong') || {}).textContent };`, [SHARED_HEADING.slice(1)]);
		context.expect(landed.heading, `${label}: the page has no heading ${SHARED_HEADING}.`);
		context.expect(landed.current === label, `${label}: the selector names "${landed.current}".`);
		context.note(`${presses} × ${key}, Enter, ArrowDown to ${label}, Enter: ${location.href}`);
	}
}

export async function phoneLayout(context) {
	const viewports = [];
	if (context.flags.phone) {
		viewports.push({ width: null, label: 'the device width' });
	} else {
		for (const width of PHONE_WIDTHS) viewports.push({ width, label: `${width} px` });
	}
	const pages = [
		{ path: `/${FIXTURE_ONLY}`, name: 'Development', choose: LATEST, lands: `${versionPath(LATEST)}${FIXTURE_ONLY}` },
		{ path: `${versionPath(OLDEST)}${SHARED_PAGE}`, name: OLDEST, choose: 'Development', lands: `/${SHARED_PAGE}` },
	];
	// A finger, where the target has one, rather than a mouse.
	context.touchInput = context.flags.touch;
	try {
		for (const theme of THEMES) {
			for (const viewport of viewports) {
				for (const page of pages) {
					const where = `${viewport.label}, ${theme}, ${page.name} ${page.path}`;
					await loadAtWidth(context, viewport.width, page.path, theme);
					let overflow = await context.script(OVERFLOW);
					if (viewport.width !== null) {
						context.expect(overflow.innerWidth === viewport.width, `${where}: the viewport is ${overflow.innerWidth} px wide.`);
					} else {
						viewport.label = `the device width (${overflow.innerWidth} px)`;
					}
					checkTheme(context, overflow, theme, where);
					checkOverflow(context, overflow, where);
					const menu = await context.session.findElement('button.sl-menu-button');
					const opened = await context.tapUntil(menu, () => context.script(MENU_OPEN), 'the phone menu to open');
					if (!context.expect(opened, `${where}: the menu button did not open the menu.`)) continue;
					checkSelectorPlacement(context, await context.script(SIDEBAR_ORDER), where, 'phone menu');
					const state = await context.openSelector();
					checkTargets(context, state, where);
					overflow = await context.script(OVERFLOW);
					checkOverflow(context, overflow, `${where}, selector open`);
					const link = await context.versionLink(page.choose);
					const location = await context.follow(link, context.abs(page.lands));
					const smallest = Math.min(state.summaryHeight, ...state.items.map((item) => item.height));
					context.note(`${where}: page ${overflow.scrollWidth}/${overflow.clientWidth} px wide with the selector open; `
						+ `smallest target ${smallest.toFixed(1)} px; ${context.touchInput || context.flags.phone ? 'tapped' : 'clicked'} ${page.choose}, landed on ${location.href}`);
				}
			}
		}
	} finally {
		context.touchInput = false;
		await restoreTheme(context);
	}
}

export async function desktopLayout(context) {
	if (context.flags.phone) throw new Skip(`${context.target} is a phone; it has no desktop width`);
	if (!context.flags.setWindowRect) throw new Skip(`${context.target} cannot resize its window`);
	await context.session.setWindowRect({ ...DESKTOP_WINDOW });
	try {
		for (const theme of THEMES) {
			for (const page of [`/${FIXTURE_ONLY}`, `${versionPath(OLDEST)}${SHARED_PAGE}`]) {
				const where = `${page}, ${theme}`;
				await context.go(page);
				await context.useTheme(theme);
				let overflow = await context.script(OVERFLOW);
				context.note(`${where}: innerWidth ${overflow.innerWidth}, clientWidth ${overflow.clientWidth}`);
				context.expect(overflow.innerWidth >= DESKTOP_WINDOW.width - 40, `${where}: the window reached only ${overflow.innerWidth} px.`);
				checkTheme(context, overflow, theme, where);
				checkOverflow(context, overflow, where);
				checkSelectorPlacement(context, await context.script(SIDEBAR_ORDER), where, 'sidebar');
				await context.openSelector();
				overflow = await context.script(OVERFLOW);
				checkOverflow(context, overflow, `${where}, selector open`);
			}
		}
	} finally {
		await restoreTheme(context);
	}
}
