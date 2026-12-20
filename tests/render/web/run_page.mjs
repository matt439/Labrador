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
// (tests/app/CMakeLists.txt), and for each sample's development page (the
// root CMakeLists.txt). A browser build's other tests run under Node, which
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

import { spawn } from 'node:child_process';
import { mkdtempSync, rmSync, readFileSync, statSync, mkdirSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { basename, dirname, extname, join, normalize, relative, resolve, sep } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { CONTENT_TYPES } from '../../../website/acceptance/server.mjs';
import { DevTools, browser_version } from './devtools.mjs';
import { close_server, exited, module_hook } from './page_harness.mjs';
import { press_sample_key, SAMPLE_INPUT_HOOK } from './sample_key.mjs';
import { hide_extension_script } from './webgl_extension.mjs';

// The run's options, and the paths and deadline that follow from them: set
// from the command line at the bottom of this file, before run() starts.
let options;
let root;
let page_name;
let timeout_ms;

// Every option either form takes. Any other name is refused rather than
// ignored, so a misspelt option reaches the usage message.
const OPTION_NAMES = new Set(['browser', 'page', 'collect', 'timeout', 'browser-warnings',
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

// What Input.dispatchKeyEvent needs for a KeyboardEvent.code: the key it
// types and the Windows virtual-key code, which is how Chromium tells the
// keys apart. The keys a sample's way out uses, and the letters.
function key_event(code) {
	const named = {
		Escape: { key: 'Escape', vk: 27 },
		Enter: { key: 'Enter', vk: 13 },
		Space: { key: ' ', vk: 32 },
		ArrowLeft: { key: 'ArrowLeft', vk: 37 },
		ArrowUp: { key: 'ArrowUp', vk: 38 },
		ArrowRight: { key: 'ArrowRight', vk: 39 },
		ArrowDown: { key: 'ArrowDown', vk: 40 },
	};
	if (Object.hasOwn(named, code)) {
		return { code, ...named[code] };
	}
	const letter = /^Key([A-Z])$/.exec(code);
	if (letter) {
		return { code, key: letter[1].toLowerCase(), vk: letter[1].charCodeAt(0) };
	}
	return undefined;
}

function serve(directory) {
	const server = createServer((request, response) => {
		let wanted;
		try {
			wanted = decodeURIComponent(new URL(request.url, 'http://x').pathname);
		} catch {
			response.writeHead(400).end();
			return;
		}
		// A browser asks every origin for an icon the page never names. A
		// development page has none and needs none, and the 404 would be a
		// browser error that a sample's run counts as a failure of the page.
		if (wanted === '/favicon.ico') {
			response.writeHead(204).end();
			return;
		}
		const file = normalize(join(directory, wanted));
		if (!file.startsWith(directory + sep)) {
			response.writeHead(403).end();
			return;
		}
		try {
			if (!statSync(file).isFile()) {
				throw new Error('not a file');
			}
			response.writeHead(200, {
				'Content-Type': CONTENT_TYPES[extname(file)] ?? 'application/octet-stream',
				'Cache-Control': 'no-store',
			});
			response.end(readFileSync(file));
		} catch {
			response.writeHead(404).end();
		}
	});
	return new Promise((ready) => {
		server.listen(0, '127.0.0.1', () => ready(server));
	});
}

export function chromium_arguments(profile, extra = [], platform = process.platform, headed = false) {
	return [
		...(headed ? [] : ['--headless=new']),
		'--remote-debugging-port=0',
		`--user-data-dir=${profile}`,
		'--no-first-run',
		'--no-default-browser-check',
		'--disable-extensions',
		'--enable-unsafe-swiftshader',
		...(platform === 'win32' && !headed ? ['--disable-features=CalculateNativeWinOcclusion'] : []),
		...extra,
		'about:blank',
	];
}

// The browser, and the DevTools endpoint it prints on stderr once it is
// listening. The port is the browser's choice, so two runs never collide.
function launch(browser, profile, headed) {
	const extra = (process.env.LABRADOR_TEST_BROWSER_ARGS ?? '')
		.split(' ').filter((argument) => argument.length > 0);
	const child = spawn(browser, chromium_arguments(profile, extra, process.platform, headed),
		{ stdio: ['ignore', 'ignore', 'pipe'] });

	// The last 16 KiB the browser wrote to stderr: where its endpoint is
	// found, and what a failure reports.
	let stderr_tail = '';
	const diagnostics = () => `pid=${child.pid ?? 'unavailable'}, ` +
		`exit=${child.exitCode ?? 'not reported'}, signal=${child.signalCode ?? 'none'}\n` +
		`last browser stderr (at most 16 KiB):\n${stderr_tail || '(empty)'}\n`;
	const endpoint = new Promise((found, refused) => {
		child.stderr.on('data', (chunk) => {
			stderr_tail = (stderr_tail + chunk.toString()).slice(-16384);
			const match = stderr_tail.match(/DevTools listening on (ws:\/\/\S+)[ \t]*\r?\n/);
			if (match) {
				found(match[1]);
			}
		});
		child.on('error', refused);
		child.on('exit', (code) => refused(new Error(
			`the browser exited (${code}) before it was listening:\n${stderr_tail}`)));
	});
	return { child, endpoint, diagnostics };
}

function console_text(args) {
	return args.map((argument) => {
		if (argument.value !== undefined) {
			return String(argument.value);
		}
		return argument.description ?? argument.type;
	}).join(' ');
}

function wait(ms) {
	return new Promise((done) => setTimeout(done, ms));
}

async function evaluate(devtools, session, expression, await_promise = false,
	user_gesture = false) {
	const answer = await devtools.send('Runtime.evaluate', {
		expression,
		awaitPromise: await_promise,
		returnByValue: true,
		userGesture: user_gesture,
	}, session);
	if (answer.exceptionDetails) {
		throw new Error(answer.exceptionDetails.exception?.description ??
			answer.exceptionDetails.text);
	}
	return answer.result.value;
}

// Activate the browser's view, which is separate from DOM focus emulation.
// Fullscreen requests require that view to have focus even when the renderer
// reports document.hasFocus() and an active user gesture.
export async function activate_page(send, session) {
	await send('Page.enable', {}, session);
	await send('Page.bringToFront', {}, session);
}

// Child frames can live in another renderer process. Binding their commands
// and events explicitly keeps them out of the top document's execution context,
// while retaining their diagnostics in the same run.
export function driver_page_api(devtools, session, target_id, monitored_sessions, browser_mode = 'headless') {
	monitored_sessions.add(session);
	return {
		evaluate: (expression, { user_gesture = false } = {}) =>
			evaluate(devtools, session, expression, true, user_gesture),
		send: (method, params = {}) => devtools.send(method, params, session),
		send_browser: (method, params = {}) => devtools.send(method, params),
		target_id,
		browser_mode,
		on: (listener) => devtools.on((message) => {
			if (message.sessionId === session) { listener(message); }
		}),
		child_session: (child) => {
			if (typeof child !== 'string' || child.length === 0) {
				throw new Error('child_session needs an attached session id');
			}
			return driver_page_api(devtools, child, undefined, monitored_sessions, browser_mode);
		},
		wait,
	};
}

// Uses the same diagnostic path for the top page and explicitly registered
// out-of-process frames. The protocol tests supply sinks without a browser.
export function page_diagnostic(message, monitored_sessions, { complaint, console_heard,
	write_out, write_error, crashed }) {
	if (!monitored_sessions.has(message.sessionId)) return;
	if (message.method === 'Runtime.consoleAPICalled') {
		const text = console_text(message.params.args) + '\n';
		const type = message.params.type;
		console_heard.push(text);
		if (type === 'error' || type === 'warning' || type === 'assert') {
			write_error(text);
			complaint('console', type, text.trimEnd());
		} else {
			write_out(text);
		}
	} else if (message.method === 'Runtime.exceptionThrown') {
		const details = message.params.exceptionDetails;
		const text = details.exception?.description ?? details.text;
		write_error(`run_page: uncaught: ${text}\n`);
		complaint('exception', 'error', text);
	} else if (message.method === 'Inspector.targetCrashed') {
		crashed('the page crashed');
	} else if (message.method === 'Log.entryAdded') {
		const entry = message.params.entry;
		const where = entry.url ? ` (${entry.url})` : '';
		write_error(`run_page: browser ${entry.level}: ${entry.text}${where}\n`);
		if ((entry.level === 'warning' || entry.level === 'error') && !PERFORMANCE_NOTE.test(entry.text)) {
			complaint('browser', entry.level, entry.text, { url: entry.url });
		}
	}
}

export async function cleanup_input_driver(driver, write_error) {
	try {
		await driver?.cleanup?.();
		return true;
	} catch (error) {
		write_error(`run_page: input cleanup: ${error.message}\n`);
		return false;
	}
}

// The files under `folder` in the page's file system, base64-encoded. Empty if
// the folder was never made, which is the passing case.
//
// THE PATH IS WALKED WITH readdir FROM THE ROOT rather than looked up, because
// a lookup that misses builds an FS.ErrnoError, which in a debug build asks
// the module for strerror - and the module has exited by now, so a miss aborts
// it. A directory listing of a folder that exists cannot miss.
function collect_expression(folder) {
	return `(() => {
		const out = Object.create(null);
		const fs = (typeof Module !== 'undefined') ? Module.FS : undefined;
		if (!fs) { return out; }
		let at = '/';
		for (const part of ${JSON.stringify(folder)}.split('/').filter((p) => p.length > 0)) {
			if (!fs.readdir(at).includes(part)) { return out; }
			at = at === '/' ? '/' + part : at + '/' + part;
		}
		const names = fs.readdir(at);
		for (const name of names) {
			if (name === '.' || name === '..') { continue; }
			const bytes = fs.readFile(at + '/' + name);
			let text = '';
			for (let i = 0; i < bytes.length; i += 0x8000) {
				text += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
			}
			out[name] = btoa(text);
		}
		return out;
	})()`;
}

// Whether a context made now still offers `name`.
function extension_present_expression(name) {
	return `(() => {
		const gl = document.createElement('canvas').getContext('webgl2');
		return gl ? gl.getExtension(${JSON.stringify(name)}) !== null : false;
	})()`;
}

// Which WebGL2 implementation this browser hands a page, asked of a canvas of
// its own so that it answers whatever the test did to its own contexts.
const RENDERER_EXPRESSION = `(() => {
	const gl = document.createElement('canvas').getContext('webgl2');
	if (!gl) { return 'no WebGL2 context'; }
	const info = gl.getExtension('WEBGL_debug_renderer_info');
	return info ? gl.getParameter(info.UNMASKED_RENDERER_WEBGL)
		: gl.getParameter(gl.RENDERER);
})()`;

// Evaluated in a sample's page before any of its own scripts: module_hook
// (page_harness.mjs) says how it hears the page's Module. What it hears is in
// window.labradorRun, with the input protocol's state for --sample-input.
// Each WebAssembly.Memory the module's instantiation exports is held, weakly,
// in window.labradorRunMemories, so that HEAP_EXPRESSION can read its size.
function sample_hook(sampled_input) {
	return `(() => {
	const heard = { initialized: false, quit: false, errors: [], has_quit: false };
	heard.input = ${sampled_input ? SAMPLE_INPUT_HOOK : 'undefined'};
	window.labradorRun = heard;
	window.labradorRunMemories = [];
	for (const name of ['instantiate', 'instantiateStreaming']) {
		const original = WebAssembly[name];
		WebAssembly[name] = async function (...args) {
			const result = await original.apply(this, args);
			for (const value of Object.values((result.instance ?? result).exports)) {
				if (value instanceof WebAssembly.Memory) {
					window.labradorRunMemories.push(new WeakRef(value));
				}
			}
			return result;
		};
	}
	${module_hook('labradorRunHooked', 'if (heard.input) { value.labradorTestInput = heard.input; }')}
})()`;
}

// The byte length of each module heap the page instantiated, in order, or
// null for one already collected. Printed, never compared: the heap grows
// (cmake/settings.cmake), and no figure yet says how much is too much.
const HEAP_EXPRESSION = `(window.labradorRunMemories ?? [])
	.map((memory) => memory.deref()?.buffer.byteLength ?? null)`;

export function heap_line(when, sizes) {
	const text = sizes.length === 0 ? 'no module heap was seen' : sizes.map((bytes) =>
		(bytes === null ? 'collected' : `${bytes} bytes (${(bytes / 1048576).toFixed(2)} MiB)`)).join(', ');
	return `run_page: wasm heap ${when}: ${text}\n`;
}

function frames_expression(count) {
	return `new Promise((done) => {
		let left = ${count};
		const step = () => { if (--left <= 0) { done(true); } else { requestAnimationFrame(step); } };
		requestAnimationFrame(step);
	})`;
}

// A sample's page, from the runtime to Module.onQuit. Returns an outcome in
// the shape the test page's wait gives: a code, or an abort with the reason.
async function bounded(promise, ms, on_timeout) {
	let timer;
	try {
		return await Promise.race([
			promise,
			new Promise((resolve_value, reject_value) => {
				timer = setTimeout(() => {
					try {
						resolve_value(on_timeout());
					} catch (error) {
						reject_value(error);
					}
				}, ms);
			}),
		]);
	} finally {
		clearTimeout(timer);
	}
}

async function run_sample(devtools, session, complaints, is_stopped) {
	const heard = () => evaluate(devtools, session, 'window.labradorRun');
	const failed = (state) => {
		const reasons = [];
		if (state && state.errors.length > 0) {
			reasons.push(`Module.onError was called: ${state.errors.join(' | ')}`);
		}
		if (state?.input?.error) {
			reasons.push(`sample input failed: ${state.input.error}`);
		}
		if (complaints.count > 0) {
			reasons.push(`the page or the browser logged ${complaints.count} error(s) or warning(s)`);
		}
		return reasons.length > 0 ? reasons.join('; ') : undefined;
	};

	let state = await heard();
	while (!(state && state.initialized)) {
		if (is_stopped()) { return { abort: 'stopped' }; }
		const why = failed(state);
		if (why) {
			return { abort: `${why}, before the runtime was ready` };
		}
		await wait(50);
		state = await heard();
	}
	if (!state.has_quit) {
		return { abort: 'the page gives the module no Module.onQuit to call' };
	}

	await evaluate(devtools, session, frames_expression(options.frame_count), true);
	process.stdout.write(`run_page: ${options.frame_count} animation frames\n`);
	process.stdout.write(heap_line(`after ${options.frame_count} frames`,
		await evaluate(devtools, session, HEAP_EXPRESSION)));
	let why = failed(await heard());
	if (why) {
		return { abort: why };
	}

	const input_page = {
		send: (method, params) => devtools.send(method, params, session),
		evaluate: (expression) => evaluate(devtools, session, expression, true),
	};
	for (const code of options.keys) {
		const key = key_event(code);
		const event = {
			code: key.code,
			key: key.key,
			windowsVirtualKeyCode: key.vk,
			nativeVirtualKeyCode: key.vk,
		};
		const result = await press_sample_key(input_page, event, { sampled: options.sampled_input });
		for (const phase of result?.phases ?? []) {
			process.stdout.write(`run_page: sampled ${code}: ${JSON.stringify(phase)}\n`);
		}
		process.stdout.write(`run_page: pressed ${code}\n`);
		if (result?.quit) { break; }
	}

	state = await heard();
	while (!state.quit) {
		if (is_stopped()) { return { abort: 'stopped' }; }
		why = failed(state);
		if (why) {
			return { abort: why };
		}
		await wait(50);
		state = await heard();
	}
	process.stdout.write('run_page: Module.onQuit was called\n');

	// A few frames more, so that a failure on the way out is heard too.
	await evaluate(devtools, session, frames_expression(10), true);
	process.stdout.write(heap_line('at quit', await evaluate(devtools, session, HEAP_EXPRESSION)));
	why = failed(await heard());
	return why ? { abort: why } : { code: 0 };
}

// A note the WebGL implementation logs about its own cost, not about anything
// the page did wrong. ANGLE over SwiftShader, which is what a machine with no
// GPU draws with, logs "GPU stall due to ReadPixels" as a warning four times
// for a sample whose code reads nothing back; the readback is the browser's
// own. It is printed with the rest and counted against nobody, and a driver
// message of any other type still counts.
const PERFORMANCE_NOTE = /GL Driver Message \([^,]*, Performance,/;

// A context the browser lost without being asked - its GPU process crashed or
// was restarted under load, as a hosted runner's SwiftShader has done at a
// page's start - is logged as this warning. A page that recognised the loss,
// waited for the context to come back and started its sequence again says so
// on a console line starting with UNASKED_LOSS_REPORT; each such line excuses
// one of these warnings and nothing else. A loss nobody reported still counts.
const UNASKED_LOSS = /^WebGL: CONTEXT_LOST_WEBGL: loseContext: context lost$/;
const UNASKED_LOSS_REPORT = 'unasked context loss:';

// The browser's complaints that are not excused by the page's own reports of
// unasked context losses, from the complaints' texts and every console line.
export function unexcused_browser_complaints(complaint_texts, console_lines) {
	let reports = console_lines.filter((line) => line.startsWith(UNASKED_LOSS_REPORT)).length;
	return complaint_texts.filter((text) => {
		if (reports > 0 && UNASKED_LOSS.test(text)) {
			reports--;
			return false;
		}
		return true;
	});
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
			await setup('Page.addScriptToEvaluateOnNewDocument', {
				source: hide_extension_script(options['hide-extension']),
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
				while (!stopped && await evaluate(devtools, session,
					`typeof window.labradorRun === 'object' && location.href === ${JSON.stringify(url)}`) !== true) {
					await wait(50);
				}
				if (stopped) { return { abort: 'stopped' }; }
				return run_sample(devtools, session, sample_complaints, () => stopped);
			})()
			: (async () => {
				while (!stopped && await evaluate(devtools, session,
					`typeof window.labradorExit === 'object' && location.href === ${JSON.stringify(url)}`) !== true) {
					await wait(50);
				}
				if (stopped) { return { abort: 'stopped' }; }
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
				while (!stopped && await evaluate(devtools, session,
					`(${ready}) && location.href === ${JSON.stringify(url)}`) !== true) {
					await wait(50);
				}
				if (stopped) { return { abort: 'stopped' }; }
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
				const folder = basename(options.collect);
				if (!folder || folder === '.' || folder === '..' || !/^[A-Za-z0-9_.-]+$/.test(folder)) {
					throw new Error(`Invalid --collect directory name: ${options.collect}`);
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
		if (!await cleanup_input_driver(input_driver, (text) => process.stderr.write(text))) exit_code = 1;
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
