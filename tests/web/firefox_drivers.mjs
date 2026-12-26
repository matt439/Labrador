import { BUNDLE_KEYS, PRELUDE, READY, bundle_state, steps } from './bundle_page.mjs';
import { PIXEL_FILES, save_pixel_files } from '../render/web/pixel_artifacts.mjs';
import { pixel_diagnostics } from '../render/web/pixel_diagnostics.mjs';
import { WEBDRIVER_CONTROL, deadline_after, frames_expression, key_actions,
	key_table, labrador_exit_hook, module_hook, webdriver_bundle_input, webgl2_draw_hook } from './page_harness.mjs';
import { hide_extension_script } from '../render/web/webgl_extension.mjs';

export const S3TC = 'WEBGL_compressed_texture_s3tc';
export const PIXEL_TESTS = {
	RenderPixelTests: { artifacts: 'firefox-golden-actual' },
	RenderPixelTestsWithoutS3tc: { artifacts: 'firefox-golden-actual-without-s3tc', hide_s3tc: true },
	RenderPixelTestsThroughPost: { artifacts: 'firefox-golden-actual-through-post', through_post: true },
};

export function is_pixel_test(name) {
	return Object.hasOwn(PIXEL_TESTS, name);
}

// Executed by script.addPreloadScript in the page's own realm before its
// scripts. Counters observe real submissions, not pixels or GPU completion.
export const SAMPLE_HOOK = `() => {
	const heard = { initialized: false, quit: false, errors: [], has_quit: false,
		clears: 0, draw_calls: 0, elements: 0, raw_api: null, raw_renderer: null,
		audio: [], audio_resumes: 0, audio_closes: 0, keys: [], quit_key_count: null };
	window.labradorFirefox = heard;
	${module_hook('labradorFirefoxHooked')}
	if (typeof AudioContext === 'function') {
		const OriginalAudio = AudioContext;
		window.AudioContext = function (...args) {
			const ctx = new OriginalAudio(...args);
			const idx = heard.audio.length;
			heard.audio.push([ctx.state]);
			ctx.addEventListener('statechange', () => {
				if (heard.audio[idx].length < 16) heard.audio[idx].push(ctx.state);
			});
			if (typeof ctx.resume === 'function') {
				const resume = ctx.resume.bind(ctx);
				ctx.resume = function (...resume_args) {
					++heard.audio_resumes;
					return resume(...resume_args);
				};
			}
			if (typeof ctx.close === 'function') {
				const close = ctx.close.bind(ctx);
				ctx.close = function (...close_args) {
					++heard.audio_closes;
					return close(...close_args);
				};
			}
			return ctx;
		};
		window.AudioContext.prototype = OriginalAudio.prototype;
	}
	if (typeof addEventListener === 'function') {
		addEventListener('keydown', (event) => {
			if (heard.keys.length < 64) heard.keys.push(event.code);
		}, true);
	}
	${webgl2_draw_hook()}
}`;

// Fail closed rather than treating preferences as proof of the selected device.
export function assert_software_renderer(renderer, software_webgl) {
	if (software_webgl && (typeof renderer !== 'string' ||
		!renderer.includes('Microsoft Basic Render Driver') || !renderer.includes('Direct3D11'))) {
		throw new Error(`Software WebGL requested WARP; observed renderer=${renderer}`);
	}
}

const wait = (milliseconds) => new Promise((done) => setTimeout(done, milliseconds));

// What each drive below keeps while it runs one page in `context`: its
// deadline, each call of which answers how long one command may take, at
// most 10 s; every entry the tab logs, written to `log`, with each warning
// and error kept as a complaint unless `expected_complaint` recognises it;
// and a protocol failure if the tab itself is destroyed. assert_healthy
// throws the complaints so far; unsubscribe stops listening.
function watched_context(protocol, context, { timeout_ms, log, what, expected_complaint = () => false }) {
	const remaining = deadline_after(timeout_ms, `Firefox ${what}`, 10000);
	const complaints = [];
	const unsubscribe = protocol.on((message) => {
		if (message.method === 'log.entryAdded') {
			const entry = message.params;
			log(`Firefox ${entry.level}: ${entry.text ?? '(no text)'}`);
			if ((entry.level === 'warn' || entry.level === 'error') &&
				expected_complaint({ level: entry.level, text: entry.text }) !== true) {
				complaints.push(`${entry.level}: ${entry.text}`);
			}
		} else if (message.method === 'browsingContext.contextDestroyed' && message.params.context === context) {
			protocol.fail('the tested Firefox context was destroyed');
		}
	});
	const assert_healthy = () => {
		if (complaints.length > 0) throw new Error(`Firefox complaints: ${complaints.join('; ')}`);
	};
	return { remaining, assert_healthy, unsubscribe };
}

// Activation can complete before document focus propagates across Firefox
// processes. Observe the real condition after navigation; never synthesize it.
export async function activate_document(protocol, context,
	{ timeout_ms = 10000, pause = wait } = {}) {
	const remaining = deadline_after(timeout_ms, 'Firefox document focus', timeout_ms);
	await protocol.send('browsingContext.activate', { context });
	while (await protocol.evaluate(context, 'document.hasFocus()', remaining()) !== true) {
		await pause(25);
	}
}

// Subscribes to the tab's log and its destruction, installs `preload` to run
// before the page's own scripts, brings the tab forward, sets its device
// pixel ratio when one is given, and loads `url`.
async function open_page(protocol, context, url, preload, { device_pixel_ratio } = {}) {
	await protocol.send('session.subscribe', { events: ['log.entryAdded', 'browsingContext.contextDestroyed'], contexts: [context] });
	await protocol.send('script.addPreloadScript', { functionDeclaration: preload, contexts: [context] });
	await protocol.send('browsingContext.activate', { context });
	if (device_pixel_ratio !== undefined) {
		await protocol.send('browsingContext.setViewport', { context, devicePixelRatio: device_pixel_ratio });
	}
	await protocol.send('browsingContext.navigate', { context, url, wait: 'complete' });
	await activate_document(protocol, context);
}

// Exported for offline control fixtures; this never launches a browser itself.
export async function drive_sample(protocol, context, url, sample,
	{ timeout_ms = 60000, frames = 60, pause = wait, log = console.log, software_webgl = false } = {}) {
	const { remaining, assert_healthy, unsubscribe } = watched_context(protocol, context, { timeout_ms, log, what: 'sample' });
	const evaluate = (expression) => protocol.evaluate(context, expression, remaining());
	const state = async () => {
		assert_healthy();
		const heard = JSON.parse(await evaluate('JSON.stringify(window.labradorFirefox ?? null)'));
		assert_healthy();
		if (heard?.errors.length > 0) throw new Error(`Module.onError: ${heard.errors.join('; ')}`);
		return heard;
	};
	try {
		await open_page(protocol, context, url, SAMPLE_HOOK);
		let heard = await state();
		while (!heard?.initialized) { await pause(25); heard = await state(); }
		if (!heard.has_quit) throw new Error('The sample supplied no Module.onQuit callback.');
		while (!(heard.draw_calls > 0 && heard.elements > 0 && heard.clears > 0)) {
			await pause(25); heard = await state();
		}
		assert_software_renderer(heard.raw_renderer, software_webgl);
		const first = heard;
		await evaluate(frames_expression(frames));
		heard = await state();
		if (heard.clears <= first.clears || heard.draw_calls <= first.draw_calls) {
			throw new Error('The sample did not continue clearing and submitting real WebGL draws.');
		}
		if (heard.quit) throw new Error('The sample quit before trusted key input.');
		const canvas_focused = await evaluate(
			'Boolean(document.querySelector("canvas")) && document.activeElement === document.querySelector("canvas")');
		if (!canvas_focused) {
			throw new Error('The sample canvas did not have keyboard focus before key input.');
		}
		await protocol.send('input.performActions', { context, actions: key_actions(sample.keys) });
		await protocol.send('input.releaseActions', { context });
		heard = await state();
		while (!heard?.quit) { await pause(25); heard = await state(); }
		if (Array.isArray(sample.keys) && sample.keys.includes('KeyO')) {
			if (!heard.keys.includes('KeyO')) {
				throw new Error(`Collision sample did not observe KeyO before onQuit: ${JSON.stringify(heard.keys)}`);
			}
		}
		await evaluate(frames_expression(10));
		heard = await state();
		if (Array.isArray(sample.keys) && sample.keys.includes('KeyA') && sample.keys.includes('KeyS')) {
			if (!heard.keys.includes('KeyA') || !heard.keys.includes('KeyS')) {
				throw new Error(`Audio sample did not observe KeyA and KeyS before onQuit: ${JSON.stringify(heard.keys)}`);
			}
			// On sound-card-less Windows CI VMs, Firefox's cubeb WASAPI backend
			// leaves AudioContext suspended until quit closes it. Accept either
			// a running state or a clean resume()-and-close() lifecycle here;
			// Chromium's AudioPageTests verifies the full running WAV pipeline.
			const has_context = Array.isArray(heard.audio) && heard.audio.length > 0;
			const audio_running = has_context &&
				heard.audio.some((states) => Array.isArray(states) && states.includes('running'));
			const audio_closed = has_context &&
				heard.audio.some((states) => Array.isArray(states) && states.includes('closed'));
			const resumed_and_closed = (heard.audio_resumes ?? 0) > 0 &&
				(heard.audio_closes ?? 0) > 0 && audio_closed;
			if (!has_context || (!audio_running && !resumed_and_closed)) {
				throw new Error(`Audio sample did not exercise Web Audio unlock and teardown: ` +
					`contexts=${JSON.stringify(heard.audio)} resumes=${heard.audio_resumes} closes=${heard.audio_closes}`);
			}
			log(`Firefox audio: contexts=${JSON.stringify(heard.audio)} ` +
				`resumes=${heard.audio_resumes} closes=${heard.audio_closes} (running=${audio_running})`);
		}
		log(`Firefox sample: ${heard.clears} clears, ${heard.draw_calls} drawElements calls, ` +
			`${heard.elements} submitted elements; onQuit observed. API=${heard.raw_api}; renderer=${heard.raw_renderer}`);
		return heard;
	} finally {
		unsubscribe();
	}
}

// WebWindowTests' input over BiDi, in the shape window_input.mjs documents.
// The mouse, the wheel, each finger and the keyboard are input sources of
// input.performActions, whose state - a held button, a finger down - lasts
// between calls until it is released, as a DevTools session's does.
const WINDOW_KEYS = key_table(['ArrowLeft', 'Space', 'KeyA', 'Tab']);

export function window_input(protocol, context) {
	const perform = (actions) => protocol.send('input.performActions', { context, actions });
	const mouse = (actions) => perform([{ type: 'pointer', id: 'mouse',
		parameters: { pointerType: 'mouse' }, actions }]);
	const finger = (id, actions) => ({ type: 'pointer', id: `finger${id}`,
		parameters: { pointerType: 'touch' }, actions });
	const fingers = new Set();
	// One finger per tick. Firefox 158 makes one touchmove naming every
	// finger that moved in a tick but a pointermove for only the first of
	// them, and the window listens to pointer events.
	const staggered = (id, index, action) => finger(id,
		[...Array.from({ length: index }, () => ({ type: 'pause', duration: 0 })), action]);
	const key = (name, { control = false } = {}) => {
		if (!Object.hasOwn(WINDOW_KEYS, name)) throw new Error(`Unsupported window key ${name}.`);
		const value = WINDOW_KEYS[name];
		const pressed = [{ type: 'keyDown', value }, { type: 'keyUp', value }];
		return perform([{ type: 'key', id: 'keyboard', actions: control ?
			[{ type: 'keyDown', value: WEBDRIVER_CONTROL }, ...pressed, { type: 'keyUp', value: WEBDRIVER_CONTROL }] : pressed }]);
	};
	const touch = (type, points) => {
		let sources;
		if (type === 'touchStart') {
			sources = points.filter(([, , id]) => !fingers.has(id)).map(([x, y, id]) => {
				fingers.add(id);
				return finger(id, [{ type: 'pointerMove', x, y }, { type: 'pointerDown', button: 0 }]);
			});
		} else if (type === 'touchMove') {
			sources = points.map(([x, y, id], index) => {
				if (!fingers.has(id)) throw new Error(`touchMove of finger ${id}, which is not down.`);
				return staggered(id, index, { type: 'pointerMove', x, y });
			});
		} else if (type === 'touchEnd') {
			const lifting = points.length > 0 ? points.map(([, , id]) => id) : [...fingers];
			sources = lifting.map((id, index) => {
				if (!fingers.delete(id)) throw new Error(`touchEnd of finger ${id}, which is not down.`);
				return staggered(id, index, { type: 'pointerUp', button: 0 });
			});
		} else {
			throw new Error(`WebDriver BiDi has no ${type}.`);
		}
		return perform(sources);
	};
	return {
		// BiDi holds Control by pressing it as a key, and has no action that
		// makes the browser cancel a pointer.
		presses_modifiers: true,
		cancels_touch: false,
		// Firefox puts a synthesised touch on the nearest device pixel of its
		// window, whose scale includes the desktop's text scaling rather than
		// the ratio the page was given, and a touch's pointer event keeps the
		// fraction that leaves: within half a pixel, which can floor to the
		// next one. A mouse event's position is whole and needs no slack.
		touch_slack: 1,
		// drive_window_page has already activated the tab, which makes it the
		// focused one, and set its ratio before the page measured anything.
		prepare: async () => {},
		move: (at) => mouse([{ type: 'pointerMove', x: at.x, y: at.y }]),
		press: (at) => mouse([{ type: 'pointerMove', x: at.x, y: at.y }, { type: 'pointerDown', button: 0 }]),
		release: (at) => mouse([{ type: 'pointerMove', x: at.x, y: at.y }, { type: 'pointerUp', button: 0 }]),
		wheel: (at, delta_x, delta_y) => perform([{ type: 'wheel', id: 'wheel',
			actions: [{ type: 'scroll', x: at.x, y: at.y, deltaX: delta_x, deltaY: delta_y }] }]),
		key,
		device_pixel_ratio: (ratio) => protocol.send('browsingContext.setViewport',
			{ context, devicePixelRatio: ratio ?? 1 }),
		touch_begin: async () => {},
		touch,
		touch_end: async () => {},
	};
}

// Executed by script.addPreloadScript before the shell's own script. The
// shell settles window.labradorExit only when the page fails
// (tests/app/web/shell.html); the settled value is kept where an evaluation
// can read it.
export const WINDOW_HOOK = `() => {
	const heard = { exit: null };
	window.labradorFirefoxWindow = heard;
	${labrador_exit_hook('heard.exit')}
}`;

// Exported for offline control fixtures; `drive` is window_input.mjs's
// drive_window in a real run. A page that ends, a warning or error the tab
// logs, or a destroyed context fails the run while the sequence goes on,
// except the error the sequence's last step causes on purpose, which
// window_input.mjs's expected_complaint names for run_page.mjs too.
export async function drive_window_page(protocol, context, url, drive,
	{ timeout_ms = 60000, pause = wait, log = console.log, expected_complaint = () => false } = {}) {
	const { remaining, assert_healthy, unsubscribe } = watched_context(protocol, context,
		{ timeout_ms, log, what: 'page', expected_complaint });
	const evaluate = (expression, { user_gesture = false } = {}) =>
		protocol.evaluate(context, expression, remaining(), { user_activation: user_gesture });
	const healthy = async () => {
		assert_healthy();
		const exit = await evaluate('window.labradorFirefoxWindow?.exit ?? null');
		if (exit !== null) throw new Error(`The page ended before its input sequence did: ${exit}`);
		assert_healthy();
	};
	let stopped = false;
	try {
		// Headless Firefox takes its device pixel ratio from the desktop's
		// scale, which need not be one.
		await open_page(protocol, context, url, WINDOW_HOOK, { device_pixel_ratio: 1 });
		const watched = (async () => {
			while (!stopped) {
				await healthy();
				await pause(100);
			}
		})();
		watched.catch(() => {});
		try {
			await Promise.race([drive({ evaluate, wait: pause }, window_input(protocol, context)), watched]);
		} finally {
			stopped = true;
		}
		await protocol.send('input.releaseActions', { context });
		await healthy();
	} finally {
		stopped = true;
		unsubscribe();
	}
}

// bundle_page.mjs's steps speak DevTools: they click Play, press keys and
// navigate with Input.dispatchMouseEvent, Input.dispatchKeyEvent and
// Page.navigate, and read whole values back. These are those calls as BiDi
// commands, and an evaluation that returns any JSON value rather than only a
// primitive. Any other DevTools method refuses rather than being skipped.
export function bundle_input(protocol, context, evaluate_primitive, pause = wait) {
	const evaluate = async (expression) => JSON.parse(await evaluate_primitive(
		`(async () => JSON.stringify({ value: await (${expression}) }))()`)).value;
	return webdriver_bundle_input({
		perform: (actions) => protocol.send('input.performActions', { context, actions }),
		navigate: async (url) => {
			await protocol.send('browsingContext.navigate', { context, url, wait: 'complete' });
			await activate_document(protocol, context);
		},
		evaluate,
		keys: BUNDLE_KEYS,
		pause,
		unsupported_suffix: 'has no BiDi translation in the Firefox bundle run.',
	});
}

// Exported for offline control fixtures. The page is served by main with
// FACTORY_WRAPPER in place of the loader, as Chromium's interception does,
// so the same hooks hear each instance's callbacks.
export async function drive_bundle(protocol, context, url,
	{ timeout_ms = 120000, pause = wait, log = console.log } = {}) {
	const { remaining, assert_healthy, unsubscribe } = watched_context(protocol, context, { timeout_ms, log, what: 'bundle' });
	const evaluate_primitive = async (expression) => {
		assert_healthy();
		const value = await protocol.evaluate(context, expression, remaining());
		assert_healthy();
		return value;
	};
	try {
		await open_page(protocol, context, url, `() => ${PRELUDE}`);
		const state = bundle_state();
		state.phase = 'play and replay';
		const page = bundle_input(protocol, context, evaluate_primitive, pause);
		const { until, navigate, desktop_instructions, play_restore_replay, context_timeout } = steps(page, state);
		await until(READY, 'the bundle page did not settle');
		await navigate('desktop');
		await desktop_instructions();
		await play_restore_replay();
		await context_timeout('graphics have not returned');
		await protocol.send('input.releaseActions', { context });
		assert_healthy();
		log('Firefox bundle: desktop play, forced context loss and restore, quit, replay, and context timeout recovery passed. ' +
			'Not run here: the touch and controller gates, unsupported-browser and failure pages, ' +
			'a real GPU loss, a real tab switch and repeated-play memory, which Chromium runs.');
	} finally {
		unsubscribe();
	}
}


// Observe S3TC on the contexts the page uses, before the engine configures
// them. Looking at the list leaves extension enabling to the engine.
function pixel_hook(hide_s3tc) {
	return `() => {
		${hide_s3tc ? hide_extension_script(S3TC) : ''}
		window.labradorPixelDevices = [];
		const observed = new WeakSet();
		const get = HTMLCanvasElement.prototype.getContext;
		HTMLCanvasElement.prototype.getContext = function (...args) {
			const context = get.apply(this, args);
			if (args[0] === 'webgl2' && context && !observed.has(context)) {
				observed.add(context);
				window.labradorPixelDevices.push({ api: context.getParameter(context.VERSION),
					renderer: context.getParameter(context.RENDERER),
					s3tc: context.getSupportedExtensions()?.includes(${JSON.stringify(S3TC)}) ?? null });
			}
			return context;
		};
	}`;
}

export async function drive_pixels(protocol, context, url, { timeout_ms = 120000,
	log = console.log, software_webgl = false, test = 'RenderPixelTests', output_dir, save = save_pixel_files } = {}) {
	const { hide_s3tc, through_post } = PIXEL_TESTS[test];
	const target = new URL(url);
	if (through_post) target.searchParams.set('through_post', '');
	log(`Firefox pixel test: ${test}`);
	const lines = [];
	const { assert_healthy, unsubscribe } = watched_context(protocol, context,
		{ timeout_ms, log: (line) => { lines.push(line.replace(/^Firefox [^:]+: /, '')); log(line); }, what: 'pixels' });
	const remaining = deadline_after(timeout_ms, 'Firefox pixels', timeout_ms);
	const evaluate = (expression) => protocol.evaluate(context, expression, remaining());
	try {
		await open_page(protocol, context, target.href, pixel_hook(hide_s3tc));
		const result = JSON.parse(await evaluate(`(async () => {
			if (!window.labradorExit || typeof window.labradorExit.then !== 'function')
				throw new Error('Missing labradorExit test protocol');
			return JSON.stringify(await window.labradorExit);
		})()`));
		const devices = JSON.parse(await evaluate('JSON.stringify(window.labradorPixelDevices)'));
		log('Firefox pixel devices: ' + JSON.stringify(devices));
		const files = JSON.parse(await evaluate(PIXEL_FILES));
		save(files, output_dir);
		log('Firefox pixel artifacts: ' + Object.keys(files).length + '; output=' + output_dir);
		log('Firefox pixel diagnostics: ' + JSON.stringify(pixel_diagnostics(lines)));
		if (!Array.isArray(devices) || devices.length === 0) throw new Error('No pixel-test WebGL2 device observed');
		for (const device of devices) assert_software_renderer(device.renderer, software_webgl);
		if (hide_s3tc && devices.some((device) => device.s3tc !== false)) {
			throw new Error(`${S3TC} absence was not observed on every pixel-test WebGL2 context`);
		}
		if (result?.abort !== undefined || result?.code !== 0)
			throw new Error('Firefox pixel exit: ' + JSON.stringify(result));
		assert_healthy();
		return result;
	} finally { unsubscribe(); }
}


// Identify the single startup tab of this newly verified owned session.
export async function initial_context(protocol) {
	const { contexts } = await protocol.send('browsingContext.getTree', { maxDepth: 0 });
	if (!Array.isArray(contexts) || contexts.length !== 1 ||
		typeof contexts[0].context !== 'string' || contexts[0].url !== 'about:blank') {
		throw new Error('Owned Firefox must start with exactly one about:blank context');
	}
	return contexts[0].context;
}

// Firefox's startup tab can remain unfocused even after activate/window.focus
// in headless mode. A protocol-created foreground tab has real document focus.
// Close the unused startup tab so each test still owns only one live tab.
export async function create_test_context(protocol) {
	const startup = await initial_context(protocol);
	const { context } = await protocol.send('browsingContext.create', { type: 'tab', background: false });
	if (typeof context !== 'string' || context === startup) {
		throw new Error('Firefox did not create a distinct test context');
	}
	await protocol.send('browsingContext.close', { context: startup });
	return context;
}
