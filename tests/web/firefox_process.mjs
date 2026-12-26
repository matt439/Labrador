import { spawn } from 'node:child_process';
import { lstatSync, readdirSync, realpathSync, rmSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { exited } from './page_harness.mjs';

export function firefox_arguments(profile) {
	return ['--headless', '--profile', profile, '--remote-debugging-port=0', 'about:blank'];
}

// Firefox's own preference names, each run in Firefox 160
// (docs/port/web-to-be-tested.md, under the Firefox entries).
export const SOFTWARE_WEBGL_PREFERENCES = Object.freeze({
	// Draw although the blocklist refuses the device, as it refuses the
	// Microsoft Basic Render Driver that is a GPU-less machine's only adapter.
	// On such a machine this one alone draws, on WARP.
	'webgl.force-enabled': true,
	// ANGLE's Direct3D 11 device on WARP even where a hardware adapter
	// exists, so a machine with a GPU can reproduce the GPU-less run.
	'webgl.angle.force-warp': true,
	// The real renderer string rather than the sanitized one.
	'webgl.sanitize-unmasked-renderer': false,
});

export function user_js(preferences) {
	return Object.entries(preferences)
		.map(([name, value]) => `user_pref(${JSON.stringify(name)}, ${JSON.stringify(value)});\n`).join('');
}

export function bidi_endpoint(text) {
	// stderr chunks can end in the middle of the port or URL. Only a complete
	// announcement line establishes an endpoint.
	const found = /WebDriver BiDi listening on (ws:\/\/127\.0\.0\.1:\d+(?:\/[^\s]*)?)[ \t]*\r?\n/.exec(text);
	if (!found) return null;
	const endpoint = new URL(found[1]);
	if (!Number(endpoint.port)) throw new Error('Firefox reported an invalid BiDi port.');
	endpoint.pathname = '/session';
	endpoint.search = '';
	endpoint.hash = '';
	return endpoint.href;
}

export function launch_firefox(browser, profile, spawn_process = spawn, job_helper = null) {
	const executable = job_helper || browser;
	const args = firefox_arguments(profile);
	if (job_helper) args.unshift(resolve(browser));
	const child = spawn_process(executable, args, { stdio: [job_helper ? 'pipe' : 'ignore', 'ignore', 'pipe'], windowsHide: true });
	let stderr = '';
	let protocol = null;
	let stopping = false;
	let spawn_error = null;
	let found;
	let refused;
	const endpoint = new Promise((resolve_, reject) => { found = resolve_; refused = reject; });
	endpoint.catch(() => {});
	if (job_helper) {
		// Firefox can finish while we close the control pipe. Only the supervisor's
		// exit status establishes whether the job emptied.
		child.stdin.on('error', (error) => {
			stderr = (stderr + `\nFirefox job control pipe: ${error.message}\n`).slice(-16384);
		});
	}
	child.stderr.on('data', (chunk) => {
		stderr = (stderr + String(chunk)).slice(-16384);
		try { const url = bidi_endpoint(stderr); if (url) found(url); } catch (error) { refused(error); }
	});
	child.on('error', (error) => {
		spawn_error = error;
		refused(new Error(`spawn ${executable}: ${error.code ?? error.name}: ${error.message}`));
		protocol?.fail(`Firefox process error: ${error.code ?? error.name}: ${error.message}`);
	});
	child.on('exit', (code, signal) => {
		const reason = `Firefox process exited: code=${code}, signal=${signal ?? 'none'}`;
		if (!stopping) { refused(new Error(reason)); protocol?.fail(reason); }
	});
	return { child, endpoint,
		spawn_failed: () => spawn_error !== null && child.pid === undefined,
		bind: (value) => { protocol = value; if (child.exitCode !== null || child.signalCode !== null) protocol.fail('Firefox already exited'); },
		stop: () => { stopping = true; },
		diagnostics: () => `pid=${child.pid ?? 'unavailable'}, exit=${child.exitCode ?? 'pending'}, ` +
			`signal=${child.signalCode ?? 'none'}\nlast Firefox stderr (16 KiB maximum):\n${stderr || '(empty)'}`,
	};
}

export async function bounded(operation, milliseconds, message, expired = () => {}) {
	let timer;
	try {
		return await Promise.race([operation, new Promise((_, refuse) => {
			timer = setTimeout(() => { expired(); refuse(new Error(message)); }, milliseconds);
		})]);
	} finally { clearTimeout(timer); }
}

// A profile kept because its run never established or finished its session
// (main says why) is for looking at soon after; one that has outlasted
// `max_age_ms` is removed when a later run starts. Only folders this runner
// makes, labrador-firefox-*, directly in `directory`, are considered, and a
// young one may belong to a run still going. Answers what it removed.
export function remove_stale_profiles(directory, { now = Date.now(), max_age_ms = 24 * 60 * 60 * 1000,
	log = console.log } = {}) {
	const removed = [];
	for (const name of readdirSync(directory)) {
		if (!name.startsWith('labrador-firefox-')) continue;
		const path = join(directory, name);
		try {
			const status = lstatSync(path);
			if (!status.isDirectory() || now - status.mtimeMs <= max_age_ms) continue;
			rmSync(path, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
			removed.push(path);
			log(`Removed a retained Firefox profile from an earlier run: ${path}`);
		} catch (error) {
			log(`Could not remove the earlier Firefox profile ${path}: ${error.code ?? error.name}: ${error.message}`);
		}
	}
	return removed;
}

export function assert_owned_session(capabilities, profile,
	{ canonical = realpathSync, platform = process.platform } = {}) {
	if (capabilities?.browserName !== 'firefox' || typeof capabilities['moz:profile'] !== 'string') {
		throw new Error('Firefox session supplied no owned profile identity');
	}
	const normalize = (path) => {
		const absolute = canonical(path);
		return platform === 'win32' ? absolute.toLowerCase() : absolute;
	};
	if (normalize(capabilities['moz:profile']) !== normalize(profile)) {
		throw new Error('Refusing Firefox session from a different profile');
	}
}


// A Windows launcher PID is not Firefox's browser PID. A forced launcher-only
// kill can leave its children behind. Verify the live launcher's executable and
// unique profile before asking Windows to terminate that owned tree, never /IM.
export const OWNED_FIREFOX_CLEANUP = String.raw`
$ErrorActionPreference = 'Stop'
$id = [int]$env:LABRADOR_OWNED_FIREFOX_PID
$profile = $env:LABRADOR_OWNED_FIREFOX_PROFILE
$browser = $env:LABRADOR_OWNED_FIREFOX_BROWSER
$root = Get-CimInstance Win32_Process -Filter "ProcessId=$id"
if (!$root -or !$root.CommandLine.Contains($profile) -or
	![string]::Equals($root.ExecutablePath, $browser, [StringComparison]::OrdinalIgnoreCase)) {
	throw 'Refusing termination: launcher executable/profile ownership is not verified'
}
$again = Get-CimInstance Win32_Process -Filter "ProcessId=$id"
if (!$again -or $again.CreationDate -ne $root.CreationDate -or $again.CommandLine -ne $root.CommandLine) {
	throw 'Refusing termination: launcher identity changed'
}
& "$env:SystemRoot\System32\taskkill.exe" /PID $id /T /F
if ($LASTEXITCODE -ne 0) { throw "Owned Firefox tree termination failed: $LASTEXITCODE" }
`;

export async function terminate_owned_firefox(child, browser, profile,
	{ platform = process.platform, spawn_process = spawn } = {}) {
	if (child.exitCode !== null || child.signalCode !== null) return;
	if (!Number.isInteger(child.pid) || child.pid <= 0) throw new Error('No owned Firefox PID');
	if (platform !== 'win32') { child.kill(); return; }
	const command = join(process.env.SystemRoot || 'C:\\Windows', 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe');
	const cleanup = spawn_process(command, ['-NoProfile', '-NonInteractive', '-Command', OWNED_FIREFOX_CLEANUP], {
		windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'],
		env: { ...process.env, LABRADOR_OWNED_FIREFOX_PID: String(child.pid),
			LABRADOR_OWNED_FIREFOX_PROFILE: resolve(profile), LABRADOR_OWNED_FIREFOX_BROWSER: resolve(browser) },
	});
	let output = '';
	for (const stream of [cleanup.stdout, cleanup.stderr]) stream.on('data', (chunk) => { output += String(chunk); });
	await new Promise((done, refused) => {
		let finished = false;
		const finish = (error) => {
			if (finished) return;
			finished = true;
			clearTimeout(timer);
			child.off('exit', natural_exit);
			if (error) refused(error); else done();
		};
		const natural_exit = (code, signal) => {
			if (code === 0 && signal === null) {
				output += 'Graceful Firefox exit completed while cleanup was checking ownership.';
				finish();
				cleanup.kill();
			}
		};
		const timer = setTimeout(() => {
			cleanup.kill();
			finish(new Error('Owned Firefox cleanup timed out; diagnostics: ' + output));
		}, 10000);
		child.on('exit', natural_exit);
		cleanup.once('error', finish);
		cleanup.once('close', (code) => {
			if (code === 0) finish(); else finish(new Error('Owned Firefox cleanup refused: ' + output));
		});
		// Close the check/listener race without polling or extending the limit.
		if (child.exitCode === 0 && child.signalCode === null) natural_exit(0, null);
	});
	console.log('Owned Firefox tree cleanup: ' + output.trim());
}

// A zero exit from the supervisor confirms that its private job has no
// remaining processes, including descendants of an already exited launcher.
export async function finish_firefox_job(child, grace_ms = 3000, stop_ms = 10000) {
	if (!await exited(child, grace_ms)) {
		console.log('Requesting termination of the owned Firefox job.');
		child.stdin.end('\n');
		if (!await exited(child, stop_ms)) {
			// Killing this specific supervisor releases its kill-on-close job.
			// We still lack its exit report and retain the profile for diagnosis.
			child.kill();
			throw new Error('Firefox job supervisor timed out confirming an empty job');
		}
	}
	if (child.exitCode !== 0 || child.signalCode !== null) {
		throw new Error(`Firefox job supervisor exited: code=${child.exitCode}, signal=${child.signalCode ?? 'none'}`);
	}
}

export function retryable_context_setup(error, platform = process.platform) {
	if (platform !== 'win32') return false;
	const message = error?.message ?? '';
	return /^browsingContext\.(getTree|create): timed out after \d+ ms$/.test(message) ||
		message === 'browsingContext.create: no such frame: DiscardedBrowsingContextError: BrowsingContext does no longer exist';
}

// Only run_once can return an error that occurred before navigation and whose
// owned browser and profile completed teardown. Other failures are thrown.
export async function retry_context_setup(run_once, log = console.error) {
	const first = await run_once();
	if (first === null) return;
	log(`Firefox context setup failed before navigation: ${first.message}. Retrying once with a fresh owned session.`);
	const second = await run_once();
	if (second !== null) throw second;
}
