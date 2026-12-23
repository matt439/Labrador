import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import test from 'node:test';
import { resolveGuideVersionNote } from '../src/lib/guide-version-note.ts';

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
  assert.match(source, /RELEASE_SOURCE\s*\?\s*undefined\s*:\s*resolveGuideVersionNote\(/);
  assert.match(source, /publishedReleases\(/);
  assert.ok(
    source.indexOf('RELEASE_SOURCE') < source.indexOf('publishedReleases('),
    'GuideVersionNote.astro must check RELEASE_SOURCE before calling publishedReleases()',
  );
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

test('resolveGuideVersionNote handles 0-, 1-, 2-, and 3-release manifests accurately', () => {
  // 0-release manifest never fabricates /versions/latest/ fallback links
  assert.deepEqual(resolveGuideVersionNote([], undefined), {
    latestRelease: 'latest',
    shippedInLatest: false,
    fallbackTag: undefined,
  });
  assert.throws(
    () => resolveGuideVersionNote([], 'v0.3.0'),
    /unpublished first release: v0\.3\.0/,
  );

  // 1-release manifest
  assert.deepEqual(resolveGuideVersionNote(['v0.3.0'], 'v0.3.0'), {
    latestRelease: 'v0.3.0',
    shippedInLatest: true,
    fallbackTag: undefined,
  });
  assert.deepEqual(resolveGuideVersionNote(['v0.3.0'], undefined), {
    latestRelease: 'v0.3.0',
    shippedInLatest: false,
    fallbackTag: 'v0.3.0',
  });
  assert.throws(
    () => resolveGuideVersionNote(['v0.3.0'], 'v0.4.0'),
    /unpublished first release: v0\.4\.0/,
  );

  // 2-release manifest
  assert.deepEqual(resolveGuideVersionNote(['v0.4.0', 'v0.3.0'], 'v0.4.0'), {
    latestRelease: 'v0.4.0',
    shippedInLatest: true,
    fallbackTag: 'v0.3.0',
  });
  assert.deepEqual(resolveGuideVersionNote(['v0.4.0', 'v0.3.0'], undefined), {
    latestRelease: 'v0.4.0',
    shippedInLatest: false,
    fallbackTag: 'v0.4.0',
  });

  // 3-release manifest (sorted and unsorted)
  for (const manifest of [['v0.5.0', 'v0.4.0', 'v0.3.0'], ['v0.3.0', 'v0.5.0', 'v0.4.0']]) {
    assert.deepEqual(resolveGuideVersionNote(manifest, 'v0.5.0'), {
      latestRelease: 'v0.5.0',
      shippedInLatest: true,
      fallbackTag: 'v0.4.0',
    });
    assert.deepEqual(resolveGuideVersionNote(manifest, 'v0.4.0'), {
      latestRelease: 'v0.5.0',
      shippedInLatest: true,
      fallbackTag: 'v0.3.0',
    });
    assert.deepEqual(resolveGuideVersionNote(manifest, 'v0.3.0'), {
      latestRelease: 'v0.5.0',
      shippedInLatest: true,
      fallbackTag: undefined,
    });
    assert.deepEqual(resolveGuideVersionNote(manifest, undefined), {
      latestRelease: 'v0.5.0',
      shippedInLatest: false,
      fallbackTag: 'v0.5.0',
    });
    assert.throws(
      () => resolveGuideVersionNote(manifest, 'v0.6.0'),
      /unpublished first release: v0\.6\.0/,
    );
  }
});
