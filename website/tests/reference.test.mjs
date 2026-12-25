import assert from 'node:assert/strict';
import { test } from 'node:test';
import { declarationName, parseHeader } from '../src/lib/cpp-header.ts';
import GithubSlugger from 'github-slugger';
import { codeLink, commentHtml, forgetIndexes, freeFunctions, moduleReferencePage, referencePage, symbols } from '../src/lib/reference.ts';
import { REFERENCE_HEADERS, REFERENCE_MODULES, validateReferenceAudiences } from '../src/lib/published.ts';

test('every reference header has an explicit audience and renderer helpers show it', () => {
	assert.doesNotThrow(() => validateReferenceAudiences());
	for (const file of ['resource_factory.h', 'throw_if_failed.h', 'sprite_vertex.h', 'block_decode.h']) {
		const header = REFERENCE_HEADERS.find((entry) => entry.source === `engine/render/${file}`);
		assert.equal(header.audience, 'renderer writer', file);
		assert.match(referencePage(header).markdown, /<strong>Audience: renderer writer\.<\/strong>/);
	}
	// A note qualifying an audience comes from published.ts and shows on its own header only.
	const note = 'Game code can use <code>white_texture_name</code>';
	const factory = REFERENCE_HEADERS.find((entry) => entry.source === 'engine/render/resource_factory.h');
	assert.ok(factory.audienceNote.startsWith(note));
	for (const fn of ['add_render_target', 'load_truetype_font_asset', 'add_font_asset']) {
		assert.ok(factory.audienceNote.includes(fn), `expected resource_factory audienceNote to mention ${fn}`);
	}
	assert.ok(referencePage(factory).markdown.includes(`<strong>Audience: renderer writer.</strong> ${note}`));
	const plain = REFERENCE_HEADERS.find((entry) => entry.source === 'engine/render/throw_if_failed.h');
	assert.equal(plain.audienceNote, undefined);
	assert.ok(!referencePage(plain).markdown.includes(note));
	const module = REFERENCE_MODULES.find((entry) => entry.name === 'render');
	const markdown = moduleReferencePage(module);
	assert.match(markdown, /^## Game code\n/m);
	assert.match(markdown, /^## Renderer writers\n/m);
	assert.ok(markdown.indexOf('resource-factory/') > markdown.indexOf('## Renderer writers'));
	const missing = { ...REFERENCE_HEADERS[0], source: 'engine/render/missing_audience.h', audience: undefined };
	assert.throws(() => validateReferenceAudiences([missing]), /engine\/render\/missing_audience\.h.*audience/);
	assert.throws(() => referencePage(missing), /engine\/render\/missing_audience\.h.*audience/);
});

test('initialiser calls name the declared member, while functions retain their own name', () => {
	const declarations = [
		['unsigned int max_threads = detail::default_thread_count();', 'max_threads'],
		['const Vector2F position = Vector2F(1.0f, 2.0f);', 'position'],
		['int values[] = { initial_value() };', 'values'],
		['const auto callback = [](int value) { return scale(value); };', 'callback'],
		['Vector2F origin{ make_origin() };', 'origin'],
		['void set_limit(int limit = default_limit());', 'set_limit'],
		['int operator()(int value = initial_value()) const;', 'operator()'],
		['bool operator==(const Value& other) const;', 'operator=='],
		['using Callback = void (*)(int);', 'Callback'],
		['Value() = default;', 'Value'],
	];
	for (const [declaration, name] of declarations) {
		assert.equal(declarationName(declaration), name, declaration);
	}
});

test('Application settings and Colour constants have short, correctly named navigation', () => {
	const application = REFERENCE_HEADERS.find((header) => header.source === 'engine/app/application.h');
	const applicationMarkdown = referencePage(application).markdown;
	assert.match(applicationMarkdown, /^### max_threads\n/m);
	assert.doesNotMatch(applicationMarkdown, /^### .*default_thread_count/m);
	assert.equal(codeLink('ApplicationOptions::max_threads', 'fixture'),
		'/docs/reference/app/application/#max_threads');

	const colour = REFERENCE_HEADERS.find((header) => header.source === 'engine/render/colour.h');
	const colourMarkdown = referencePage(colour).markdown;
	const headings = [...colourMarkdown.matchAll(/^#{2,6} (.+)$/gm)].map((match) => match[1]);
	const slugger = new GithubSlugger();
	for (const heading of headings) {
		assert.ok(slugger.slug(heading).length <= 100, heading);
	}
	assert.ok(headings.includes('Constants'));
	assert.ok(headings.every((heading) => !heading.includes('alice_blue')));
	assert.match(colourMarkdown, /^- `static const Colour alice_blue;`$/m);
	assert.match(colourMarkdown, /^- `static const Colour yellow_green;`$/m);
	assert.equal(codeLink('Colour::red', 'fixture'), '/docs/reference/render/colour/#constants');
});

test('declaration namespaces survive sibling and nested scopes; detail stays unpublished', () => {
	const document = parseHeader('fixture.h', `namespace first
{
	void same_name();
	namespace nested
	{
		void nested_name();
	}
	namespace detail
	{
		void hidden_name();
	}
}
namespace second::nested
{
	void same_name();
}
namespace second::detail
{
	void hidden_name();
}
void global_name();`);
	const declarations = document.items.flatMap((item) => item.kind === 'group' ? item.declarations : []);
	assert.deepEqual(declarations.map(({ name, namespace }) => [name, namespace]), [
		['same_name', 'first'], ['nested_name', 'first::nested'],
		['same_name', 'second::nested'], ['global_name', ''],
	]);
});

test('free functions link to generated headings, including an overload group', () => {
	assert.equal(codeLink('labrador::find_contacts', 'fixture'), '/docs/reference/collision/contacts/#find_contacts');
	assert.equal(codeLink('find_contacts(objects, contacts)', 'fixture'), '/docs/reference/collision/contacts/#find_contacts');
	assert.equal(codeLink('labrador::are_equal(a, b)', 'fixture'), '/docs/reference/math/scalar/#are_equal');
	assert.equal(codeLink('are_equal', 'fixture'), '/docs/reference/math/scalar/#are_equal');
	assert.equal(codeLink('std::clamp', 'fixture'), undefined);
	assert.equal(codeLink('object.clamp()', 'fixture'), undefined);
	assert.equal(codeLink('object->clamp()', 'fixture'), undefined);
	assert.equal(codeLink('inflate_convex_polygon', 'fixture'), undefined);
	assert.equal(codeLink('labrador::StateContext::push', 'fixture'), '/docs/reference/core/state-context/#push');
	assert.equal(codeLink('other::Scene', 'fixture'), undefined);
	assert.equal(codeLink('DomTouch', 'fixture'), undefined);
	assert.equal(codeLink('WindowDisplayCalls', 'fixture'), undefined);
	assert.equal(codeLink('Key::w', 'fixture'), codeLink('Key', 'fixture'));
});

test('private nested types do not collide with public types or leak into generated pages', () => {
	assert.equal(codeLink('Contact', 'fixture'), '/docs/reference/collision/contacts/#struct-contact');
	assert.equal(codeLink('labrador::Contact', 'fixture'), '/docs/reference/collision/contacts/#struct-contact');
	assert.equal(codeLink('Contact::normal', 'fixture'), '/docs/reference/collision/contacts/#normal');
	const scene = REFERENCE_HEADERS.find((header) => header.source === 'engine/scene/scene.h');
	const sceneMarkdown = referencePage(scene).markdown;
	const related = sceneMarkdown.slice(sceneMarkdown.indexOf('## Related types'));
	assert.match(related, /<code>Contact<\/code>/);

	const index = symbols();
	for (const hidden of ['Touch::Contact', 'StateContext::Frame', 'Frame', 'PendingOp', 'Kind', 'Application::ComApartment', 'ComApartment']) {
		assert.equal(index.has(hidden), false, hidden);
	}

	for (const header of REFERENCE_HEADERS) {
		const markdown = referencePage(header).markdown;
		assert.doesNotMatch(markdown, /^\s*private:/m, header.source);
		assert.doesNotMatch(markdown, /friend class RenderResources;/, header.source);
		assert.doesNotMatch(markdown, /\{ return this->sheet_; \}/, header.source);
	}
});

test('ambiguous names have no guessed target; same-page overloads retain the first heading', () => {
	const count = REFERENCE_HEADERS.length;
	const fixture = {
		module: 'test', source: 'website/tests/fixtures/reference-functions.h',
		slug: 'docs/reference/test/functions', title: 'Test functions', order: 1, audience: 'game code',
	};
	REFERENCE_HEADERS.push(fixture, {
		...fixture, source: 'website/tests/fixtures/reference-overloads.h',
		slug: 'docs/reference/test/overloads',
	});
	forgetIndexes();
	try {
		assert.equal(codeLink('test_first::shared_name', 'fixture'), '/docs/reference/test/functions/#shared_name');
		assert.equal(codeLink('test_second::shared_name', 'fixture'), '/docs/reference/test/functions/#shared_name-1');
		assert.equal(codeLink('shared_name', 'fixture'), undefined);
		assert.equal(codeLink('test_first::overloaded', 'fixture'), '/docs/reference/test/functions/#overloaded');
		assert.equal(codeLink('overloaded', 'fixture'), '/docs/reference/test/functions/#overloaded');
		assert.equal(codeLink('test_first::spread_out', 'fixture'), undefined);
		assert.equal(codeLink('spread_out', 'fixture'), undefined);
		assert.equal(codeLink('global_function', 'fixture'), '/docs/reference/test/functions/#global_function');
		for (const name of ['Alias', 'initialised', 'callback', 'void', 'member', 'hidden']) {
			assert.equal(freeFunctions().has(name), false, name);
		}
		assert.match(referencePage(fixture).markdown, /^## overloaded\n/m);
	} finally {
		REFERENCE_HEADERS.splice(count);
		forgetIndexes();
	}
});

test('a header comment that names a missing header or document fails, as a guide naming one does', () => {
	assert.match(commentHtml({ line: 4, lines: ['See engine/render/renderer.h and engine/render/SEAM.md.'] }),
		/<a href="[^"]*">engine\/render\/renderer\.h<\/a>/);
	assert.throws(() => commentHtml({ line: 4, lines: ['', 'Moved from engine/render/no_such_header.h.'] }),
		/header comment from line 5 names `engine\/render\/no_such_header\.h`, and the checkout has no such file/);
	assert.throws(() => commentHtml({ line: 0, lines: ['- `engine/render/NO_SUCH.md` says why.'] }),
		/names `engine\/render\/NO_SUCH\.md`/);
});

test('header prose links functions without linking member calls or ordinary words', () => {
	const html = commentHtml({ line: 0, lines: [
		'Use `find_contacts`, labrador::clamp() and `labrador::Scene`. A clamp holds it.',
		'`object.clamp()` and `object->clamp()` are member calls; `std::clamp` is external.',
	] });
	assert.match(html, /href="\/docs\/reference\/collision\/contacts\/#find_contacts"/);
	assert.match(html, /href="\/docs\/reference\/math\/scalar\/#clamp"/);
	assert.match(html, /href="\/docs\/reference\/scene\/scene\/#class-scene"/);
	assert.match(html, /A clamp holds it/);
	assert.match(html, /<code>object\.clamp\(\)<\/code>/);
	assert.match(html, /<code>object-&gt;clamp\(\)<\/code>/);
	assert.match(html, /<code>std::clamp<\/code>/);
	assert.equal(commentHtml({ line: 0, lines: ['    Scene scene;', '    find_contacts(objects, contacts);'] }),
		'```cpp\nScene scene;\nfind_contacts(objects, contacts);\n```');
});

test('public namespace-scope using aliases link, appear in Explained in, and Related types omits self-links', () => {
	assert.equal(codeLink('TextureHandle', 'fixture'), '/docs/reference/render/renderer/#texturehandle--fonthandle');
	assert.equal(codeLink('FontHandle', 'fixture'), '/docs/reference/render/renderer/#texturehandle--fonthandle');
	assert.equal(codeLink('CollisionLayer', 'fixture'), '/docs/reference/collision/collision-layer/#collisionlayer');
	assert.equal(codeLink('CollisionMask', 'fixture'), '/docs/reference/collision/collision-layer/#collisionmask');
	assert.equal(codeLink('CollisionTag', 'fixture'), '/docs/reference/collision/collision-layer/#collisiontag');
	assert.equal(codeLink('SoundGroupHandle', 'fixture'), '/docs/reference/audio/sound-group/#soundgrouphandle');
	assert.equal(codeLink('DiagnosticCallback', 'fixture'), '/docs/reference/core/diagnostic/#diagnosticcallback');

	for (const slug of ['docs/reference/collision/collision-layer', 'docs/reference/audio/sound-group']) {
		const header = REFERENCE_HEADERS.find((entry) => entry.slug === slug);
		const markdown = referencePage(header).markdown;
		const explained = markdown.slice(markdown.indexOf('## Explained in'));
		assert.doesNotMatch(explained, /No guide or concept page links to this header yet\./, slug);
	}

	for (const header of REFERENCE_HEADERS) {
		const markdown = referencePage(header).markdown;
		const start = markdown.indexOf('## Related types');
		if (start < 0) continue;
		const end = markdown.indexOf('\n## ', start + 1);
		const related = end < 0 ? markdown.slice(start) : markdown.slice(start, end);
		assert.equal(related.includes(`/${header.slug}/#`), false,
			`${header.source} Related types links back to itself:\n${related}`);
	}
});
