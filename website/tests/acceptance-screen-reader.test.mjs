import assert from 'node:assert/strict';
import { test } from 'node:test';
import { isNotice, namesBrowser, normalisePhrase } from '../acceptance/screen-reader.mjs';

test('normalisePhrase ignores punctuation and spoken separators', () => {
	assert.equal(normalisePhrase('/docs/guides/fixture-only/'), 'docsguidesfixtureonly');
	assert.equal(normalisePhrase('slash docs slash guides slash fixture dash only point html'), 'docsguidesfixtureonlyhtml');
	assert.equal(normalisePhrase('Not part of v0.3.0'), 'notpartofv030');
});

test('isNotice matches arrival notices naming the fixture-only guide regardless of punctuation', () => {
	assert.equal(isNotice(['This page is not part of v0.3.0.', 'Requested: slash docs slash fixture hyphen only']), true);
	assert.equal(isNotice(['This page is not part of v0.3.0.', 'Requested: /docs/other/']), false);
	assert.equal(isNotice(['Documentation overview for /docs/fixture-only/']), false);
});

test('namesBrowser matches either the page title or the browser application name', () => {
	assert.equal(namesBrowser('Fixture-Only Guide - Google Chrome', 'Fixture-Only Guide', 'chrome'), true);
	assert.equal(namesBrowser('Microsoft Edge', 'Unrelated Title', 'edge'), true);
	assert.equal(namesBrowser('Visual Studio Code', 'Fixture-Only Guide', 'chrome'), false);
	assert.equal(namesBrowser('Anything at all', '', 'chrome'), false);
});
