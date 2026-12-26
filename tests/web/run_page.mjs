// Runs one page of a browser build in Chromium and exits with its exit code.
// Headless by default; --browser-mode headed opens an attended test window.
// A command line it cannot run exits 2, with the usage below,
// before anything is started.
//
//   node run_page.mjs --browser <chrome> --page <dir/Name.html>
//                     [--collect <folder in the page's file system>]
//                     [--timeout <seconds>] [--browser-warnings fail]
//                     [--hide-extension <WebGL extension name>]
//                     [--input <script.mjs>]
//   node run_page.mjs --browser <chrome> --page <dir/Name.html>
//                     --quit-keys <code,code,...> [--frames <n>]
//                     [--timeout <seconds>]
//                     [--sample-input fixed-step]
//
// Either form also takes [--emulate-media <feature>=<value>],
// [--expect-console <text>], [--root <folder>], [--cpu-throttle <rate>],
// [--network <profile>], [--query <name=value&...>] and
// [--browser-mode headless|headed]. Headed mode opens a disposable visible
// browser for an attended check; DevTools-dispatched keys do
// not thereby become operating-system input or evidence of browser Escape.
//
// ctest's command for RenderPixelTests and RenderContextLossTests in the
// wasm-* presets (tests/render/CMakeLists.txt), for WebWindowTests
// (tests/app/CMakeLists.txt), and for each sample's development page
// (cmake/web_page_tests.cmake). A browser build's other tests run under Node, which
// has no WebGL and no DOM; this is how the ones that need either get a
// browser instead.
//
// TWO KINDS OF PAGE. A test page settles window.labradorExit with main's exit
// code (tests/render/web/shell.html) and is waited on; one that settles with
// anything but an integer has not passed. A sample's page has no
// exit code, because in a browser main never returns, so --quit-keys names
// the way out instead: the run waits for the module's runtime and then
// --frames animation frames (60 unless given), presses each key in turn - a
// KeyboardEvent.code, held long enough for a tick to see it - and passes when
// the page's Module.onQuit is called. Anything else on the way fails it: a
// console error, warning or failed assertion, an uncaught exception, a
// warning or an error the browser logs (a file the page could not fetch is
// one), a call to Module.onError, or a page that gives no onQuit to call. The
// page's own Module object is used, not a test double, so what passes is the
// page as it is built; the run only wraps the three callbacks it hands the
// module, to hear them, before the module's loader can read them.
// LineSweeper's development-only --sample-input fixed-step protocol also waits
// for each real key level to be sampled by one UI update. The state gate keeps
// catch-up updates from repeating that phase while a DevTools reply is delayed;
// a neutral release is sampled before the next down. It does not qualify normal
// gameplay timing or key repeat. The palette, error and onQuit checks remain.
// A sample's run also prints the byte length of the module's WebAssembly
// memory after the --frames warm-up and again at quit: a record of the heap,
// which grows, for the web port's memory question; nothing compares it.
//
// --input runs a script against the page while it runs, for a page whose
// subject is what the browser delivers to it rather than what it computes.
// The script is a module whose default export is an async function, handed
// one object: evaluate(expression, { user_gesture }) runs an expression in
// the page and answers its value, a promise's once it settles;
// send(method, params) is any DevTools command on the page's session -
// Input.dispatchKeyEvent, Emulation.setTouchEmulationEnabled - which is what
// makes the input real rather than an event the page made of itself;
// send_browser(method, params), the same on the browser's own session, for
// Target.createTarget or Browser.crashGpuProcess, with target_id naming the
// page's tab; browser_mode names the selected headless/headed launch mode,
// not the input's provenance; and wait(ms). The script asserts by throwing. When it returns the run has
// passed and is over, whether or not the page has exited, and a throw is a
// failure naming its message. A page that aborts or exits with a failure
// first ends the run as it would without one; one that exits cleanly first
// is waited past, because a script may have closed it on purpose and still
// have something to ask of it. By default it waits for a test page's
// labradorExit. A host-page driver can export a `ready` expression instead,
// and prepare(page), called before navigation to install hooks or emulation.
// page.on(listener) subscribes to session events and returns an unsubscribe
// function. page.child_session(session_id) binds the same API to a flattened
// child session acquired through Target.setAutoAttach; that session's console,
// browser errors and exceptions join the run's strict complaint checks.
// An optional cleanup() runs even after preparation or the driver fails.
// A driver exporting strict_complaints = true fails on every
// console/browser complaint; expected_complaint({ source, level, text }) may
// recognize a diagnostic its deliberate failure injection requires. Keep such
// expectations specific to that case, and assert that the failure occurred.
//
// --browser-warnings fail makes a warning or an error the browser itself logs
// a failure of the run, whatever the page's exit code. It is for a page whose
// subject is something the browser complains about rather than the module -
// a WebGL call on an object the context does not own raises an error into a
// queue the engine drains before its next upload, and the browser's warning is
// the only place it is still visible afterwards. One warning is excused: the
// "loseContext: context lost" Chrome logs when it loses a context the page
// did not ask to lose, once for each such loss the page itself reported on a
// console line starting "unasked context loss:" (see UNASKED_LOSS below).
//
// --hide-extension makes every WebGL context the page creates answer as one
// without that extension: getExtension returns null for it and
// getSupportedExtensions leaves it out, from a script that runs before any of
// the page's own. It is how a desktop browser is made to stand in for a device
// that lacks one - RenderPixelTestsWithoutS3tc runs the pixel contract with
// WEBGL_compressed_texture_s3tc hidden, which is what most phones' browsers
// offer. The run fails if a context made after the page finished still sees
// the extension, so a hide that did not take cannot pass for one that did.
//
// --query appends a query string to the page's address, which the page reads
// from location.search: RenderPixelTestsThroughPost passes through_post, so
// one page runs the pixel contract either way, as the native executable does
// from LABRADOR_THROUGH_POST. Letters, digits, '_', '-', '=' and '&' only.
//
// --emulate-media sets one CSS media feature for the page before it loads,
// through Emulation.setEmulatedMedia: prefers-reduced-motion=reduce is how
// LineSweeperReducedMotionPageTests stands in for a player who has asked
// their system for reduced motion. --expect-console fails a run, whatever its
// exit, in which no console message the page logged contains the text, so a
// page's own report of what it read is held as well as its exit.
//
// --cpu-throttle slows the page's renderer by a factor, through
// Emulation.setCPUThrottlingRate: 4 makes its main thread, where the wasm
// runs, take about four times as long. --network shapes every request the
// page makes, the loopback server's included, through
// Network.emulateNetworkConditions, to one of NETWORK_PROFILES below. Both
// hold for the session, across a driver's own navigations. They rehearse a
// slower machine on this one and the log says so: the GPU process, the
// compositor and the display are not slowed, and no phone's cores, memory,
// thermal limits or radio are modelled. Neither is evidence about a device.
//
// --root serves a folder that holds the page's, at the server's root, and
// loads the page at its path inside it. It is for a page that names files
// outside its own folder: the site's demo page fetches its fonts from
// ../fonts/ and its icon from /favicon.svg, so LineSweeperHostPageTests serves
// the host checkout's public/ (docs/port/web.md, section 7).
//
// WHAT IT DOES, IN ORDER. Serves the page's folder over HTTP on a loopback
// port, because a browser will not compile a module read from file://. Starts
// the browser (headless by default) with a profile of its own, on a DevTools
// port the browser chooses, and drives it over the DevTools protocol with Node's own
// WebSocket - no package, so there is nothing to install and nothing to pin.
// Writes every console message the page logs to stdout or stderr, which is
// where doctest's report arrives. Waits on window.labradorExit, which the
// page settles with main's exit code (tests/render/web/shell.html). Then
// copies --collect out of the page's memory into a folder of the same name
// beside the page - for RenderPixelTests that is golden-actual/, the frames a
// failed comparison wrote, which on Windows land in the same place - and says
// which WebGL2 implementation the run drew with, since that is the first
// question a failure raises and nothing else in the log answers it.
//
// NO GPU FLAGS BY DEFAULT BEYOND ONE. --enable-unsafe-swiftshader lets Chrome
// fall back to its software rasteriser for WebGL where there is no GPU, which
// it otherwise refuses to; where there is one, Chrome uses it and the flag
// changes nothing. LABRADOR_TEST_BROWSER_ARGS appends more, space-separated.
// Windows headless processes also disable native-window occlusion tracking:
// desktop covering can otherwise stall their animation callbacks. Browser tab
// visibility remains in effect; callback timing does not measure display pacing.

import { mkdtempSync, rmSync, mkdirSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join, relative, resolve, sep } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { DevTools, browser_version, is_navigation_race } from './devtools.mjs';
import { close_server, exited } from './page_harness.mjs';
import { hide_extension_script } from '../render/web/webgl_extension.mjs';
import { chromium_arguments, launch, serve } from './chromium_process.mjs';
import {
	RENDERER_EXPRESSION,
	activate_page,
	bounded,
	cleanup_input_driver,
	collect_expression,
	driver_page_api,
	evaluate,
	extension_present_expression,
	heap_line,
	key_event,
	page_diagnostic,
	run_sample,
	sample_hook,
	unexcused_browser_complaints,
	wait,
} from './chromium_driver.mjs';

export {
	chromium_arguments,
	activate_page,
	driver_page_api,
	page_diagnostic,
	cleanup_input_driver,
	heap_line,
	unexcused_browser_complaints,
};

export async function poll_until_ready(evaluate_fn, expression,
	{ is_stopped = () => false, wait_fn = wait, interval_ms = 50 } = {}) {
	while (!is_stopped()) {
		try {
			if (await evaluate_fn(expression) === true) {
				return true;
			}
		} catch (error) {
			if (!is_navigation_race(error)) {
				throw error;
			}
		}
		if (is_stopped()) {
			return false;
		}
		await wait_fn(interval_ms);
	}
	return false;
}

// The run's options, and the paths and deadline that follow from them: set
// from the command line at the bottom of this file, before run() starts.
let options;
let root;
let page_name;
let timeout_ms;

// Every option either form takes. Any other name is refused rather than
// ignored, so a misspelt option reaches the usage message.
const OPTION_NAMES = new Set(['browser', 'page', 'collect', 'collect-dir', 'timeout', 'browser-warnings',
	'hide-extension', 'input', 'quit-keys', 'frames', 'sample-input', 'emulate-media',
	'expect-console', 'root', 'cpu-throttle', 'network', 'query', 'browser-mode']);

// --network's profiles: latency in ms, throughput in bytes per second. The
// figures are Chrome DevTools' presets of the same names (its
// NetworkManager.ts), stated here so that a run names what it applied rather
// than what a later Chrome means by the name.
export const NETWORK_PROFILES = Object.freeze({
	'slow-4g': Object.freeze({ latency: 562.5, downloadThroughput: 1.6 * 1000 * 1000 / 8 * 0.9,
		uploadThroughput: 750 * 1000 / 8 * 0.9 }),
	'fast-4g': Object.freeze({ latency: 165, downloadThroughput: 9 * 1000 * 1000 / 8 * 0.9,
		uploadThroughput: 1.5 * 1000 * 1000 / 8 * 0.9 }),
	'slow-3g': Object.freeze({ latency: 2000, downloadThroughput: 500 * 1000 / 8 * 0.8,
		uploadThroughput: 500 * 1000 / 8 * 0.8 }),
});

export const USAGE =
	'usage: node run_page.mjs --browser <chrome> --page <file.html> ' +
	'[--collect <folder>] [--timeout <seconds>] ' +
	'[--browser-warnings fail] [--hide-extension <name>] ' +
	'[--input <script.mjs>]\n' +
	'       node run_page.mjs --browser <chrome> --page <file.html> ' +
	'--quit-keys <code,...> [--frames <n>] [--timeout <seconds>] ' +
	'[--sample-input fixed-step]\n' +
	'  either form: [--emulate-media <feature>=<value>] [--expect-console <text>] ' +
	'[--root <folder>] [--cpu-throttle <rate>] [--network <profile>] ' +
	'[--query <name=value&...>] [--browser-mode headless|headed]\n';

// A command line the runner cannot run: it exits 2 with USAGE, before
// anything is started.
export class UsageError extends Error {}

function fail_usage(why) {
	throw new UsageError(why);
}

export function parse_arguments(argv) {
	const parsed = {};
	for (let i = 0; i < argv.length; i += 2) {
		if (!argv[i].startsWith('--') || i + 1 >= argv.length) {
			fail_usage(`unexpected argument "${argv[i]}"`);
		}
		if (!OPTION_NAMES.has(argv[i].slice(2))) {
			fail_usage(`unknown option ${argv[i]}`);
		}
		parsed[argv[i].slice(2)] = argv[i + 1];
	}
	if (!parsed.browser || !parsed.page) {
		fail_usage('--browser and --page are required');
	}
	if (parsed['browser-mode'] !== undefined && !['headless', 'headed'].includes(parsed['browser-mode'])) {
		fail_usage('--browser-mode takes headless or headed');
	}
	parsed.headed = parsed['browser-mode'] === 'headed';
	if (parsed['browser-warnings'] !== undefined &&
		parsed['browser-warnings'] !== 'fail') {
		fail_usage('--browser-warnings takes one value, "fail"');
	}
	if (parsed['quit-keys'] !== undefined) {
		if (parsed.input !== undefined) {
			fail_usage('--quit-keys and --input are mutually exclusive; choose one form');
		}
		if (parsed.collect !== undefined || parsed['browser-warnings'] !== undefined) {
			fail_usage('--quit-keys takes neither --collect nor --browser-warnings; ' +
				'a sample\'s page fails on any warning already');
		}
		parsed.keys = parsed['quit-keys'].split(',').filter((code) => code.length > 0);
		if (parsed.keys.length === 0) {
			fail_usage('--quit-keys names at least one key');
		}
		for (const code of parsed.keys) {
			if (key_event(code) === undefined) {
				fail_usage(`--quit-keys: "${code}" is not a key this runner can press`);
			}
		}
		parsed.frame_count = Number(parsed.frames ?? 60);
		if (!Number.isInteger(parsed.frame_count) || parsed.frame_count < 1) {
			fail_usage('--frames takes a whole number of frames, at least one');
		}
	} else if (parsed.frames !== undefined) {
		fail_usage('--frames is for a sample\'s page, with --quit-keys');
	}
	if (parsed['sample-input'] !== undefined &&
		(parsed['sample-input'] !== 'fixed-step' || !parsed.keys)) {
		fail_usage('--sample-input fixed-step requires --quit-keys and a development-page input hook');
	}
	parsed.sampled_input = parsed['sample-input'] === 'fixed-step';
	if (parsed['emulate-media'] !== undefined) {
		const [name, value] = parsed['emulate-media'].split('=');
		if (!name || value === undefined) {
			fail_usage(`--emulate-media takes <feature>=<value>, not "${parsed['emulate-media']}"`);
		}
		parsed.media = { name, value };
	}
	if (parsed['cpu-throttle'] !== undefined) {
		parsed.cpu_rate = Number(parsed['cpu-throttle']);
		if (!Number.isFinite(parsed.cpu_rate) || parsed.cpu_rate < 1 || parsed.cpu_rate > 20) {
			fail_usage(`--cpu-throttle takes a slowdown factor from 1 to 20, not "${parsed['cpu-throttle']}"`);
		}
	}
	if (parsed.network !== undefined) {
		if (!Object.hasOwn(NETWORK_PROFILES, parsed.network)) {
			fail_usage(`--network takes one of ${Object.keys(NETWORK_PROFILES).join(', ')}, not "${parsed.network}"`);
		}
		parsed.network_conditions = { offline: false, ...NETWORK_PROFILES[parsed.network] };
	}
	if (parsed.query !== undefined && !/^[A-Za-z0-9_=&-]+$/.test(parsed.query)) {
		fail_usage(`--query takes letters, digits, _, -, = and & only, not "${parsed.query}"`);
	}
	parsed.page_query = parsed.query === undefined ? '' : `?${parsed.query}`;
	parsed.page_path = resolve(parsed.page);
	parsed.root_path = parsed.root === undefined ? dirname(parsed.page_path) : resolve(parsed.root);
	if (!parsed.page_path.startsWith(parsed.root_path + sep)) {
		fail_usage(`--page ${parsed.page_path} is not inside --root ${parsed.root_path}`);
	}
	// The page's path under the served root, as a URL path.
	parsed.page_name = relative(parsed.root_path, parsed.page_path).split(sep).map(encodeURIComponent).join('/');
	parsed.timeout_ms = Number(parsed.timeout ?? 300) * 1000;
	if (!Number.isFinite(parsed.timeout_ms) || parsed.timeout_ms < 1000) {
		fail_usage(`--timeout must be a finite number >= 1, not "${parsed.timeout}"`);
	}
	return parsed;
}

async function run() {
	let input_driver;
	let server;
	let profile;
	let child;
	let stopped = false;
	let exit_code = 1;
	const browser_complaints = [];
	// What a sample's page is failed by: everything above, and the page's own
	// console errors and warnings and uncaught exceptions as well.
	const sample_complaints = { count: 0 };
	let devtools;
	let browser = 'unknown (DevTools did not answer)';
	let diagnostics = () => 'browser not launched\n';
	// Every console message the page logged, for --expect-console.
	const console_heard = [];
	try {
		input_driver = options.input === undefined ? undefined :
			await import(pathToFileURL(resolve(options.input)).href);
		server = await serve(root);
		const url = `http://127.0.0.1:${server.address().port}/${page_name}`;
		profile = mkdtempSync(join(tmpdir(), 'labrador-browser-'));
		const launched = launch(options.browser, profile, options.headed);
		child = launched.child;
		const endpoint = launched.endpoint;
		diagnostics = launched.diagnostics;
		process.stdout.write(`run_page: browser mode: ${options.headed ? 'headed' : 'headless'}\n`);

		devtools = new DevTools(await bounded(endpoint, 30000, () => {
			throw new Error('the browser did not open its DevTools port within 30 s');
		}));
		await devtools.opened();
		browser = await bounded(browser_version(devtools), 10000, () => {
			throw new Error('Browser.getVersion did not answer within 10 s');
		});

		// ONE DEADLINE FROM HERE, the setup included: a browser that stops
		// answering while its page is attached, enabled, prepared or
		// navigated fails the run in the time a page that never finishes
		// does, rather than holding it until ctest's own timeout.
		const deadline = Date.now() + timeout_ms;
		const left = () => Math.max(1, deadline - Date.now());
		const setup = (method, params = {}, session_id = undefined) =>
			devtools.send(method, params, session_id, { timeout_ms: left() });

		const { targetInfos } = await setup('Target.getTargets');
		const page = targetInfos.find((target) => target.type === 'page');
		if (!page) {
			throw new Error('the browser opened no page');
		}
		const { sessionId: session } = await setup('Target.attachToTarget',
			{ targetId: page.targetId, flatten: true });
		const monitored_sessions = new Set();
		const page_api = driver_page_api(devtools, session, page.targetId, monitored_sessions,
			options.headed ? 'headed' : 'headless');
		const complaint = (source, level, text, detail = {}) => {
			if (input_driver?.expected_complaint?.({ source, level, text, ...detail }) === true) {
				process.stdout.write(`run_page: expected ${source} diagnostic: ${text}\n`);
				return;
			}
			sample_complaints.count++;
			if (source === 'browser') { browser_complaints.push(text); }
		};

		devtools.on((message) => page_diagnostic(message, monitored_sessions, {
			complaint, console_heard,
			write_out: (text) => process.stdout.write(text),
			write_error: (text) => process.stderr.write(text),
			crashed: (why) => devtools.refuse_all(why),
		}));
		await setup('Inspector.enable', {}, session);
		await setup('Runtime.enable', {}, session);
		await setup('Log.enable', {}, session);
		await activate_page(setup, session);
		if (input_driver?.prepare) {
			await bounded(input_driver.prepare(page_api), left(), () => {
				throw new Error(`the input driver's prepare did not finish within ${timeout_ms / 1000} s`);
			});
		}
		if (options.media) {
			const { name, value } = options.media;
			await setup('Emulation.setEmulatedMedia',
				{ features: [{ name, value }] }, session);
			process.stdout.write(`run_page: emulating ${name}: ${value}\n`);
		}
		if (options.cpu_rate !== undefined) {
			await setup('Emulation.setCPUThrottlingRate', { rate: options.cpu_rate }, session);
			process.stdout.write(`run_page: CPU throttled ${options.cpu_rate}x ` +
				'(desktop emulation, not a device)\n');
		}
		if (options.network_conditions) {
			await setup('Network.enable', {}, session);
			await setup('Network.emulateNetworkConditions', options.network_conditions, session);
			process.stdout.write(`run_page: network ${options.network} ` +
				`${JSON.stringify(options.network_conditions)} (desktop emulation, not a device)\n`);
		}
		if (options['hide-extension']) {
			const hidden_name = JSON.stringify(options['hide-extension']);
			await setup('Page.addScriptToEvaluateOnNewDocument', {
				source: `(() => {
					const state = { contexts: 0, leaked: false };
					window.__labradorHiddenExtCheck = state;
					const origGet = HTMLCanvasElement.prototype.getContext;
					HTMLCanvasElement.prototype.getContext = function (...args) {
						const ctx = origGet.apply(this, args);
						if (args[0] === 'webgl2' && ctx) {
							state.contexts++;
							const ext = ctx.getExtension(${hidden_name});
							const list = ctx.getSupportedExtensions();
							if (ext !== null || (Array.isArray(list) && list.includes(${hidden_name}))) {
								state.leaked = true;
							}
						}
						return ctx;
					};
				})();\n` + hide_extension_script(options['hide-extension']),
			}, session);
			process.stdout.write(`run_page: hiding ${options['hide-extension']} from the page\n`);
		}
		if (options.keys) {
			await setup('Page.addScriptToEvaluateOnNewDocument',
				{ source: sample_hook(options.sampled_input) }, session);
			// A headless page is never the focused window, and a key goes to
			// the focused element of a focused window or nowhere.
			await setup('Emulation.setFocusEmulationEnabled',
				{ enabled: true }, session);
		}
		await setup('Page.navigate', { url }, session);

		// The navigation commits before the page's first script runs, so the
		// promise is waited for until it exists and then awaited. ONE DEADLINE
		// FOR THE WHOLE OF IT, because a page whose main thread never yields
		// answers neither question, and an evaluate that is never answered
		// would otherwise hold the run past any check made between them.
		const finished = input_driver?.ready !== undefined ? new Promise(() => {}) : options.keys
			? (async () => {
				const ready = await poll_until_ready(
					(expression) => evaluate(devtools, session, expression),
					`typeof window.labradorRun === 'object' && location.href === ${JSON.stringify(url)}`,
					{ is_stopped: () => stopped },
				);
				if (!ready) { return { abort: 'stopped' }; }
				return run_sample(devtools, session, options, sample_complaints, () => stopped);
			})()
			: (async () => {
				const ready = await poll_until_ready(
					(expression) => evaluate(devtools, session, expression),
					`typeof window.labradorExit === 'object' && location.href === ${JSON.stringify(url)}`,
					{ is_stopped: () => stopped },
				);
				if (!ready) { return { abort: 'stopped' }; }
				return evaluate(devtools, session, 'window.labradorExit', true);
			})();
		// Settled after a timeout has already won, it has nobody to tell.
		finished.catch(() => {});

		// The input script, started once the page's first script has run and
		// raced against the page's own end: a page that never exits is
		// finished by its script, and a script still waiting on a page that
		// has failed is not waited for.
		const driven = options.input === undefined ? new Promise(() => {}) :
			(async () => {
				const ready = input_driver.ready ?? "typeof window.labradorExit === 'object'";
				const loaded = await poll_until_ready(
					(expression) => evaluate(devtools, session, expression),
					`(${ready}) && location.href === ${JSON.stringify(url)}`,
					{ is_stopped: () => stopped },
				);
				if (!loaded) { return { abort: 'stopped' }; }
				await input_driver.default(page_api);
				return { code: 0 };
			})().catch((error) => ({ failed: error.stack ?? String(error) }));

		const page_end = options.input === undefined ? finished :
			finished.then((ended) => (ended.code === 0 ? new Promise(() => {}) : ended));
		const outcome = await bounded(
			Promise.race([page_end, driven]),
			left(),
			() => ({ timeout: true }),
		);
		stopped = true;

		if (outcome.timeout) {
			process.stderr.write(`run_page: ${page_name} did not finish within ${timeout_ms / 1000} s\n`);
		} else if (outcome.failed !== undefined) {
			process.stderr.write(`run_page: ${page_name} failed its input script: ${outcome.failed}\n`);
		} else if (outcome.abort !== undefined) {
			process.stderr.write(`run_page: ${page_name} aborted: ${outcome.abort}\n`);
		} else if (!Number.isInteger(outcome.code)) {
			// process.exit(undefined) is a pass, so a page that settled with no
			// code - a runtime exit that lost it, or a shell that resolved the
			// promise some other way - would pass without having said so.
			process.stderr.write(`run_page: ${page_name} ended with no exit code ` +
				`(${JSON.stringify(outcome.code)}), which is a failure\n`);
		} else {
			exit_code = outcome.code;
		}

		if (options['expect-console'] !== undefined &&
			!console_heard.some((text) => text.includes(options['expect-console']))) {
			process.stderr.write(`run_page: the page logged no console message containing ` +
				`"${options['expect-console']}", which --expect-console requires\n`);
			exit_code = exit_code === 0 ? 1 : exit_code;
		}
		const unexcused = unexcused_browser_complaints(browser_complaints, console_heard);
		if (options['browser-warnings'] === 'fail' && unexcused.length < browser_complaints.length) {
			process.stdout.write(`run_page: excused ${browser_complaints.length - unexcused.length} ` +
				'browser warning(s) for context losses the page reported as unasked\n');
		}
		if (options['browser-warnings'] === 'fail' && unexcused.length > 0) {
			process.stderr.write(`run_page: the browser logged ${unexcused.length} ` +
				'warning(s) or error(s), and --browser-warnings fail counts each as a failure\n');
			exit_code = exit_code === 0 ? 1 : exit_code;
		}
		if (input_driver?.strict_complaints === true && sample_complaints.count > 0) {
			process.stderr.write(`run_page: the input page logged ${sample_complaints.count} ` +
				'unexpected error(s) or warning(s)\n');
			exit_code = exit_code === 0 ? 1 : exit_code;
		}

		// A page that timed out is one whose main thread may never answer
		// again, so it is asked nothing more; one that finished is asked with
		// a deadline of its own all the same.
		const asked = (expression, otherwise) => bounded(
			evaluate(devtools, session, expression),
			10000,
			() => otherwise,
		);

		if (options.collect && !outcome.timeout) {
			const files = await asked(collect_expression(options.collect), {});
			const names = Object.keys(files);
			if (names.length > 0) {
				const folder = options['collect-dir'] ?? basename(options.collect);
				if (!folder || folder === '.' || folder === '..' || !/^[A-Za-z0-9_.-]+$/.test(folder)) {
					throw new Error(`Invalid --collect directory name: ${options['collect-dir'] ?? options.collect}`);
				}
				const into = join(root, folder);
				mkdirSync(into, { recursive: true });
				for (const name of names) {
					if (!/^[A-Za-z0-9_.-]+$/.test(name) || name === '.' || name === '..' ||
						name.includes('..') || typeof files[name] !== 'string') {
						throw new Error(`Invalid collected artifact name or data: ${name}`);
					}
					writeFileSync(join(into, name), Buffer.from(files[name], 'base64'));
				}
				process.stderr.write(`run_page: ${names.length} file(s) from ${options.collect} written to ${into}\n`);
			}
		}

		if (options['hide-extension'] && !outcome.timeout) {
			const present = await asked(
				extension_present_expression(options['hide-extension']), true);
			if (present !== false) {
				process.stderr.write(`run_page: ${options['hide-extension']} was ` +
					'still offered to the page, so this run did not test its absence\n');
				exit_code = exit_code === 0 ? 1 : exit_code;
			}
		}

		if (!outcome.timeout) {
			const renderer = await asked(RENDERER_EXPRESSION,
				'unknown (the page did not answer)');
			process.stdout.write(`run_page: browser: ${browser}\n`);
			process.stdout.write(`run_page: WebGL2 renderer: ${renderer}\n`);
		} else {
			process.stdout.write(`run_page: browser: ${browser}\n`);
		}
	} catch (error) {
		process.stderr.write(`run_page: browser: ${browser}\n`);
		process.stderr.write(`run_page: ${error.message}\n`);
		process.stderr.write(`run_page: browser receipt: ${diagnostics()}`);
		exit_code = 1;
	} finally {
		stopped = true;
		if (!await bounded(
			cleanup_input_driver(input_driver, (text) => process.stderr.write(text)),
			10000,
			() => { process.stderr.write('run_page: input driver cleanup timed out\n'); return false; })) {
			exit_code = 1;
		}
		if (devtools) {
			await bounded(devtools.send('Browser.close').catch(() => {}), 3000, () => {});
			devtools.close();
		}
		// A browser that has already gone, crashed or refused its endpoint,
		// is not waited for: its 'exit' has been and will not come again.
		if (child && !(await exited(child, 5000))) {
			child.kill();
			await exited(child, 5000);
		}
		if (server) {
			await close_server(server);
		}
		// The profile can stay locked for a moment after the browser exits on
		// Windows; a leftover temporary folder is not worth failing a run for.
		if (profile) {
			for (let attempt = 0; attempt < 10; attempt++) {
				try {
					rmSync(profile, { recursive: true, force: true });
					break;
				} catch {
					await wait(200);
				}
			}
		}
	}
	return exit_code;
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
	try {
		options = parse_arguments(process.argv.slice(2));
	} catch (error) {
		if (!(error instanceof UsageError)) { throw error; }
		process.stderr.write(`run_page: ${error.message}\n${USAGE}`);
		process.exitCode = 2;
	}
	if (options) {
		({ root_path: root, page_name, timeout_ms } = options);
		page_name += options.page_query;
		process.exitCode = await run();
	}
}
