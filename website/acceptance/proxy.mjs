import http from 'node:http';
import https from 'node:https';

export const INDEX_PATH = '/versions/index.json';

// A proxy for the fixture at `upstream` that changes only INDEX_PATH: 'block'
// answers 404, as when the development site's index cannot be fetched;
// 'hold' keeps each request waiting until release(), after which requests
// pass. held() counts the requests held so far.
export async function startIndexProxy(upstream, mode) {
	const target = new URL(upstream);
	const client = target.protocol === 'https:' ? https : http;
	const waiting = [];
	let heldCount = 0;
	let released = false;
	let closed = false;
	const forward = (request, response) => {
		if (closed || request.destroyed || response.destroyed || response.writableEnded) return;
		const outgoing = client.request({
			protocol: target.protocol, hostname: target.hostname, port: target.port, method: request.method, path: request.url,
			headers: { ...request.headers, host: target.host },
		}, (answer) => {
			if (closed || response.destroyed || response.writableEnded) {
				answer.resume();
				return;
			}
			response.writeHead(answer.statusCode, answer.headers);
			answer.pipe(response);
		});
		outgoing.on('error', () => {
			if (!response.destroyed) response.destroy();
		});
		if (request.method === 'GET' || request.method === 'HEAD') outgoing.end();
		else request.pipe(outgoing);
	};
	const server = http.createServer((request, response) => {
		if (request.url.split(/[?#]/)[0] === INDEX_PATH) {
			if (mode === 'block') {
				response.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8', 'Cache-Control': 'no-store' });
				response.end('Withheld by the acceptance suite\n');
				return;
			}
			if (!released) {
				heldCount += 1;
				const entry = () => forward(request, response);
				waiting.push(entry);
				response.once('close', () => {
					if (response.writableFinished) return;
					const index = waiting.indexOf(entry);
					if (index >= 0) waiting.splice(index, 1);
				});
				return;
			}
		}
		forward(request, response);
	});
	const sockets = new Set();
	server.on('connection', (socket) => {
		sockets.add(socket);
		socket.on('close', () => sockets.delete(socket));
	});
	await new Promise((resolve, reject) => {
		server.once('error', reject);
		server.listen(0, '127.0.0.1', resolve);
	});
	return {
		url: `http://127.0.0.1:${server.address().port}/`,
		held: () => heldCount,
		release() {
			released = true;
			for (const send of waiting.splice(0)) send();
		},
		reset() {
			for (const send of waiting.splice(0)) send();
			released = false;
			heldCount = 0;
		},
		async close() {
			if (closed) return;
			closed = true;
			waiting.length = 0;
			await new Promise((resolve) => {
				server.close(() => resolve());
				for (const socket of sockets) socket.destroy();
			});
		},
	};
}
