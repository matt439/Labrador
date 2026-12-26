// The acceptance checks for the documentation-version selector, the release
// index and the arrival notice (docs/website/versioning.md, "Release index
// and selector"), run in a real browser through W3C WebDriver against the
// three-release fixture that acceptance/fixture.mjs builds.
//
// Usage:
//   node acceptance/suite.mjs --target chrome|firefox|safari|ios
//     (--base http://host:port/ | --serve-dist <dist>)
//     [--only 1,2,5] [--driver <path>] [--browser <path>] [--udid <udid>]
//     [--report <file.json>]
//
// --base checks a fixture some other process serves; --serve-dist serves the
// dist folder itself with acceptance/server.mjs. Either way the suite puts two
// proxies of its own in front of the fixture: one answers 404 for
// /versions/index.json, as when the development site's index cannot be
// fetched, and one holds that request until a check releases it, so the
// loading state can be seen. Each check prints one line, PASS, FAIL or SKIP
// with its reason, and any failure makes the exit status 1. --report writes
// every result, with what each check measured. SIGINT and SIGTERM stop the
// browser, its driver and the servers before exiting.
//
// The suite does what a reader does: it clicks or taps the summary and the
// links and presses real keys. Scripts in the page only read state, such as
// the location, scroll widths, sizes and attributes, except as listed here:
// an element is scrolled into view before it is tapped, as a reader scrolls
// to it; a phone width a desktop browser window cannot reach is given to the
// page by an iframe of that width; the colour theme is chosen through the
// same localStorage entry the site's theme menu writes; a listener counts the
// selector's openings so that a check can wait for the list each opening
// builds instead of sleeping; and, where the driver keeps no console log, a
// listener records page errors, as the next paragraph says.
//
// Page errors are collected in two ways. Chrome's driver keeps the browser's
// console log, so every console error, uncaught exception and failed request
// fails the check that caused it, except a 404 the check itself asks for.
// Other drivers expose no console log, so there a listener added after each
// page loads records errors and unhandled rejections from then on; an error
// raised while a page is loading is not seen there.
//
// Not covered here: how a screen reader speaks the notice, which
// acceptance/screen-reader.mjs checks on a CI runner.
import { mkdirSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { TARGETS, killDriver, restartSimulatorSafari, startBrowser } from './browsers.mjs';
import { describeError } from '../scripts/snapshot-source.mjs';
import { Context, Skip, restoreWindow } from './context.mjs';
import { startIndexProxy } from './proxy.mjs';
import { startServer } from './server.mjs';
import { desktopLayout, keyboard, keyboardSwitching, phoneLayout } from './checks-layout.mjs';
import { absentPage, accessibilityScan, notFound, noticeAnnounceable, sharedPage, staticMarkup } from './checks-pages.mjs';
import { indexLoading, indexUnavailable, releaseIndex, searchPerVersion, searchSubmission } from './checks-search.mjs';


export const CHECKS = [
	{ id: 1, name: 'shared page and heading', run: sharedPage },
	{ id: 2, name: 'absent page', run: absentPage },
	{ id: 3, name: 'notice is announceable', run: noticeAnnounceable },
	{ id: 4, name: 'keyboard', run: keyboard },
	{ id: 5, name: 'phone layout', run: phoneLayout },
	{ id: 6, name: 'desktop layout', run: desktopLayout },
	{ id: 7, name: 'release index', run: releaseIndex },
	{ id: 8, name: 'search per version', run: searchPerVersion },
	{ id: 9, name: '404', run: notFound },
	{ id: 10, name: 'index unavailable', run: indexUnavailable },
	{ id: 11, name: 'keyboard switching', run: keyboardSwitching },
	{ id: 12, name: 'static markup', run: staticMarkup },
	{ id: 13, name: 'index loading', run: indexLoading },
	{ id: 14, name: 'accessibility scan', run: accessibilityScan },
	{ id: 15, name: 'search submission', run: searchSubmission },
];

// ---------------------------------------------------------------------------
// Running.

function parseArguments(argv) {
	const options = {};
	const valued = new Set(['--target', '--base', '--serve-dist', '--only', '--driver', '--browser', '--udid', '--report']);
	for (let index = 0; index < argv.length; index += 1) {
		const name = argv[index];
		if (!valued.has(name)) throw new Error(`Unknown argument ${name}.`);
		const value = argv[index + 1];
		if (value === undefined) throw new Error(`${name} needs a value.`);
		options[name.slice(2)] = value;
		index += 1;
	}
	if (!TARGETS[options.target]) throw new Error(`--target must be one of ${Object.keys(TARGETS).join(', ')}.`);
	if (Boolean(options.base) === Boolean(options['serve-dist'])) throw new Error('Give exactly one of --base and --serve-dist.');
	if (options.only) {
		options.only = options.only.split(',').map((part) => Number(part.trim()));
		const unknown = options.only.filter((id) => !CHECKS.some((check) => check.id === id));
		if (unknown.length) throw new Error(`--only names no check ${unknown.join(', ')}.`);
	}
	return options;
}

function seconds(ms) {
	return `${(ms / 1000).toFixed(1)} s`;
}

// Runs one check once, setting result.status (and result.reason for a skip)
// and leaving its failures in context.failures.
async function runCheck(check, context, result) {
	try {
		await restoreWindow(context);
		await context.drainConsole();
		await check.run(context);
		await context.takePageErrors();
		const errors = [...context.pageErrors, ...(await context.consoleErrors())];
		for (const error of errors) context.failures.push(`page error: ${error}`);
		result.status = context.failures.length ? 'fail' : 'pass';
	} catch (error) {
		if (error instanceof Skip) {
			result.status = 'skip';
			result.reason = error.message;
		} else {
			result.status = 'fail';
			context.failures.push(describeError(error));
		}
	}
}

// The cleanups of runs in progress, for a signal to call.
const running = new Set();

export async function stopAll() {
	await Promise.allSettled([...running].map((cleanup) => cleanup(true)));
}

export async function runSuite(options, { write = (line) => process.stdout.write(`${line}\n`), log = () => {} } = {}) {
	const servers = [];
	const spawnedDrivers = new Set();
	const abortController = new AbortController();
	let browser;
	let interrupted = false;
	let cleanupPromise;
	const trackDriver = (child) => {
		spawnedDrivers.add(child);
		const untrack = () => spawnedDrivers.delete(child);
		child.once('exit', untrack);
		child.once('error', untrack);
	};
	const cleanup = (fromSignal = false) => {
		if (fromSignal) interrupted = true;
		abortController.abort();
		if (!cleanupPromise) {
			const activeBrowser = browser;
			browser = undefined;
			cleanupPromise = Promise.allSettled([
				...(activeBrowser ? [activeBrowser.stop()] : []),
				...(fromSignal || !activeBrowser
					? [...spawnedDrivers].map((child) => killDriver(child, { log }))
					: []),
				...servers.map((server) => server.close()),
			]).then(async () => {
				if (!fromSignal && activeBrowser && spawnedDrivers.size > 0) {
					await Promise.allSettled([...spawnedDrivers].map((child) => killDriver(child, { log })));
				}
			});
		}
		return cleanupPromise;
	};
	running.add(cleanup);
	const results = [];
	const report = { target: options.target, startedAt: new Date().toISOString(), results };
	try {
		let base = options.base;
		if (options['serve-dist']) {
			const server = await startServer({ root: options['serve-dist'], port: 0 });
			if (abortController.signal.aborted) {
				await server.close().catch(() => {});
				throw new Error('Stopped before the checks began.');
			}
			servers.push(server);
			base = server.url;
		}
		base = new URL(base).href;
		report.base = base;
		const blocked = await startIndexProxy(base, 'block');
		if (abortController.signal.aborted) {
			await blocked.close().catch(() => {});
			throw new Error('Stopped before the checks began.');
		}
		servers.push(blocked);
		const heldIndex = await startIndexProxy(base, 'hold');
		if (abortController.signal.aborted) {
			await heldIndex.close().catch(() => {});
			throw new Error('Stopped before the checks began.');
		}
		servers.push(heldIndex);
		const startedBrowser = await startBrowser(options.target, {
			driver: options.driver, binary: options.browser, udid: options.udid, log,
			signal: abortController.signal, onChild: trackDriver,
		});
		if (abortController.signal.aborted) {
			await startedBrowser.stop().catch(() => {});
			throw new Error('Stopped before the checks began.');
		}
		browser = startedBrowser;
		const { session } = browser;
		report.browser = { name: session.capabilities.browserName, version: session.capabilities.browserVersion, platform: session.capabilities.platformName };
		report.consoleErrors = options.target === 'chrome'
			? "Chrome's console log through the driver"
			: 'not exposed by this driver; an in-page listener records errors raised after each load';
		write(`target ${options.target}: ${report.browser.name} ${report.browser.version} on ${report.browser.platform}; base ${base}`);
		write(`console errors: ${report.consoleErrors}`);
		const context = new Context({ session, target: options.target, flags: browser.flags, base, blockedBase: blocked.url, heldIndex, log });
		for (const check of CHECKS) {
			if (options.only && !options.only.includes(check.id)) continue;
			if (abortController.signal.aborted) break;
			const started = Date.now();
			const result = { id: check.id, name: check.name };
			const runs = context.flags.retryLostInput ? 2 : 1;
			for (let run = 1; run <= runs; run += 1) {
				const earlier = run > 1 ? { failures: context.failures, details: context.details } : null;
				context.reset();
				if (earlier) {
					context.note(`run 1 failed and the check was run again: ${earlier.failures.join(' | ')}`);
					for (const detail of earlier.details) context.note(`run 1: ${detail}`);
					// A failed run can leave the Simulator's Safari taking no
					// taps, so the second runs in a new session of a restarted
					// Safari.
					if (browser.device) {
						if (abortController.signal.aborted) break;
						try {
							const prior = browser;
							browser = undefined;
							await prior.stop();
							if (abortController.signal.aborted) break;
							await restartSimulatorSafari(prior.device.udid, log, undefined, abortController.signal);
							if (abortController.signal.aborted) break;
							const restartedBrowser = await startBrowser(options.target, {
								driver: options.driver, binary: options.browser, udid: prior.device.udid, log,
								signal: abortController.signal, onChild: trackDriver,
							});
							if (abortController.signal.aborted) {
								await restartedBrowser.stop().catch(() => {});
								break;
							}
							browser = restartedBrowser;
							context.session = browser.session;
							context.frame = null;
							context.note('the second run used a new session of a restarted Safari');
						} catch (restartError) {
							result.status = 'fail';
							result.failures = [...earlier.failures, `Safari restart failed before retry: ${restartError.message}`];
							result.details = [...context.details];
							result.runs = 1;
							break;
						}
					}
				}
				await runCheck(check, context, result);
				result.runs = run;
				if (result.status !== 'fail' || abortController.signal.aborted) break;
			}
			// What the browser showed when a check failed, beside the report.
			if (result.status === 'fail' && options.report) {
				const shot = path.join(path.dirname(options.report), `fail-${check.id}.png`);
				mkdirSync(path.dirname(shot), { recursive: true });
				await context.session.screenshot().then((png) => {
					writeFileSync(shot, png);
					result.screenshot = path.basename(shot);
				}).catch(() => {});
			}
			result.failures = context.failures;
			result.details = context.details;
			result.durationMs = Date.now() - started;
			results.push(result);
			const again = result.runs > 1 ? ', on its second run' : '';
			const head = `${result.status.toUpperCase()} ${check.id} ${check.name} (${seconds(result.durationMs)}${again})`;
			if (result.status === 'skip') write(`${head}: ${result.reason}`);
			else if (result.status === 'fail') write(`${head}:\n${result.failures.map((failure) => `    - ${failure}`).join('\n')}`);
			else write(head);
		}
	} finally {
		await cleanup();
		running.delete(cleanup);
		report.finishedAt = new Date().toISOString();
		if (options.report && !interrupted) {
			mkdirSync(path.dirname(path.resolve(options.report)), { recursive: true });
			writeFileSync(options.report, `${JSON.stringify(report, null, 2)}\n`);
		}
	}
	const failed = results.filter((result) => result.status === 'fail').length;
	const skipped = results.filter((result) => result.status === 'skip').length;
	write(`${results.length - failed - skipped} passed, ${failed} failed, ${skipped} skipped`);
	return report;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
	let options;
	try {
		options = parseArguments(process.argv.slice(2));
	} catch (error) {
		process.stderr.write(`${error.message}\nUsage: node acceptance/suite.mjs --target chrome|firefox|safari|ios `
			+ '(--base <url> | --serve-dist <dist>) [--only 1,2] [--driver <path>] [--browser <path>] [--udid <udid>] [--report <file>]\n');
		process.exit(2);
	}
	// A cancelled CI step or Ctrl+C still stops the driver and its browser.
	for (const [signal, code] of [['SIGINT', 130], ['SIGTERM', 143]]) {
		process.once(signal, () => {
			process.stderr.write(`${signal}: stopping the browser, its driver and the servers\n`);
			stopAll().finally(() => process.exit(code));
		});
	}
	try {
		const report = await runSuite(options, { log: (line) => process.stderr.write(`${line}\n`) });
		if (report.results.some((result) => result.status === 'fail')) process.exitCode = 1;
	} catch (error) {
		process.stderr.write(`${error instanceof Error ? error.stack ?? error.message : String(error)}\n`);
		process.exitCode = 1;
	}
}
