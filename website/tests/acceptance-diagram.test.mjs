import assert from 'node:assert/strict';
import test from 'node:test';
import { cleanup, prepare, rendered } from '../acceptance/diagram-input.mjs';

test('the diagram wait tolerates an old complete SVG until the async redraw replaces it', async () => {
	const previous = {};
	const next = {};
	let reads = 0;
	let waits = 0;
	const page = {
		async evaluate(expression) {
			// Run the actual DOM predicate. A fully rendered old diagram remains
			// visible for two replies while the wrapper awaits its dynamic import.
			const current = ++reads < 3 ? previous : next;
			const diagram = { dataset: { processed: 'true' }, querySelector: () => ({}) };
			const document = {
				querySelectorAll: () => [diagram, diagram],
				querySelector: (selector) => selector === 'pre.mermaid svg' ? current : {},
			};
			return Function('document', 'window', `return ${expression}`)(document, { previousDiagram: previous });
		},
		async wait() { waits++; },
	};
	await rendered(page, 2, { replacement: true });
	assert.equal(reads, 3);
	assert.equal(waits, 2);
});

test('a Fetch.requestPaused failure fails the paused request and is reported by cleanup()', async () => {
	let listener;
	const sent = [];
	const errors = [];
	const page = {
		on(fn) { listener = fn; },
		async send(method, params) {
			sent.push({ method, params });
			if (method === 'Fetch.getResponseBody') {
				return { body: '<html><body>one</body><body>two</body></html>', base64Encoded: false };
			}
		},
	};
	const originalError = console.error;
	console.error = (...args) => errors.push(args.join(' '));
	try {
		await prepare(page);
		listener({ method: 'Fetch.requestPaused', params: { requestId: 'req-1', resourceType: 'Document' } });
		await new Promise((resolve) => setImmediate(resolve));
		await new Promise((resolve) => setImmediate(resolve));
		assert.deepEqual(sent.at(-1), { method: 'Fetch.failRequest', params: { requestId: 'req-1', errorReason: 'Failed' } });
		assert.ok(errors.some((line) => line.includes('fixture requires one document body')));
		await assert.rejects(() => cleanup(), /fixture requires one document body/);
		await cleanup();
	} finally {
		console.error = originalError;
	}
});
