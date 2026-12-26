// The development sample, LineSweeper bundle and test pages in desktop
// Safari, through safaridriver's classic W3C WebDriver (web-to-be-tested.md,
// "Needs Safari"). CI's `safari` job runs it on macos-latest against the
// pages the `wasm` job built; it is not a ctest entry, because no Windows
// configure has a Safari to find.
//
// node tests/web/run_safari.mjs --pages <build>/samples --sample minimal
//   [--timeout 60] [--frames 60]
// node tests/web/run_safari.mjs --bundle <build>/web-dist/linesweeper [--timeout 120]
// node tests/web/run_safari.mjs --test-page <build>/tests/render/RenderPixelTests.html
//   [--pixel-output <directory>]
// node tests/web/run_safari.mjs --window-page <build>/tests/app/WebWindowTests.html
// node tests/web/run_safari.mjs --renderer
//
// --pages names a folder holding <sample>/<Target>.{html,js,wasm}: a build's
// samples/ folder, or the artifact CI uploads from it. A sample run waits for
// real WebGL2 clears and draws, forces a context loss through
// WEBGL_lose_context and requires draws to resume after restoration, presses
// the sample's quit keys as trusted WebDriver key actions and waits for
// Module.onQuit. LineSweeper's development page acknowledges one real UI
// update per sampled key level, avoiding menu repeat during slow driver
// replies; this checks sampled actions, not natural held-key timing.
// --bundle runs bundle_page.mjs's desktop play, forced context
// loss and restore, quit and replay, as the Chromium and Firefox entries do.
// --window-page runs the shared WebWindow input assertions with WebDriver
// mouse, wheel and key actions, and page fixtures for touch and DPR.
// --renderer prints Safari's masked RENDERER and the unmasked string
// WEBGL_debug_renderer_info gives.
//
// Classic WebDriver has no preload script and safaridriver keeps no console
// log, so the runner's own server puts the hooks in a <script> at the top of
// each page's <head>, ahead of the page's own scripts. A console.warn or
// console.error call, an uncaught error or an unhandled rejection in the page
// fails the run; a warning Safari prints itself, without a console call, is
// not seen.
//
// --driver and --browser-name exist so the protocol can be checked where
// there is no Safari: `--driver geckodriver --browser-name firefox` drives a
// headless Firefox the same way. That checks this runner, not Safari.
//
// The WebDriver client, the driver's start and its end are the website
// acceptance suite's (website/acceptance/webdriver.mjs and browsers.mjs), so
// hardening made there for the acceptance suite's Safari and iOS runs reaches
// this runner too.
import { createHash } from 'node:crypto';
import { pixel_diagnostics } from '../render/web/pixel_diagnostics.mjs';
import { PIXEL_FILES, save_pixel_files } from '../render/web/pixel_artifacts.mjs';
import { readFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { killDriver, startDriver } from '../../website/acceptance/browsers.mjs';
import { command } from '../../website/acceptance/webdriver.mjs';
import { BUNDLE_FILES, PRELUDE, READY, bundle_state, bundle_substitute, steps } from './bundle_page.mjs';
import { SAMPLES, close_server, deadline_after, frames_expression, serve_files } from './page_harness.mjs';
import { SAFARI_WINDOW_HOOK, drive_safari_window } from './safari_window.mjs';
import {
	COMPLAINT_HOOK,
	EVALUATE_SCRIPT,
	KEY_HOLD_FRAMES,
	KEY_HOLD_MS,
	RENDERER_EXPRESSION,
	SAMPLE_HOOK,
	SAMPLED_SAMPLE_HOOK,
	TEST_LOG_HOOK,
	WebDriverError,
	assert_collision_keys,
	assert_test_exit,
	bundle_input,
	capabilities,
	complaints_of,
	driver_arguments,
	evaluator,
	held_expression,
	inject_head,
	key_actions,
	safari_tabs_to_links,
	sample_hook,
	sampled_linesweeper_quit,
	send_key,
	session_commands,
	wait,
	webdriver_command,
} from './safari_protocol.mjs';

export {
	SAMPLES,
	WebDriverError,
	webdriver_command,
	session_commands,
	EVALUATE_SCRIPT,
	evaluator,
	COMPLAINT_HOOK,
	sample_hook,
	SAMPLE_HOOK,
	SAMPLED_SAMPLE_HOOK,
	inject_head,
	key_actions,
	safari_tabs_to_links,
	bundle_input,
	held_expression,
	assert_collision_keys,
	sampled_linesweeper_quit,
	TEST_LOG_HOOK,
	assert_test_exit,
	RENDERER_EXPRESSION,
	driver_arguments,
	capabilities,
};

export function parse_options(arguments_) {
	const options = {};
	const valued = new Set(['pages', 'sample', 'bundle', 'timeout', 'frames', 'driver', 'browser-name',
		'test-page', 'pixel-output', 'window-page']);
	for (let index = 0; index < arguments_.length; index++) {
		const name = arguments_[index].replace(/^--/, '');
		if (!arguments_[index].startsWith('--') || Object.hasOwn(options, name)) {
			throw new Error(`Invalid or duplicate argument ${arguments_[index]}.`);
		}
		if (name === 'renderer') { options.renderer = true; continue; }
		if (!valued.has(name) || index + 1 >= arguments_.length) {
			throw new Error(`Invalid or duplicate argument ${arguments_[index]}.`);
		}
		options[name] = arguments_[++index];
	}
	const test_page = options['test-page'] ?? options['window-page'];
	const modes = [options.sample !== undefined, options.bundle !== undefined, options.renderer === true,
		options['test-page'] !== undefined, options['window-page'] !== undefined];
	const valid = modes.filter(Boolean).length === 1 && (
		test_page !== undefined ? /\.html$/.test(test_page) && options.pages === undefined && options.frames === undefined :
		options.sample !== undefined ? Object.hasOwn(SAMPLES, options.sample) && options.pages !== undefined :
		options.bundle !== undefined ? options.bundle !== '' && options.pages === undefined && options.frames === undefined :
		options.pages === undefined && options.frames === undefined);
	const browser_name = options['browser-name'] ?? 'safari';
	if (options['pixel-output'] !== undefined) {
		if (options['test-page'] === undefined || options['pixel-output'] === '') {
			throw new Error('--pixel-output requires --test-page and a directory.');
		}
		options.pixel_output = resolve(options['pixel-output']);
	}
	if (!valid || !['safari', 'firefox'].includes(browser_name)) {
		throw new Error(`One of: --pages <samples folder> with --sample (${Object.keys(SAMPLES).join('/')}); ` +
			'--bundle <web-dist/linesweeper folder> (without --pages or --frames); or --renderer. ' +
			'--test-page <RenderPixelTests.html> or --window-page <WebWindowTests.html>, without --pages or --frames. ' +
			'--browser-name is safari (the default) or firefox.');
	}
	options.browser_name = browser_name;
	options.label = browser_name === 'safari' ? 'Safari' : 'Firefox through geckodriver';
	options.driver ??= browser_name === 'safari' ? 'safaridriver' : 'geckodriver';
	options.timeout_ms = Number(options.timeout ?? (options.bundle !== undefined ? 120 : 60)) * 1000;
	options.frames = Number(options.frames ?? 60);
	if (!Number.isFinite(options.timeout_ms) || options.timeout_ms < 1000 || options.timeout_ms > 600000 ||
		!Number.isInteger(options.frames) || options.frames < 1 || options.frames > 36000) {
		throw new Error('Timeout must be 1-600 seconds; frames must be an integer in 1-36000.');
	}
	return options;
}

// ---------------------------------------------------------------------------
// The runs. Each takes a session, so the control fixtures drive them without
// a browser.

export async function drive_sample(session, url, sample,
	{ timeout_ms = 60000, frames = 60, pause = wait, log = console.log, label = 'Safari', progress = {}, signal } = {}) {
	const check_aborted = () => { if (signal?.aborted) { throw new Error(`${label} sample aborted`); } };
	const sleep = async (ms) => { check_aborted(); await pause(ms); check_aborted(); };
	const evaluate = evaluator(session, deadline_after(timeout_ms, `${label} sample`, 15000));
	progress.phase = 'loading the page';
	const state = async () => {
		check_aborted();
		await complaints_of(evaluate);
		const heard = await evaluate('window.labradorSafari ?? null');
		if (heard?.errors.length > 0) throw new Error(`Module.onError: ${heard.errors.join('; ')}`);
		return heard;
	};
	const until = async (test) => {
		let heard = await state();
		while (!test(heard)) { await sleep(25); heard = await state(); }
		return heard;
	};
	await session.navigate(url);
	let heard = await until((value) => value?.initialized);
	progress.phase = 'waiting for the first draw';
	if (!heard.has_quit) throw new Error('The sample supplied no Module.onQuit callback.');
	const first = await until((value) => value.draw_calls > 0 && value.elements > 0 && value.clears > 0);
	progress.phase = 'drawing the first frames';
	await evaluate(frames_expression(frames));
	heard = await state();
	if (heard.clears <= first.clears || heard.draw_calls <= first.draw_calls) {
		throw new Error('The sample did not continue clearing and submitting real WebGL draws.');
	}

	// A forced loss and its restoration: the engine hears both, and draws
	// on the new context. Draws on a lost context are not counted.
	progress.phase = 'losing the context';
	await evaluate(`(() => {
		const loss = Module.canvas.getContext('webgl2').getExtension('WEBGL_lose_context');
		if (!loss) { throw new Error('WEBGL_lose_context is unavailable'); }
		window.labradorSafariLoss = loss;
		loss.loseContext();
	})()`);
	heard = await until((value) => value.lost === 1);
	await evaluate(frames_expression(5));
	progress.phase = 'restoring the context';
	await evaluate('window.labradorSafariLoss.restoreContext()');
	const restored = await until((value) => value.restored === 1);
	await evaluate(frames_expression(frames));
	heard = await until((value) => value.draw_calls > restored.draw_calls + 3 && value.clears > restored.clears + 3);
	if (heard.quit) throw new Error('The sample quit before trusted key input.');

	// Keys reach the sample only while its canvas has the keyboard, which the
	// shell gives it at start-up; keys sent while it does not are lost and the
	// sample never quits. The page's focus is reported if the quit is missing.
	// Read with its own allowance, so it can still explain a run whose
	// deadline has expired.
	const focus_state = () => evaluator(session, () => 15000)(`JSON.stringify({
		focused: document.activeElement?.tagName ?? null, page_focused: document.hasFocus(),
		visibility: document.visibilityState })`);
	const canvas_has_keyboard = 'document.hasFocus() && document.activeElement === Module.canvas';
	progress.phase = 'giving the canvas the keyboard';
	const focus_by = Date.now() + 10000;
	while (!(await evaluate(canvas_has_keyboard))) {
		if (Date.now() > focus_by) throw new Error(`The sample's canvas never took the keyboard; page ${await focus_state()}`);
		await sleep(50);
	}
	// The sample key paths follow what CI's hosted Mac requires
	// (REV#159, docs/review/2026-11-12-work-audit/STATUS.md):
	// - LineSweeper acknowledges one real sampled UI update per key level.
	//   Driver round trips can stretch a hold beyond menu repeat's delay.
	// - Other simple quit sequences confirm each press and release in the
	//   page's key log, then hold it for frames past that observation.
	// - Collision's two outline toggles and quit use one action list, with
	//   both O cycles proved before the first genuine onQuit. Separate
	//   commands lost O's release on hosted Safari despite continued frames.
	// - One action list for a page whose keys start Web Audio (the audio
	//   sample) or full screen (the components gallery): after either, keys
	//   sent in separate actions went missing, while one list passed. Their
	//   quit needs no exact menu row, so a stretched hold costs nothing: the
	//   audio sample's keys move no menu, and the gallery quits on Escape from
	//   any row, its second Escape covering one spent leaving full screen.
	// Every resend is logged, so none is silent.
	progress.phase = 'pressing the quit keys';
	let collision_before = null;
	if (sample === SAMPLES.linesweeper) {
		await sampled_linesweeper_quit(session, evaluate, { log, label });
	} else if (sample === SAMPLES.collision) {
		const before = await state();
		if (before.quit) throw new Error('The collision sample quit before its action list.');
		collision_before = before.keys.length;
		await session.perform(key_actions(sample.keys));
	} else if (sample === SAMPLES.audio || sample === SAMPLES.components) {
		await session.perform(key_actions(sample.keys));
		if (sample === SAMPLES.components) {
			// Safari has spent both of the gallery's Escapes leaving full screen,
			// neither press reaching the page. Once the page is out of full
			// screen, one more Escape quits it if it is still running.
			await session.release();
			const windowed = '!(document.fullscreenElement ?? document.webkitFullscreenElement)';
			const windowed_by = Date.now() + 10000;
			while (!(await evaluate(windowed)) && Date.now() < windowed_by) await sleep(50);
			if (!(await state()).quit) {
				log(`${label}: the gallery is still running after its keys; pressing Escape once more, out of full screen.`);
				await session.perform(key_actions(['Escape']));
			}
		}
	} else {
		for (const key of sample.keys) {
			for (const type of ['keyDown', 'keyUp']) {
				await send_key(session, evaluate, key, type, { pause, log, label });
				await evaluate(held_expression(KEY_HOLD_FRAMES, KEY_HOLD_MS));
			}
		}
	}
	await session.release();
	progress.phase = 'waiting for the quit';
	try {
		heard = await until((value) => value.quit);
	} catch (error) {
		throw new Error(`${error.message} The keys did not quit the sample; page ${await focus_state().catch(() => 'unreadable')}`);
	}
	if (collision_before !== null) {
		const edges = assert_collision_keys(heard, collision_before);
		log(`${label}: collision keys before first onQuit: ${edges.join(',')}`);
	}
	if (sample === SAMPLES.audio) {
		const audio_keys = Array.isArray(heard.keys) ? heard.keys.slice(0, heard.quit_key_count ?? heard.keys.length) : [];
		if (!audio_keys.some((entry) => String(entry).includes('KeyA'))) {
			throw new Error(`${label} audio sample did not observe non-quit KeyA delivery before onQuit: ${JSON.stringify(audio_keys)}`);
		}
	}
	if (sample === SAMPLES.components) {
		const comp_keys = Array.isArray(heard.keys) ? heard.keys.slice(0, heard.quit_key_count ?? heard.keys.length) : [];
		if (!comp_keys.some((entry) => !String(entry).includes('Escape'))) {
			throw new Error(`${label} components gallery did not observe non-quit key delivery before onQuit: ${JSON.stringify(comp_keys)}`);
		}
	}
	progress.phase = 'drawing after the quit';
	await evaluate(frames_expression(10));
	heard = await state();
	if (sample === SAMPLES.audio) {
		const has_context = Array.isArray(heard.audio) && heard.audio.length > 0;
		const became_running = has_context && heard.audio.some((states) => Array.isArray(states) &&
			states.some((entry) => String(entry).startsWith('running@')));
		const became_closed = has_context && heard.audio.some((states) => Array.isArray(states) &&
			states.some((entry) => String(entry).startsWith('closed@')));
		const resumed_and_closed = (heard.audio_resumes ?? 0) > 0 &&
			(heard.audio_closes ?? 0) > 0 && became_closed;
		if (!has_context || (!became_running && !resumed_and_closed)) {
			throw new Error(`${label} audio sample did not exercise Web Audio unlock and teardown: ` +
				`contexts=${JSON.stringify(heard.audio)} resumes=${heard.audio_resumes} closes=${heard.audio_closes}`);
		}
		log(`${label}: audio contexts=${JSON.stringify(heard.audio)} ` +
			`resumes=${heard.audio_resumes} closes=${heard.audio_closes} (running=${became_running})`);
	}
	log(`${label} sample: ${heard.clears} clears, ${heard.draw_calls} drawElements calls, ` +
		`${heard.elements} submitted elements; context lost ${heard.lost} and restored ${heard.restored} times; ` +
		`onQuit observed. VERSION=${heard.raw_api}; RENDERER=${heard.raw_renderer}; ` +
		`unmasked=${heard.unmasked_renderer ?? '(no WEBGL_debug_renderer_info)'}`);
	return heard;
}

export async function drive_bundle(session, url,
	{ timeout_ms = 120000, pause = wait, log = console.log, option_tab = false, label = 'Safari', signal } = {}) {
	const check_aborted = () => { if (signal?.aborted) { throw new Error(`${label} bundle aborted`); } };
	const sleep = async (ms) => { check_aborted(); await pause(ms); check_aborted(); };
	const page_evaluate = evaluator(session, deadline_after(timeout_ms, `${label} bundle`, 15000));
	const evaluate = async (expression) => {
		check_aborted();
		await complaints_of(page_evaluate);
		const value = await page_evaluate(expression);
		await complaints_of(page_evaluate);
		return value;
	};
	await session.navigate(url);
	const state = bundle_state();
	state.phase = 'play and replay';
	const page = bundle_input(session, evaluate, { option_tab, pause: sleep });
	const { until, navigate, desktop_instructions, play_restore_replay, context_timeout } = steps(page, state);
	await until(READY, 'the bundle page did not settle');
	await navigate('desktop');
	await desktop_instructions();
	await play_restore_replay();
	await context_timeout('graphics have not returned');
	await session.release();
	await complaints_of(page_evaluate);
	log(`${label} bundle: desktop play, forced context loss and restore, quit, replay, and context timeout recovery passed. ` +
		'Not run here: the touch and controller gates, unsupported-browser and failure pages, ' +
		'a real GPU loss, a real tab switch and repeated-play memory, which Chromium runs.');
}

export async function drive_test(session, url, { timeout_ms = 120000, log = console.log,
	label = 'Safari', pixel_output } = {}) {
	const evaluate = evaluator(session, deadline_after(timeout_ms, label + ' test', timeout_ms));
	await session.navigate(url);
	// An unrecognised page must fail rather than appear to pass.
	const result = await evaluate(`(async () => {
		if (!window.labradorExit || typeof window.labradorExit.then !== 'function')
			throw new Error('Missing labradorExit test protocol');
		return await window.labradorExit;
	})()`);
	const lines = await evaluate('window.labradorTestLog || []');
	for (const line of lines) log(label + ' test: ' + line);
	// Emit before complaints/exit validation so failed readbacks retain diagnostics.
	log(label + ' pixel diagnostics: ' + JSON.stringify(pixel_diagnostics(lines)));
	if (pixel_output !== undefined) {
		const files = JSON.parse(await evaluate(PIXEL_FILES));
		save_pixel_files(files, pixel_output);
		log(`${label} pixel artifacts: ${Object.keys(files).length}; output=${pixel_output}`);
	}
	await complaints_of(evaluate);
	assert_test_exit(result);
	log(label + ' test page exited zero; no physical-device acceptance.');
	return result;
}

export async function report_renderer(session, url, { timeout_ms = 60000, log = console.log, label = 'Safari' } = {}) {
	const evaluate = evaluator(session, deadline_after(timeout_ms, `${label} renderer`, 15000));
	await session.navigate(url);
	const found = await evaluate(RENDERER_EXPRESSION);
	log(`${label} WebGL2: ${JSON.stringify(found)}`);
	if (!found.webgl2) throw new Error(`${label} created no WebGL2 context.`);
	return found;
}

// ---------------------------------------------------------------------------
// Serving, the driver and the session.

export function artifact_files(options) {
	if (options.renderer) return [];
	const test_page = options['test-page'] ?? options['window-page'];
	if (test_page !== undefined) {
		const stem = resolve(test_page).slice(0, -5);
		return ['html', 'js', 'wasm'].map((extension) => stem + '.' + extension);
	}
	if (options.bundle !== undefined) return BUNDLE_FILES.map((name) => join(resolve(options.bundle), name));
	const directory = resolve(options.pages, options.sample);
	const target = SAMPLES[options.sample].target;
	return ['html', 'js', 'wasm'].map((extension) => join(directory, `${target}.${extension}`));
}

// The page's hooks, per mode.
export function page_scripts(options) {
	if (options['test-page'] !== undefined) return [COMPLAINT_HOOK, TEST_LOG_HOOK];
	if (options['window-page'] !== undefined) return [COMPLAINT_HOOK, SAFARI_WINDOW_HOOK];
	if (options.bundle !== undefined) return [COMPLAINT_HOOK, PRELUDE + ';'];
	return [COMPLAINT_HOOK, options.sample === 'linesweeper' ? SAMPLED_SAMPLE_HOOK : SAMPLE_HOOK];
}

// The bundle's loader, asked for without a query, is bundle_page.mjs's
// wrapper; the wrapper's own import of it, with the query, is the real file.
// The renderer run's page is an empty document at the root.
export function substitute(options, url) {
	if (options.bundle !== undefined) return bundle_substitute(url);
	if (options.renderer && url.pathname === '/') {
		return { type: 'text/html; charset=utf-8', body: Buffer.from('<!doctype html><title>renderer</title>') };
	}
	return null;
}

// The acceptance suite's start: a port race is retried, readiness is /status
// answering ready, and a driver that never gets there is ended before the
// error is thrown.
async function start_driver(options) {
	const started = await startDriver(options.driver, options.browser_name, { log: (line) => console.log(line) });
	return { base: started.url, output: started.output, stop: () => killDriver(started.child) };
}

async function new_session(base, browser_name) {
	// safaridriver refuses a second session while one is open, and a session
	// it was still closing counts; a few retries cover that.
	for (let attempt = 1; ; attempt++) {
		try {
			const created = await command(base, 'POST', '/session',
				{ capabilities: { alwaysMatch: capabilities(browser_name) } }, { timeoutMs: 120000 });
			return { created, session: session_commands(base, created.sessionId) };
		} catch (error) {
			if (attempt >= 3 || error.code !== 'session not created') throw error;
			console.error(`Session not created (attempt ${attempt}): ${error.message}`);
			await wait(3000);
		}
	}
}

export async function main(options) {
	const files = artifact_files(options);
	for (const file of files) {
		let bytes;
		try { bytes = readFileSync(file); }
		catch (error) { throw new Error(`${file}: ${error.code ?? error.name}: ${error.message}`); }
		console.log(`${options.label} artifact ${file}: ${bytes.length} bytes, sha256=${createHash('sha256').update(bytes).digest('hex')}`);
	}
	let service;
	let driver;
	let session;
	let failure = null;
	const progress = { phase: 'starting' };
	try {
		const scripts = page_scripts(options);
		service = await serve_files(files, { substitute: (url) => substitute(options, url),
			transform: (html) => inject_head(html, scripts), page: options.renderer ? '' : undefined });
		driver = await start_driver(options);
		const opened = await new_session(driver.base, options.browser_name);
		session = opened.session;
		const { browserName, browserVersion, platformName } = opened.created.capabilities ?? {};
		console.log(`Session ${session.id}: ${browserName} ${browserVersion} on ${platformName}`);
		const needs_tab = options.bundle !== undefined || options['window-page'] !== undefined;
		const option_tab = needs_tab && options.browser_name === 'safari' && !(await safari_tabs_to_links());
		const evaluate_window = evaluator(session, deadline_after(options.timeout_ms, options.label + ' WebWindow', options.timeout_ms));
		const abort = new AbortController();
		const driven = options.renderer ? report_renderer(session, service.url, options) :
			options['test-page'] !== undefined ? drive_test(session, service.url, options) :
			options['window-page'] !== undefined ? drive_safari_window(session, service.url, evaluate_window,
				{ ...options, option_tab, pause: wait, signal: abort.signal }) :
			options.bundle !== undefined ? drive_bundle(session, service.url, { ...options, option_tab, signal: abort.signal }) :
				drive_sample(session, service.url, SAMPLES[options.sample], { ...options, progress, signal: abort.signal });
		driven.catch(() => {});
		let timer;
		try {
			await Promise.race([service.failed, driven, new Promise((_, refuse) => {
				timer = setTimeout(() => refuse(new Error(`${options.label} page timed out.`)), options.timeout_ms);
			})]);
		} finally {
			clearTimeout(timer);
			abort.abort();
		}
		const { label } = options;
		console.log(options.renderer ? `${label} renderer: reported.` :
			options['test-page'] !== undefined ? `${label} test: exit protocol passed.` :
			options['window-page'] !== undefined ? `${label} WebWindow: input assertions passed with the recorded fixture inputs.` :
			options.bundle !== undefined ? `${label} bundle: page protocol passed. No listening or physical-device acceptance.` :
				`${label} ${options.sample}: page protocol passed. No WebWindow, listening or physical-device acceptance.`);
	} catch (error) {
		failure = error;
		if (session && options.sample !== undefined) {
			console.error(`last phase: ${progress.phase}`);
			const page = await evaluator(session, () => 10000)(`JSON.stringify({ heard: window.labradorSafari ?? null,
				now_ms: performance.now(), visibility: document.visibilityState,
				focused: document.activeElement?.tagName ?? null, page_focused: document.hasFocus() })`)
				.catch((reason) => `unreadable (${reason.message})`);
			console.error(`page state: ${page}`);
		}
	} finally {
		if (session) {
			try { await session.close(); } catch (error) { console.error(`Session close: ${error.message}`); }
		}
		if (driver) {
			await driver.stop();
			if (failure) console.error(`last driver output (8,192 characters maximum):\n${driver.output() || '(empty)'}`);
		}
		if (service) await close_server(service.server);
	}
	if (failure) throw failure;
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
	// A command line it cannot run exits 2 with the reason; a run that
	// fails exits 1 with its stack.
	let options = null;
	try { options = parse_options(process.argv.slice(2)); }
	catch (error) { console.error(`run_safari: ${error.message}`); process.exitCode = 2; }
	if (options) {
		try { await main(options); }
		catch (error) { console.error(`run_safari: ${error.stack ?? error}`); process.exitCode = 1; }
	}
}
