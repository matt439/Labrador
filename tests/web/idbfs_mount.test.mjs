import assert from 'node:assert/strict';
import test from 'node:test';
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import vm from 'node:vm';

const SCRIPT_PATH = resolve(import.meta.dirname, '../../engine/app/web/idbfs_mount.js');
const SCRIPT_SOURCE = readFileSync(SCRIPT_PATH, 'utf8');

function run_hook(context_overrides = {}) {
	const events = [];
	const IDBFS = { tag: 'IDBFS' };
	const FS = {
		mkdir(path) { events.push(['mkdir', path]); },
		analyzePath(path) { events.push(['analyzePath', path]); return { object: { mount: null } }; },
		mount(type, opts, path) { events.push(['mount', type === IDBFS, opts, path]); },
		syncfs(populate, cb) { events.push(['syncfs', populate]); cb(null); },
	};
	const Module = {};
	const sandbox = {
		window: {},
		Module,
		FS,
		IDBFS,
		console: { error: (...args) => events.push(['error', ...args]) },
		addRunDependency: (name) => events.push(['addDep', name]),
		removeRunDependency: (name) => events.push(['remDep', name]),
		...context_overrides,
	};
	vm.runInNewContext(SCRIPT_SOURCE, sandbox);
	return { sandbox, events, Module: sandbox.Module, FS: sandbox.FS, IDBFS: sandbox.IDBFS };
}

test('idbfs_mount is a no-op outside browser window environments', () => {
	const { Module } = run_hook({ window: undefined });
	assert.equal(Module.preRun, undefined);
});

test('idbfs_mount mounts /save once and pairs run dependencies around syncfs', () => {
	const { Module, events } = run_hook();
	assert.ok(Array.isArray(Module.preRun));
	assert.equal(Module.preRun.length, 1);
	Module.preRun[0]();
	assert.deepEqual(JSON.parse(JSON.stringify(events)), [
		['mkdir', '/save'],
		['analyzePath', '/save'],
		['mount', true, {}, '/save'],
		['addDep', 'labrador_idbfs'],
		['syncfs', true],
		['remDep', 'labrador_idbfs'],
	]);
});

test('idbfs_mount ignores EEXIST and preserves existing preRun callback and mount', () => {
	const events = [];
	const prior = () => events.push(['prior']);
	const IDBFS = { tag: 'IDBFS' };
	const FS = {
		mkdir() { const err = new Error('exists'); err.errno = 20; throw err; },
		analyzePath() { return { object: { mount: { type: IDBFS } } }; },
		mount() { events.push(['mount']); },
		syncfs(populate, cb) { events.push(['syncfs', populate]); cb(new Error('quota')); },
	};
	const { Module } = run_hook({
		Module: { preRun: prior },
		FS,
		IDBFS,
		console: { error: (msg) => events.push(['error', msg]) },
		addRunDependency: (name) => events.push(['addDep', name]),
		removeRunDependency: (name) => events.push(['remDep', name]),
	});
	for (const fn of Module.preRun) fn();
	assert.deepEqual(events.map((e) => e[0]), ['prior', 'addDep', 'syncfs', 'error', 'remDep']);
});

test('idbfs_mount rethrows non-EEXIST mkdir errors and refuses missing run dependency helpers', () => {
	const bad_fs = {
		mkdir() { const err = new Error('perm'); err.errno = 13; throw err; },
		analyzePath() { return { object: {} }; },
		mount() {},
		syncfs() {},
	};
	const { Module: m1 } = run_hook({ FS: bad_fs });
	assert.throws(() => m1.preRun[0](), /perm/);

	const { Module: m2 } = run_hook({ addRunDependency: undefined });
	assert.throws(() => m2.preRun[0](), /addRunDependency/);
});
