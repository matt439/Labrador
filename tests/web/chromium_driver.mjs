import { frames_expression, module_hook, wasm_memory_hook } from './page_harness.mjs';
import { press_sample_key, SAMPLE_INPUT_HOOK } from './sample_key.mjs';

// What Input.dispatchKeyEvent needs for a KeyboardEvent.code: the key it
// types and the Windows virtual-key code, which is how Chromium tells the
// keys apart. The keys a sample's way out uses, and the letters.
export function key_event(code) {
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

function console_text(args) {
	return args.map((argument) => {
		if (argument.value !== undefined) {
			return String(argument.value);
		}
		return argument.description ?? argument.type;
	}).join(' ');
}

export function wait(ms) {
	return new Promise((done) => setTimeout(done, ms));
}

export async function evaluate(devtools, session, expression, await_promise = false,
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

// A note the WebGL implementation logs about its own cost, not about anything
// the page did wrong. ANGLE over SwiftShader, which is what a machine with no
// GPU draws with, logs "GPU stall due to ReadPixels" as a warning four times
// for a sample whose code reads nothing back; the readback is the browser's
// own. It is printed with the rest and counted against nobody, and a driver
// message of any other type still counts.
const PERFORMANCE_NOTE = /GL Driver Message \([^,]*, Performance,/;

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
export function collect_expression(folder) {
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

// Whether the page created at least one WebGL2 context and `name` stayed hidden
// across both getExtension() and getSupportedExtensions().
export function extension_present_expression(name) {
	return `(() => {
		const observed = window.__labradorHiddenExtCheck;
		if (observed) {
			if (observed.contexts === 0) { return true; }
			return observed.leaked === true;
		}
		const gl = document.createElement('canvas').getContext('webgl2');
		if (!gl) { return true; }
		const supported = gl.getSupportedExtensions();
		return gl.getExtension(${JSON.stringify(name)}) !== null ||
			(Array.isArray(supported) && supported.includes(${JSON.stringify(name)}));
	})()`;
}

// Which WebGL2 implementation this browser hands a page, asked of a canvas of
// its own so that it answers whatever the test did to its own contexts.
export const RENDERER_EXPRESSION = `(() => {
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
export function sample_hook(sampled_input) {
	return `(() => {
	const heard = { initialized: false, quit: false, errors: [], has_quit: false };
	heard.input = ${sampled_input ? SAMPLE_INPUT_HOOK : 'undefined'};
	window.labradorRun = heard;
	window.labradorRunMemories = [];
	${wasm_memory_hook('window.labradorRunMemories')}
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

// A sample's page, from the runtime to Module.onQuit. Returns an outcome in
// the shape the test page's wait gives: a code, or an abort with the reason.
export async function bounded(promise, ms, on_timeout) {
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

export async function run_sample(devtools, session, options, complaints, is_stopped) {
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
