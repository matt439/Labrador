// The six development sample pages, WebWindowTests' page and LineSweeper's
// bundle page in Firefox over WebDriver BiDi, separate from Chromium's runner
// (run_page.mjs). No geckodriver, shared profile or security flags, and no
// browser preferences unless --software-webgl asks for its three. The root
// CMakeLists registers each as a ctest entry when configure finds a Firefox.
// On Windows, the observed pre-navigation context setup failures get one
// fresh session after the owned browser and profile finish cleanup.
// LABRADOR_FIREFOX_JOB_HELPER selects the Windows CI job-object supervisor.
//
// node tests/render/web/run_firefox.mjs --browser <firefox.exe>
//   --build-dir out/build/wasm-release --sample minimal [--timeout 60] [--frames 60]
// node tests/render/web/run_firefox.mjs --browser <firefox.exe>
//   --build-dir out/build/wasm-release --test WebWindowTests [--timeout 60]
// node tests/render/web/run_firefox.mjs --browser <firefox.exe>
//   --bundle out/build/wasm-release/web-dist/linesweeper [--timeout 120]
// --test RenderPixelTests runs the golden/readback page. Its WithoutS3tc
// and ThroughPost variants hide S3TC or route draws through the post stage,
// as in Chromium. Each mode saves rejected PNGs to its own folder beside
// the page.
// Any of these takes --software-webgl, with no value.
//
// --software-webgl writes SOFTWARE_WEBGL_PREFERENCES below into the fresh
// profile's user.js, for a Windows machine with no GPU, where Firefox gives a
// page no WebGL context: it overrides the driver blocklist and puts ANGLE's
// Direct3D 11 device on WARP, Windows' software rasteriser, as Chrome's
// SwiftShader stands in on the same machine. It also unmasks the renderer
// string a sample's run logs, so the run shows which device drew. It is
// opt-in: a machine with a GPU runs on its GPU without it. WARP is not the
// device a player's Firefox uses.
//
// --test WebWindowTests runs tests/app/web/window_input.mjs's sequence against
// tests/app/web/window_page.cpp's page with window_input below: the same
// steps and expected logs Chromium's run has, through BiDi's trusted input.
//
// --bundle serves the packaged folder and runs bundle_page.mjs's desktop
// play, forced context loss and restore, quit and replay, with the same
// assertions LineSweeperBundlePageTests makes in Chromium. The runner's own
// server stands in for Chromium's response interception, and bundle_input
// below translates the steps' DevTools input calls to BiDi actions.
//
// Protocol/bootstrap sources (Mozilla's current WebDriver documentation):
// https://developer.mozilla.org/en-US/docs/Web/WebDriver/How_to/Create_BiDi_connection
// https://developer.mozilla.org/en-US/docs/Web/WebDriver/Reference/BiDi/Modules/session/new
// https://developer.mozilla.org/en-US/docs/Web/WebDriver/Reference/BiDi/Modules/input/performActions
// https://w3c.github.io/webdriver-bidi/#command-browsingContext-setViewport
import { spawn } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtempSync, readFileSync, realpathSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join, resolve } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import { drive_window, expected_complaint as window_expected_complaint } from '../../app/web/window_input.mjs';
import { BUNDLE_FILES, bundle_substitute } from './bundle_page.mjs';
import { PIXEL_FILES } from './pixel_artifacts.mjs';
import { FirefoxProtocol } from './firefox_protocol.mjs';
import { SAMPLES, close_server, exited, key_actions, serve_files } from './page_harness.mjs';
import {
	OWNED_FIREFOX_CLEANUP,
	SOFTWARE_WEBGL_PREFERENCES,
	assert_owned_session,
	bidi_endpoint,
	bounded,
	finish_firefox_job,
	firefox_arguments,
	launch_firefox,
	remove_stale_profiles,
	retry_context_setup,
	retryable_context_setup,
	terminate_owned_firefox,
	user_js,
} from './firefox_process.mjs';
import {
	PIXEL_TESTS,
	SAMPLE_HOOK,
	WINDOW_HOOK,
	activate_document,
	assert_software_renderer,
	bundle_input,
	create_test_context,
	drive_bundle,
	drive_pixels,
	drive_sample,
	drive_window_page,
	initial_context,
	is_pixel_test,
	window_input,
} from './firefox_drivers.mjs';

export {
	OWNED_FIREFOX_CLEANUP,
	SAMPLES,
	SAMPLE_HOOK,
	SOFTWARE_WEBGL_PREFERENCES,
	WINDOW_HOOK,
	activate_document,
	assert_owned_session,
	assert_software_renderer,
	bidi_endpoint,
	bundle_input,
	bundle_substitute,
	create_test_context,
	drive_bundle,
	drive_pixels,
	drive_sample,
	drive_window_page,
	finish_firefox_job,
	firefox_arguments,
	initial_context,
	key_actions,
	launch_firefox,
	remove_stale_profiles,
	retry_context_setup,
	retryable_context_setup,
	terminate_owned_firefox,
	user_js,
	window_input,
};

export function parse_options(arguments_) {
	const options = {};
	const allowed = new Set(['browser', 'build-dir', 'sample', 'test', 'bundle', 'timeout', 'frames']);
	for (let index = 0; index < arguments_.length; index += 2) {
		if (arguments_[index] === '--software-webgl') {
			if (options.software_webgl) throw new Error('Invalid or duplicate argument --software-webgl.');
			options.software_webgl = true;
			--index;
			continue;
		}
		const name = arguments_[index].replace(/^--/, '');
		if (!arguments_[index].startsWith('--') || !allowed.has(name) ||
			index + 1 >= arguments_.length || Object.hasOwn(options, name)) {
			throw new Error(`Invalid or duplicate argument ${arguments_[index]}.`);
		}
		options[name] = arguments_[index + 1];
	}
	const named = ['sample', 'test', 'bundle'].filter((name) => options[name] !== undefined);
	const page_named = named.length === 1 && (
		named[0] === 'sample' ? Object.hasOwn(SAMPLES, options.sample) && options['build-dir'] !== undefined :
		named[0] === 'test' ? (options.test === 'WebWindowTests' || is_pixel_test(options.test)) && options['build-dir'] !== undefined &&
			options.frames === undefined :
		options.bundle !== '' && options['build-dir'] === undefined && options.frames === undefined);
	if (!options.browser || !page_named) {
		throw new Error('--browser and one of: --build-dir with --sample ' +
			`(${Object.keys(SAMPLES).join('/')}) or --test WebWindowTests/${Object.keys(PIXEL_TESTS).join('/')} (without --frames); ` +
			'or --bundle <web-dist/linesweeper folder> (without --build-dir or --frames).');
	}
	options.timeout_ms = Number(options.timeout ?? 60) * 1000;
	options.frames = Number(options.frames ?? 60);
	options.software_webgl ??= false;
	if (!Number.isFinite(options.timeout_ms) || options.timeout_ms < 1000 || options.timeout_ms > 600000 ||
		!Number.isInteger(options.frames) || options.frames < 1 || options.frames > 36000) {
		throw new Error('Timeout must be 1-600 seconds; frames must be an integer in 1-36000.');
	}
	return options;
}

function artifact_files(options) {
	if (options.bundle !== undefined) return BUNDLE_FILES.map((name) => join(resolve(options.bundle), name));
	const pixel = is_pixel_test(options.test);
	const [directory, target] = options.test !== undefined ?
		[resolve(options['build-dir'], 'tests', pixel ? 'render' : 'app'), pixel ? 'RenderPixelTests' : options.test] :
		[resolve(options['build-dir'], 'samples', options.sample), SAMPLES[options.sample].target];
	return ['html', 'js', 'wasm'].map((extension) => join(directory, `${target}.${extension}`));
}


async function run_once(options) {
	const files = artifact_files(options);
	// These reads occur only on an explicit CLI run, never on module import.
	// Any denied artifact read stops before launching; there is no alternate path.
	for (const file of files) {
		let bytes;
		try { bytes = readFileSync(file); }
		catch (error) { throw new Error(`readFileSync ${file}: ${error.code ?? error.name}: ${error.message}`); }
		console.log(`Firefox artifact ${file}: ${bytes.length} bytes, sha256=${createHash('sha256').update(bytes).digest('hex')}`);
	}
	let profile;
	let service;
	let launched;
	let protocol;
	let connected = false;
	let failure = null;
	let context_failure = null;
	let profile_removed = false;
	const job_helper = process.platform === 'win32' && process.env.LABRADOR_FIREFOX_JOB_HELPER;
	try {
		remove_stale_profiles(tmpdir());
		profile = mkdtempSync(join(tmpdir(), 'labrador-firefox-'));
		if (options.software_webgl) {
			writeFileSync(join(profile, 'user.js'), user_js(SOFTWARE_WEBGL_PREFERENCES));
			console.log(`Firefox software WebGL preferences: ${JSON.stringify(SOFTWARE_WEBGL_PREFERENCES)}`);
		}
		service = await serve_files(files,
			{ substitute: options.bundle !== undefined ? bundle_substitute : undefined, deny_after_failure: true });
		launched = launch_firefox(options.browser, profile, spawn, job_helper);
		console.log(`Firefox task profile=${profile}, ${job_helper ? 'supervisor ' : ''}pid=${launched.child.pid ?? 'unavailable'}`);
		const endpoint = await bounded(launched.endpoint, 30000, 'Firefox did not report its BiDi endpoint in 30 seconds.');
		protocol = new FirefoxProtocol(endpoint);
		launched.bind(protocol);
		await protocol.opened();
		const session = await protocol.send('session.new', { capabilities: {} });
		assert_owned_session(session.capabilities, profile);
		connected = true;
		console.log(`Firefox session ${session.sessionId}: ${JSON.stringify(session.capabilities)}`);
		const context = await create_test_context(protocol).catch((error) => {
			if (retryable_context_setup(error)) context_failure = error;
			throw error;
		});
		console.log(`Firefox foreground test context created and startup tab closed: ${context}`);
		const driven = is_pixel_test(options.test) ?
			drive_pixels(protocol, context, service.url, { ...options,
				output_dir: join(dirname(files[0]), PIXEL_TESTS[options.test].artifacts) }) : options.bundle !== undefined ?
			drive_bundle(protocol, context, service.url, options) :
			options.test !== undefined ?
				drive_window_page(protocol, context, service.url, drive_window,
					{ ...options, expected_complaint: window_expected_complaint }) :
				drive_sample(protocol, context, service.url, SAMPLES[options.sample], options);
		await bounded(Promise.race([service.failed, driven]),
			options.timeout_ms, 'Firefox page timed out.', () => protocol.fail('Firefox page deadline expired'));
		console.log(is_pixel_test(options.test) ? `Firefox ${options.test}: pixel exit protocol passed.` : options.bundle !== undefined ?
			'Firefox bundle: page protocol passed. No listening or physical-device acceptance.' :
			options.test !== undefined ?
				'Firefox WebWindowTests: input sequence passed. No real visibility change, touch cancellation or physical-device acceptance.' :
				`Firefox ${options.sample}: page protocol passed. No WebWindow, listening or physical-device acceptance.`);
	} catch (error) {
		failure = error;
	} finally {
		launched?.stop();
		if (protocol) {
			if (connected) {
				try { await bounded(protocol.send('browser.close'), 3000, 'Firefox close timed out.'); }
				catch (error) { console.error(`Firefox close: ${error.message}`); }
			}
			protocol.close();
		}
		let closed = !launched;
		if (launched) {
			try {
				if (launched.spawn_failed()) {
					closed = true;
				} else if (job_helper) {
					await finish_firefox_job(launched.child);
					closed = true;
				} else if (await exited(launched.child, 3000)) {
					closed = true;
				} else {
					await terminate_owned_firefox(launched.child, options.browser, profile);
					closed = await exited(launched.child, 5000);
				}
			} catch (error) {
				console.error(`terminate owned Firefox ${job_helper ? 'supervisor ' : ''}pid ${launched.child.pid}: ${error.message}`);
				failure ??= error;
			}
			console.log(launched.diagnostics());
		}
		if (service) await close_server(service.server);
		if (profile && closed && (!launched || connected || launched.spawn_failed())) {
			try {
				const absolute = realpathSync(profile);
				if (dirname(absolute) !== realpathSync(tmpdir()) || !basename(absolute).startsWith('labrador-firefox-')) {
					throw new Error(`Refusing cleanup outside the task-owned temporary profile: ${absolute}`);
				}
				// The profile can stay locked for a moment after Firefox exits on
				// Windows, as run_page.mjs's does for Chromium.
				rmSync(absolute, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
				profile_removed = true;
			} catch (error) {
				const refused = new Error(`cleanup ${profile}: ${error.code ?? error.name}: ${error.message}`);
				console.error(refused.message);
				failure ??= refused;
			}
		} else if (profile) {
			console.error(`Firefox session incomplete or process outcome uncertain; retained task profile ${profile}`);
			failure ??= new Error('Firefox process did not establish and finish its owned session.');
		}
	}
	if (failure && failure === context_failure && profile_removed) return failure;
	if (failure) throw failure;
	return null;
}

export async function main(options) {
	await retry_context_setup(() => run_once(options));
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
	// A command line it cannot run exits 2 with the reason; a run that
	// fails exits 1 with its stack.
	let options = null;
	try { options = parse_options(process.argv.slice(2)); }
	catch (error) { console.error(`run_firefox: ${error.message}`); process.exitCode = 2; }
	if (options) {
		try { await main(options); }
		catch (error) { console.error(`run_firefox: ${error.stack ?? error}`); process.exitCode = 1; }
	}
}
