import { spawn } from 'node:child_process';
import { readFileSync, realpathSync, statSync } from 'node:fs';
import { createServer } from 'node:http';
import { extname, isAbsolute, join, relative, resolve } from 'node:path';
import { CONTENT_TYPES } from '../../website/acceptance/server.mjs';

export function serve(directory) {
	const root = realpathSync(resolve(directory));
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
		const candidate = resolve(join(root, wanted));
		const rel_candidate = relative(root, candidate);
		if (rel_candidate.startsWith('..') || isAbsolute(rel_candidate)) {
			response.writeHead(403).end();
			return;
		}
		let file;
		try {
			file = realpathSync(candidate);
		} catch {
			response.writeHead(404).end();
			return;
		}
		const rel_file = relative(root, file);
		if (rel_file.startsWith('..') || isAbsolute(rel_file)) {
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
	return new Promise((ready, refused) => {
		server.once('error', refused);
		server.listen(0, '127.0.0.1', () => {
			server.off('error', refused);
			ready(server);
		});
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
export function launch(browser, profile, headed) {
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
		child.on('close', (code) => refused(new Error(
			`the browser exited (${code}) before it was listening:\n${stderr_tail}`)));
	});
	endpoint.catch(() => {});
	return { child, endpoint, diagnostics };
}
