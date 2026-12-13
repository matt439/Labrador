import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import test from 'node:test';

const WEBSITE_ROOT = path.resolve(import.meta.dirname, '..');
const COMPONENT_PATH = path.join(WEBSITE_ROOT, 'src', 'components', 'GuideVersionNote.astro');
const VERSIONS_PATH = path.join(WEBSITE_ROOT, 'published-versions.json');
const DOCS_DIR = path.join(WEBSITE_ROOT, 'src', 'content', 'docs');

function walkMdx(dir, out = []) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) {
      walkMdx(full, out);
    } else if (entry.isFile() && entry.name.endsWith('.mdx')) {
      out.push(full);
    }
  }
  return out;
}

test('GuideVersionNote derives release tags dynamically without hardcoded v0.3.0 caution', () => {
  const source = fs.readFileSync(COMPONENT_PATH, 'utf8');
  assert.doesNotMatch(
    source,
    /v0\.3\.0/,
    'GuideVersionNote.astro must not hardcode v0.3.0; read publishedReleases() instead',
  );
  assert.match(source, /publishedReleases\(/);
  assert.match(source, /firstRelease/);
});

test('every GuideVersionNote firstRelease matches a published release tag', () => {
  const published = JSON.parse(fs.readFileSync(VERSIONS_PATH, 'utf8'));
  const tags = new Set(published.releases.map((v) => v.tag));
  const files = walkMdx(DOCS_DIR);
  let checked = 0;

  for (const file of files) {
    const content = fs.readFileSync(file, 'utf8');
    for (const match of content.matchAll(/<GuideVersionNote\b[\s\S]*?\/>/g)) {
      const tagText = match[0];
      const releaseMatch = tagText.match(/\bfirstRelease="([^"]+)"/);
      if (releaseMatch) {
        checked += 1;
        const rel = releaseMatch[1];
        assert.ok(
          tags.has(rel),
          `${path.relative(WEBSITE_ROOT, file)} references unknown firstRelease="${rel}"`,
        );
      }
    }
  }

  assert.ok(checked >= 20, `expected at least 20 GuideVersionNote firstRelease usages, found ${checked}`);
});
