import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { EventEmitter } from 'node:events';
import { existsSync, mkdirSync, mkdtempSync, rmSync, utimesSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import {
	OWNED_FIREFOX_CLEANUP,
	assert_owned_session,
	finish_firefox_job,
	firefox_arguments,
	launch_firefox,
	remove_stale_profiles,
	retry_context_setup,
	retryable_context_setup,
	terminate_owned_firefox,
} from './firefox_process.mjs';

test('a command line run_firefox cannot run exits 2 with the reason and no stack', () => {
	const run = spawnSync(process.execPath, [fileURLToPath(new URL('./run_firefox.mjs', import.meta.url)), '--page', 'x'],
		{ encoding: 'utf8', timeout: 30000 });
	assert.equal(run.status, 2);
	assert.match(run.stderr, /^run_firefox: Invalid or duplicate argument --page\.\s*$/);
});

test('a retained profile older than a day is removed when a later run starts, and nothing else is', () => {
	const directory = mkdtempSync(join(tmpdir(), 'labrador-profile-fixture-'));
	try {
		const day = 24 * 60 * 60 * 1000;
		const now = Date.now();
		const make = (name, age_ms, folder = true) => {
			const path = join(directory, name);
			if (folder) {
				mkdirSync(path);
				writeFileSync(join(path, 'prefs.js'), 'user_pref("fixture", true);');
			} else {
				writeFileSync(path, 'not a profile');
			}
			const when = new Date(now - age_ms);
			utimesSync(path, when, when);
			return path;
		};
		const stale = make('labrador-firefox-old', 2 * day);
		const young = make('labrador-firefox-running', 60 * 1000);
		const other = make('labrador-browser-old', 2 * day);
		const file = make('labrador-firefox-file', 2 * day, false);
		const lines = [];
		assert.deepEqual(remove_stale_profiles(directory, { now, log: (line) => lines.push(line) }), [stale]);
		assert.equal(existsSync(stale), false);
		for (const kept of [young, other, file]) assert.equal(existsSync(kept), true);
		assert.match(lines[0], /Removed a retained Firefox profile from an earlier run/);
	} finally {
		rmSync(directory, { recursive: true, force: true });
	}
});


test('the Windows supervisor receives the Firefox argv and forwards the browser endpoint', async () => {
	const child = Object.assign(new EventEmitter(), {stdin: new EventEmitter(), stderr: new EventEmitter()});
	const helper = resolve('fixture job helper.exe');
	const browser = resolve('test browser', 'firefox.exe');
	const profile = resolve('profile with spaces');
	const launched = launch_firefox(browser, profile, (command, args, options) => {
		assert.equal(command, helper);
		assert.deepEqual(args, [browser, ...firefox_arguments(profile)]);
		assert.deepEqual(options.stdio, ['pipe', 'ignore', 'pipe']);
		assert.equal(options.windowsHide, true);
		return child;
	}, helper);
	child.stderr.emit('data', 'WebDriver BiDi listening on ws://127.0.0.1:46249\n');
	assert.equal(await launched.endpoint, 'ws://127.0.0.1:46249/session');
	child.stdin.emit('error', new Error('write EPIPE'));
	assert.match(launched.diagnostics(), /control pipe: write EPIPE/);
});

test('a Firefox job must confirm an empty tree after graceful exit or a requested stop', async () => {
	for (const code of [0, 7]) {
		const ended = {exitCode: code, signalCode: null};
		if (code === 0) await finish_firefox_job(ended);
		else await assert.rejects(finish_firefox_job(ended), /supervisor exited: code=7/);

		const running = Object.assign(new EventEmitter(), {exitCode: null, signalCode: null});
		running.stdin = {end(request) {
			assert.equal(request, '\n');
			running.exitCode = code;
			running.emit('exit', code, null);
		}};
		if (code === 0) await finish_firefox_job(running, 1, 1000);
		else await assert.rejects(finish_firefox_job(running, 1, 1000), /supervisor exited: code=7/);
	}
	await assert.rejects(finish_firefox_job({exitCode: null, signalCode: 'SIGTERM'}), /signal=SIGTERM/);
});

test('a hung Firefox supervisor is disposed and cannot qualify cleanup', async () => {
	let stops = 0, kills = 0;
	const stuck = Object.assign(new EventEmitter(), {exitCode: null, signalCode: null,
		stdin: {end() { ++stops; }}, kill() { ++kills; }});
	await assert.rejects(finish_firefox_job(stuck, 1, 1), /timed out confirming an empty job/);
	assert.equal(stops, 1);
	assert.equal(kills, 1);
	assert.equal(stuck.listenerCount('exit'), 0);
});


test('forced Windows cleanup scopes PID tree to verified executable, profile and unchanged creation time', async () => {
	const calls = [];
	const spawn_process = (...args) => {
		calls.push(args);
		const proc = new EventEmitter();
		proc.stdout = new EventEmitter(); proc.stderr = new EventEmitter();
		queueMicrotask(() => proc.emit('exit', 0));
		return proc;
	};
	await terminate_owned_firefox(Object.assign(new EventEmitter(), {pid: 123, exitCode: null, signalCode: null}), 'firefox.exe', 'owned-profile',
		{platform: 'win32', spawn_process});
	assert.equal(calls.length, 1);
	const [, args, options] = calls[0];
	assert.equal(args.at(-1), OWNED_FIREFOX_CLEANUP);
	assert.equal(options.windowsHide, true);
	assert.equal(options.env.LABRADOR_OWNED_FIREFOX_PID, '123');
	assert.ok(options.env.LABRADOR_OWNED_FIREFOX_PROFILE.endsWith('owned-profile'));
	assert.match(OWNED_FIREFOX_CLEANUP, /CommandLine.Contains\(\$profile\)/);
	assert.match(OWNED_FIREFOX_CLEANUP, /ExecutablePath/);
	assert.match(OWNED_FIREFOX_CLEANUP, /CreationDate -ne \$root.CreationDate/);
	assert.ok(OWNED_FIREFOX_CLEANUP.includes('System32\\taskkill.exe'));
	assert.match(OWNED_FIREFOX_CLEANUP, /\/PID \$id \/T \/F/);
	assert.doesNotMatch(OWNED_FIREFOX_CLEANUP, /\/IM/);
	await terminate_owned_firefox({pid: 123, exitCode: 0, signalCode: null}, 'firefox.exe', 'owned-profile',
		{platform: 'win32', spawn_process});
	assert.equal(calls.length, 1);
});

test('forced cleanup errors remain failures rather than reporting browser exit', async () => {
	const spawn_process = () => {
		const proc = new EventEmitter();
		proc.stdout = new EventEmitter(); proc.stderr = new EventEmitter();
		queueMicrotask(() => { proc.stderr.emit('data', 'ownership refused'); proc.emit('exit', 1); });
		return proc;
	};
	await assert.rejects(terminate_owned_firefox(Object.assign(new EventEmitter(), {pid: 123, exitCode: null, signalCode: null}),
		'firefox.exe', 'owned-profile', {platform: 'win32', spawn_process}), /ownership refused/);
});



test('startup session must identify our canonical unique profile before control', () => {
	const options = {canonical: (path) => path, platform: 'win32'};
	assert.doesNotThrow(() => assert_owned_session({browserName: 'firefox', 'moz:profile': 'OWNED'}, 'owned', options));
	assert.throws(() => assert_owned_session({browserName: 'firefox', 'moz:profile': 'other'}, 'owned', options), /different profile/);
	assert.throws(() => assert_owned_session({}, 'owned', options), /no owned profile/);
});



test('natural graceful exit cancels a slow ownership query without reporting failure', async () => {
	const child = Object.assign(new EventEmitter(), {pid: 123, exitCode: null, signalCode: null});
	let killed = false;
	const spawn_process = () => {
		const cleanup = new EventEmitter();
		cleanup.stdout = new EventEmitter(); cleanup.stderr = new EventEmitter();
		cleanup.kill = () => { killed = true; cleanup.emit('exit', 1); };
		queueMicrotask(() => { child.exitCode = 0; child.emit('exit', 0, null); });
		return cleanup;
	};
	await terminate_owned_firefox(child, 'firefox.exe', 'owned-profile', {platform: 'win32', spawn_process});
	assert.equal(killed, true);
	assert.equal(child.listenerCount('exit'), 0);
});



test('a Windows recovery is limited to the observed pre-navigation Firefox context setup errors', () => {
	for (const message of [
		'browsingContext.getTree: timed out after 10000 ms',
		'browsingContext.create: timed out after 10000 ms',
		'browsingContext.create: no such frame: DiscardedBrowsingContextError: BrowsingContext does no longer exist',
	]) {
		assert.equal(retryable_context_setup(new Error(message), 'win32'), true);
		assert.equal(retryable_context_setup(new Error(message), 'linux'), false);
	}
	for (const message of [
		'browsingContext.close: timed out after 10000 ms',
		'browsingContext.navigate: timed out after 10000 ms',
		'browsingContext.create: no such frame: unknown container',
		'Owned Firefox must start with exactly one about:blank context',
	]) {
		assert.equal(retryable_context_setup(new Error(message), 'win32'), false);
	}
});

test('context setup retries once after completed teardown, then preserves any failure', async () => {
	const first = new Error('first setup failure');
	const second = new Error('second setup failure');
	const log = [];
	for (const outcome of [null, second]) {
		let calls = 0;
		const run = retry_context_setup(async () => ++calls === 1 ? first : outcome,
			(line) => log.push(line));
		if (outcome === null) await run;
		else await assert.rejects(run, (error) => error === second);
		assert.equal(calls, 2);
	}
	const teardown_failure = new Error('teardown did not finish');
	let calls = 0;
	await assert.rejects(retry_context_setup(async () => { calls++; throw teardown_failure; },
		(line) => log.push(line)), (error) => error === teardown_failure);
	assert.equal(calls, 1);
	assert.equal(log.length, 2);
	assert.match(log[0], /first setup failure.*fresh owned session/);
});
