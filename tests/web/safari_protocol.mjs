import { driverArguments, safariTabsToLinks, targetCapabilities }
	from '../../website/acceptance/browsers.mjs';
import { WebDriverError, command } from '../../website/acceptance/webdriver.mjs';
import { SAMPLES, key_actions as webdriver_key_actions, key_table, module_hook,
	webdriver_bundle_input, webgl2_draw_hook } from './page_harness.mjs';
import { press_sample_key, SAMPLE_INPUT_HOOK } from './sample_key.mjs';

// The keys a sample run and the bundle's steps press.
export const KEY_VALUES = key_table(['Escape', 'Enter', 'Tab', 'KeyS', 'KeyR', 'KeyA', 'KeyO',
	'ArrowLeft', 'ArrowUp', 'ArrowRight', 'ArrowDown']);

// ---------------------------------------------------------------------------
// The classic W3C WebDriver commands this runner uses, over the acceptance
// suite's client. https://www.w3.org/TR/webdriver2/
export { WebDriverError };
export const webdriver_command = command;

export function session_commands(base, session_id, send = command) {
	const at = `/session/${session_id}`;
	return {
		id: session_id,
		navigate: (url, timeout_ms = 60000) => send(base, 'POST', `${at}/url`, { url }, { timeoutMs: timeout_ms }),
		// The body runs as a function; its last argument is the callback.
		execute_async: (script, args = [], timeout_ms = 30000) =>
			send(base, 'POST', `${at}/execute/async`, { script, args }, { timeoutMs: timeout_ms + 5000 }),
		set_timeouts: (timeouts) => send(base, 'POST', `${at}/timeouts`, timeouts),
		perform: (actions) => send(base, 'POST', `${at}/actions`, { actions }),
		release: () => send(base, 'DELETE', `${at}/actions`),
		close: () => send(base, 'DELETE', at, undefined, { timeoutMs: 10000 }),
	};
}

// Runs `expression` in the page, awaits it, and returns its value through
// JSON. A thrown error or a rejection comes back as an error naming it.
export const EVALUATE_SCRIPT = `const done = arguments[arguments.length - 1];
(async () => JSON.stringify({ value: await (0, eval)(arguments[0]) }))().then(done,
	(error) => done(JSON.stringify({ error: String(error) + (error?.stack ? '\\n' + error.stack : '') })));`;

export function evaluator(session, remaining) {
	return async (expression) => {
		const timeout_ms = remaining();
		await session.set_timeouts({ script: timeout_ms });
		const text = await session.execute_async(EVALUATE_SCRIPT, [`(${expression})`], timeout_ms);
		const result = JSON.parse(text);
		if (Object.hasOwn(result, 'error')) throw new Error(`page evaluation failed: ${result.error}`);
		return result.value;
	};
}

// ---------------------------------------------------------------------------
// What the server puts at the top of each page's <head>.

// Complaints the page makes through its own console or as uncaught errors.
export const COMPLAINT_HOOK = `(() => {
	const complaints = [];
	window.labradorComplaints = complaints;
	for (const level of ['warn', 'error']) {
		const original = console[level];
		console[level] = function (...args) {
			complaints.push(level + ': ' + args.map((value) => String(value)).join(' '));
			return original.apply(this, args);
		};
	}
	addEventListener('error', (event) => complaints.push('uncaught: ' + (event.message || String(event.error))));
	addEventListener('unhandledrejection', (event) => complaints.push('unhandled rejection: ' + String(event.reason)));
})();`;

// The sample page's Module callbacks, its real WebGL2 submissions on the
// module's canvas, its context events and the renderer strings it drew with.
export function sample_hook(sampled = false, extra = '') {
	return `(() => {
	const heard = { initialized: false, quit: false, errors: [], has_quit: false,
		clears: 0, draw_calls: 0, elements: 0, lost: 0, restored: 0,
		raw_api: null, raw_renderer: null, unmasked_renderer: null,
		frames: 0, longest_frame_gap_ms: 0, last_frame_ms: null, keys: [], quit_key_count: null,
		logs: [], audio: [], audio_resumes: 0, audio_closes: 0, focus: [] };
	window.labradorSafari = heard;
	${sampled ? `heard.input = ${SAMPLE_INPUT_HOOK}; window.labradorRun = heard;` : ''}
	${module_hook('labradorSafariHooked', `
		${sampled ? 'value.labradorTestInput = heard.input;' : ''}
		if (typeof value.onQuit === 'function') {
			const on_quit = value.onQuit;
			value.onQuit = function (...args) {
				if (heard.quit_key_count === null) heard.quit_key_count = heard.keys.length;
				return on_quit.apply(this, args);
			};
		}
		${extra}`)}
	// What a failed run reports: whether frames kept coming and how far apart,
	// which key events the page received, and the page's last console lines.
	if (typeof requestAnimationFrame === 'function') {
		const request = requestAnimationFrame;
		window.requestAnimationFrame = function (callback) {
			return request.call(window, (time) => {
				++heard.frames;
				if (heard.last_frame_ms !== null) {
					heard.longest_frame_gap_ms = Math.max(heard.longest_frame_gap_ms, time - heard.last_frame_ms);
				}
				heard.last_frame_ms = time;
				return callback(time);
			});
		};
	}
	// Each AudioContext's state changes, with the page time of each.
	if (typeof AudioContext === 'function') {
		const Original = AudioContext;
		window.AudioContext = function (...args) {
			const context = new Original(...args);
			const index = heard.audio.length;
			heard.audio.push([context.state + '@' + Math.round(performance.now())]);
			context.addEventListener('statechange', () => {
				if (heard.audio[index].length < 16) heard.audio[index].push(context.state + '@' + Math.round(performance.now()));
			});
			if (typeof context.resume === 'function') {
				const resume = context.resume.bind(context);
				context.resume = function (...resume_args) {
					++heard.audio_resumes;
					return resume(...resume_args);
				};
			}
			if (typeof context.close === 'function') {
				const close = context.close.bind(context);
				context.close = function (...close_args) {
					++heard.audio_closes;
					return close(...close_args);
				};
			}
			return context;
		};
		window.AudioContext.prototype = Original.prototype;
	}
	// The window's focus and the document's visibility as they change, with
	// the page time of each: the engine drops key edges unless the window is
	// focused on both frames, and clears held keys on a blur.
	if (typeof addEventListener === 'function') {
		for (const type of ['blur', 'focus']) {
			addEventListener(type, (event) => {
				if (event.target === window && heard.focus.length < 64) heard.focus.push(type + '@' + Math.round(performance.now()));
			}, true);
		}
		addEventListener('visibilitychange', () => {
			if (heard.focus.length < 64) heard.focus.push(document.visibilityState + '@' + Math.round(performance.now()));
		}, true);
	}
	if (typeof addEventListener === 'function') {
		for (const type of ['keydown', 'keyup']) {
			addEventListener(type, (event) => {
				if (heard.keys.length < 256) heard.keys.push((type === 'keydown' ? '+' : '-') + event.code + '@' + Math.round(performance.now()));
			}, true);
		}
	}
	if (typeof console === 'object' && typeof console.log === 'function') {
		const log = console.log;
		console.log = function (...args) {
			heard.logs.push(args.map((value) => String(value)).join(' ').slice(0, 200));
			if (heard.logs.length > 8) heard.logs.shift();
			return log.apply(this, args);
		};
	}
	let watched = null;
	const watch = (canvas) => {
		if (watched === canvas) return;
		watched = canvas;
		canvas.addEventListener('webglcontextlost', () => ++heard.lost);
		canvas.addEventListener('webglcontextrestored', () => ++heard.restored);
	};
	${webgl2_draw_hook({ guard_lost: true, watch_canvas: true, unmasked_renderer: true })}
})();`;
}

export const SAMPLE_HOOK = sample_hook();
export const SAMPLED_SAMPLE_HOOK = sample_hook(true);

export function inject_head(html, scripts) {
	const head = /<head(\s[^>]*)?>/i.exec(html);
	if (!head) throw new Error('The page has no <head> to put the test hooks in.');
	const at = head.index + head[0].length;
	const tags = scripts.map((script) => `\n<script>${script}</script>`).join('');
	return html.slice(0, at) + tags + html.slice(at);
}

// ---------------------------------------------------------------------------
// Input.

export function key_actions(keys, { hold_ms = 150 } = {}) {
	return webdriver_key_actions(keys, { table: KEY_VALUES, hold_ms });
}

// Whether desktop Safari's Tab moves to links and buttons: off by default,
// when Option-Tab does instead. The acceptance suite's reading of Safari's
// preferences and of LABRADOR_SAFARI_TAB_TO_LINKS.
export const safari_tabs_to_links = safariTabsToLinks;

// bundle_page.mjs's steps speak DevTools: these are its mouse, key and
// navigation calls as WebDriver actions. Any other method refuses rather
// than being skipped. `option_tab` holds Option around Tab, which is how
// Safari's default preferences reach a button or link.
export function bundle_input(session, evaluate, { option_tab = false, pause = wait } = {}) {
	return webdriver_bundle_input({
		perform: (actions) => session.perform(actions),
		navigate: (url) => session.navigate(url),
		evaluate,
		keys: KEY_VALUES,
		pointer_origin: 'viewport',
		option_tab,
		pause,
		unsupported_suffix: 'has no WebDriver translation in the Safari bundle run.',
	});
}

// ---------------------------------------------------------------------------
// Helpers shared by the runs.

export const wait = (milliseconds) => new Promise((done) => setTimeout(done, milliseconds));

export async function complaints_of(evaluate) {
	const complaints = await evaluate('window.labradorComplaints ?? []');
	if (complaints.length > 0) throw new Error(`Page complaints: ${complaints.join('; ')}`);
}

// How long each key level is held before the next action: at least this many
// of the page's animation frames, and at least this long.
export const KEY_HOLD_FRAMES = 3;
export const KEY_HOLD_MS = 100;

// How long a page has to report one key level, and how many sends it gets.
const KEY_HEARD_MS = 2000;
const KEY_ATTEMPTS = 3;

// Sends one key level and waits for the page's key log to show it, sending it
// again (after releasing the keyboard, for a press) when the page reports
// nothing. The log is the sample hook's, which records the event's code; the
// match is on press or release only, because Safari reports WebDriver's Enter
// as NumpadEnter.
export async function send_key(session, evaluate, key, type, { pause, log, label }) {
	const mark = type === 'keyDown' ? '+' : '-';
	for (let attempt = 1; ; attempt++) {
		const before = await evaluate('window.labradorSafari.keys.length');
		await session.perform([{ type: 'key', id: 'keyboard', actions: [{ type, value: KEY_VALUES[key] }] }]);
		const heard_by = Date.now() + KEY_HEARD_MS;
		while (Date.now() < heard_by) {
			const since = await evaluate(`window.labradorSafari.keys.slice(${before})`);
			if (since.some((entry) => entry.startsWith(mark))) return;
			await pause(25);
		}
		if (attempt >= KEY_ATTEMPTS) {
			throw new Error(`The page never received ${key}'s ${type} in ${KEY_ATTEMPTS} attempts.`);
		}
		log(`${label}: the page did not receive ${key}'s ${type}; sending it again (attempt ${attempt + 1}).`);
		if (type === 'keyDown') {
			await session.release();
		} else {
			// The driver counts the key as released already, so a lone keyUp
			// would dispatch nothing: press it again first. The page, which never
			// heard the release, sees a repeated press, which adds none.
			await session.perform([{ type: 'key', id: 'keyboard', actions: [{ type: 'keyDown', value: KEY_VALUES[key] }] }]);
		}
	}
}

// An expression that settles once `frames` animation frames have run and
// `ms` milliseconds have passed, whichever is later.
export function held_expression(frames, ms) {
	return `new Promise((done) => {
		const until = performance.now() + ${ms};
		let left = ${frames};
		const next = (time) => --left <= 0 && time >= until ? done(true) : requestAnimationFrame(next);
		requestAnimationFrame(next);
	})`;
}

// Collision toggles outlines twice before quitting. Inspect only this action
// list's events before the first real onQuit, so stale or late keys cannot
// make an early quit look exercised. Repeated downs while already held are
// not fresh press edges; each O cycle still requires its own actual release.
export function assert_collision_keys(heard, before) {
	if (heard.quit !== true || !Array.isArray(heard.keys) || !Number.isInteger(before) || before < 0 ||
		!Number.isInteger(heard.quit_key_count) || heard.quit_key_count < before || heard.quit_key_count > heard.keys.length) {
		throw new Error('Collision has no valid first-onQuit key boundary.');
	}
	const held_before = new Set();
	for (const entry of heard.keys.slice(0, before)) {
		const event = typeof entry === 'string' ? /^([+-])(KeyO|Escape)@\d+$/.exec(entry) : null;
		if (event?.[1] === '+') held_before.add(event[2]);
		else if (event) held_before.delete(event[2]);
	}
	if (held_before.size !== 0) throw new Error('Collision started its action list with a held test key.');
	const expected = ['+KeyO', '-KeyO', '+KeyO', '-KeyO', '+Escape'];
	const edges = [];
	let held = null;
	for (const entry of heard.keys.slice(before, heard.quit_key_count)) {
		const event = typeof entry === 'string' ? /^([+-])(KeyO|Escape)@\d+$/.exec(entry) : null;
		if (!event) throw new Error(`Collision received an unexpected key before onQuit: ${JSON.stringify(entry)}`);
		const [, sign, code] = event;
		if (sign === '+' && held === code) continue;
		if ((sign === '+' && held !== null) || (sign === '-' && held !== code)) {
			throw new Error(`Collision received an out-of-order key before onQuit: ${entry}`);
		}
		held = sign === '+' ? code : null;
		const edge = sign + code;
		if (edge !== expected[edges.length] && !(edges.length === expected.length && edge === '-Escape')) {
			throw new Error(`Collision did not receive both O press/release cycles before quit: ${JSON.stringify(edges.concat(edge))}`);
		}
		edges.push(edge);
	}
	if (edges.length < expected.length) {
		throw new Error(`Collision did not receive both O press/release cycles before quit: ${JSON.stringify(edges)}`);
	}
	return edges;
}

// The same trusted quit sequence as Chromium, with real sampled menu rows.
// The existing development-only state gate permits one UI update per level;
// a delayed action or reply cannot add repeat moves before the next release.
export async function sampled_linesweeper_quit(session, evaluate, { log = console.log, label = 'Safari' } = {}) {
	const transport = bundle_input(session, evaluate);
	const expected_down = [
		{ state: 'play', row: -1, result: 'pause' },
		{ state: 'pause', row: 1, result: null },
		{ state: 'pause', row: 2, result: null },
		{ state: 'pause', row: 3, result: null },
		{ state: 'pause', row: 3, result: 'quit' },
	];
	for (const [index, code] of SAMPLES.linesweeper.keys.entries()) {
		const dispatched = [];
		const page = { evaluate, send: async (method, event) => {
			dispatched.push(event.type);
			return transport.send(method, event);
		} };
		const result = await press_sample_key(page, { code }, { sampled: true });
		const terminal = index === SAMPLES.linesweeper.keys.length - 1;
		if (dispatched.join(',') !== 'rawKeyDown,keyUp' || result.quit !== terminal ||
			(!terminal && result.phases.length !== 2) || (terminal && result.phases.length > 1)) {
			throw new Error(`${label} ${code}: unexpected sampled quit result ${JSON.stringify(result)}`);
		}
		for (const [level, phase] of result.phases.entries()) {
			const expected = level === 0 ? expected_down[index] :
				{ state: 'pause', row: index, result: null };
			if (phase.state !== expected.state || phase.row !== expected.row || phase.result !== expected.result) {
				throw new Error(`${label} ${code}: unexpected sampled menu state ${JSON.stringify(phase)}`);
			}
			log(`${label}: sampled ${code}: ${JSON.stringify(phase)}`);
		}
	}
}

// Retain all test output, unlike the short sample diagnostics ring. Pixel
// comparisons print through Emscripten's default console, including failures.
export const TEST_LOG_HOOK = `(() => {
	window.labradorTestLog = [];
	const original = console.log;
	console.log = function (...args) {
		window.labradorTestLog.push(args.map(String).join(' '));
		return original.apply(this, args);
	};
})();`;

export function assert_test_exit(result) {
	if (!result || !Number.isInteger(result.code) || result.code !== 0 || result.abort !== undefined) {
		throw new Error('Test page failed: ' + JSON.stringify(result));
	}
}

export const RENDERER_EXPRESSION = `(() => {
	const gl = document.createElement('canvas').getContext('webgl2');
	if (!gl) { return { webgl2: false }; }
	const info = gl.getExtension('WEBGL_debug_renderer_info');
	return { webgl2: true, version: gl.getParameter(gl.VERSION), renderer: gl.getParameter(gl.RENDERER),
		vendor: gl.getParameter(gl.VENDOR),
		unmasked_renderer: info ? gl.getParameter(info.UNMASKED_RENDERER_WEBGL) : null,
		unmasked_vendor: info ? gl.getParameter(info.UNMASKED_VENDOR_WEBGL) : null,
		user_agent: navigator.userAgent };
})()`;

export function driver_arguments(browser_name, port) {
	return driverArguments(browser_name, port);
}

export function capabilities(browser_name) {
	return targetCapabilities(browser_name);
}
