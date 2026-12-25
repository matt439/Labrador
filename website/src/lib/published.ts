// What the site publishes from the rest of the checkout, and where.
//
// This is the explicit set the website plan asks for: a document is on the site
// because it is listed here, never because it happens to be under docs/. The
// historical reviews, the surveys, the performance evidence and the planning
// documents stay in the repository and are linked to there.
//
// A relative link inside any published document is resolved against this
// list: a target that is published becomes a link to its page, and anything
// else becomes a link to the file on GitHub at the built revision
// (markdown-plugins.ts, checkoutLinks).

export interface PublishedDocument {
	// The file in the repository, from the root.
	source: string;
	// The site path, without leading or trailing slashes.
	slug: string;
	title: string;
	description: string;
	order: number;
}

export const DESIGN_DOCUMENTS: PublishedDocument[] = [
	{
		source: 'docs/design/PHILOSOPHY.md',
		slug: 'docs/design/philosophy',
		title: 'Philosophy',
		description:
			'The twelve trade-offs Labrador makes, the price of each, and the engine they describe.',
		order: 1,
	},
	{
		source: 'docs/design/ARCHITECTURE.md',
		slug: 'docs/design/architecture',
		title: 'Architecture',
		description: 'The targets, the tree, the module table, and where the engine/game boundary runs.',
		order: 2,
	},
	{
		source: 'docs/design/CONVENTIONS.md',
		slug: 'docs/design/conventions',
		title: 'Conventions',
		description: 'Naming, files, and what a comment is for.',
		order: 3,
	},
];

export type ReferenceAudience = 'game code' | 'renderer writer';

export const REFERENCE_AUDIENCES: ReferenceAudience[] = ['game code', 'renderer writer'];

export interface ReferenceHeader {
	module: string;
	// The header, from the repository root.
	source: string;
	slug: string;
	// The sidebar label: the primary type the header declares, or what it is
	// for when it declares no type.
	title: string;
	order: number;
	audience: ReferenceAudience;
	// HTML shown after the audience line, for a header whose audience needs a
	// qualification.
	audienceNote?: string;
}

export interface ReferenceModule {
	// The folder under engine/, which is also the module's name.
	name: string;
	// What the module is, for the reference's introduction and module pages.
	summary: string;
	// The headers, by file name, in the order a reader meets them, each with
	// its sidebar label, its audience and any note qualifying that audience.
	headers: [file: string, title: string, audience: ReferenceAudience, audienceNote?: string][];
}

// The modules the reference publishes, in ARCHITECTURE's dependency order, and
// every public header in each: a header is on the site because it is listed
// here.
//
// A module is published once its headers say what the code is and why, and
// nothing about what it used to be: the reference shows a header's comments as
// written, so history in them would read as contract (CONVENTIONS, Comments).
// Backend folders hold no public API and are never listed.
//
// The site build fails on a public header that is in neither list (reference.ts,
// unlistedHeaders), so a new one is published or excluded in the commit that
// creates it.
export const REFERENCE_MODULES: ReferenceModule[] = [
	{
		name: 'math',
		summary: 'Vectors, rectangles, shapes, intersection tests and 2D affine transforms. Depends on nothing.',
		headers: [
			['vector2f.h', 'Vector2F', 'game code'],
			['vector2i.h', 'Vector2I', 'game code'],
			['rectanglef.h', 'RectangleF', 'game code'],
			['rectanglei.h', 'RectangleI', 'game code'],
			['matrix3x2f.h', 'Matrix3x2F', 'game code'],
			['scalar.h', 'Scalars and tolerance', 'game code'],
			['shape.h', 'Shape', 'game code'],
			['shape_type.h', 'ShapeType', 'game code'],
			['circle.h', 'Circle', 'game code'],
			['triangle.h', 'Triangle', 'game code'],
			['quad.h', 'Quad', 'game code'],
			['rectangle_rotated.h', 'RectangleRotated', 'game code'],
			['segment.h', 'Segment', 'game code'],
			['intersects.h', 'Intersection tests', 'game code'],
			['inflate.h', 'Inflating shapes', 'game code'],
			['ericson_math.h', 'Ericson routines', 'game code'],
			['random.h', 'Random', 'game code'],
		],
	},
	{
		name: 'core',
		summary: 'Game objects, the state stack, handles and the tables that issue them, the thread pool and the partitioner that slices its work, and reading numbers out of a file.',
		headers: [
			['state.h', 'State', 'game code'],
			['version.h', 'Version', 'game code'],
			['state_context.h', 'StateContext', 'game code'],
			['game_object.h', 'GameObject', 'game code'],
			['handle.h', 'Handle', 'game code'],
			['registry.h', 'Registry', 'game code'],
			['name_table.h', 'NameTable', 'game code'],
			['thread_pool.h', 'ThreadPool', 'game code'],
			['partitioner.h', 'Partitioner', 'game code'],
			['byte_reader.h', 'ByteReader', 'game code'],
			['diagnostic.h', 'Diagnostics', 'game code'],
			['file_path.h', 'UTF-8 paths', 'game code'],
			['step_position.h', 'StepPosition', 'game code'],
		],
	},
	{
		name: 'collision',
		summary: 'Layers and masks, a broad phase, a narrow phase that measures contacts, and analytic resolution.',
		headers: [
			['collision_object.h', 'CollisionObject', 'game code'],
			['collision_layer.h', 'Layers and masks', 'game code'],
			['contacts.h', 'Contact', 'game code'],
			['manifold.h', 'Manifold', 'game code'],
			['narrow_phase.h', 'Narrow phase', 'game code'],
			['resolve.h', 'Resolution', 'game code'],
			['broad_phase.h', 'BroadPhase', 'game code'],
			['queries.h', 'Spatial queries', 'game code'],
			['tunnelling.h', 'Tunnelling', 'game code'],
		],
	},
	{
		name: 'render',
		summary: 'The renderer, draw lists, cameras and viewports, sprites, text, colours, and the files content arrives in.',
		headers: [
			['renderer.h', 'Renderer', 'game code'],
			['device_unavailable.h', 'Render device unavailability', 'game code'],
			['post_effect.h', 'Post effects', 'game code'],
			['material.h', 'Game materials', 'game code'],
			['render_resources.h', 'RenderResources', 'game code'],
			['camera.h', 'Camera', 'game code'],
			['viewport.h', 'Viewport', 'game code'],
			['colour.h', 'Colour', 'game code'],
			['label.h', 'Label', 'game code'],
			['text.h', 'Text', 'game code'],
			['text_alignment.h', 'Text alignment', 'game code'],
			['text_object.h', 'TextObject', 'game code'],
			['font.h', 'Font', 'game code'],
			['text_encoding.h', 'Text encoding', 'game code'],
			['texture_object.h', 'TextureObject', 'game code'],
			['sprite_sheet.h', 'SpriteSheet', 'game code'],
			['sprite_sheet_object.h', 'SpriteSheetObject', 'game code'],
			['sprite_frame.h', 'SpriteFrame', 'game code'],
			['animation_strip.h', 'AnimationStrip', 'game code'],
			['draw_object.h', 'DrawObject', 'game code'],
			['sprite.h', 'Sprite', 'game code'],
			['visual.h', 'Visual', 'game code'],
			['border_thickness.h', 'BorderThickness', 'game code'],
			['viewport_manager.h', 'ViewportManager', 'game code'],
			['resolution_manager.h', 'ResolutionManager', 'game code'],
			['screen_resolution.h', 'ScreenResolution', 'game code'],
			['screen_layout.h', 'ScreenLayout', 'game code'],
			['sprite_geometry.h', 'Sprite geometry', 'renderer writer'],
			['sprite_vertex.h', 'SpriteVertex', 'renderer writer'],
			['texture_format.h', 'TextureFormat', 'renderer writer'],
			['texture_data.h', 'TextureData', 'renderer writer'],
			['dds_file.h', 'DDS files', 'renderer writer'],
			['png_file.h', 'PNG files', 'renderer writer'],
			['block_decode.h', 'Block decoding', 'renderer writer'],
			['sprite_font_file.h', 'SpriteFontFile', 'renderer writer'],
			['truetype_font_file.h', 'TrueType font files', 'game code'],
			[
				'resource_factory.h', 'Resource factory', 'renderer writer',
				'Game code can use <code>white_texture_name</code>, <code>add_render_target</code>, <code>restore_render_targets</code>, <code>load_truetype_font_asset</code> and <code>add_font_asset</code>; the factories are renderer implementation helpers.',
			],
			['throw_if_failed.h', 'throw_if_failed', 'renderer writer'],
		],
	},
	{
		name: 'scene',
		summary: 'One object list, one collision sweep, and one per-view render fan-out.',
		headers: [['scene.h', 'Scene', 'game code']],
	},
	{
		name: 'input',
		summary: 'Keyboard, mouse, touch and four gamepads, with press edges, deadzones and menu directions.',
		headers: [
			['keyboard.h', 'Keyboard', 'game code'],
			['gamepads.h', 'Gamepads', 'game code'],
			['gamepad.h', 'GamepadState', 'game code'],
			['mouse.h', 'Mouse', 'game code'],
			['touch.h', 'Touch', 'game code'],
			['direction.h', 'Direction', 'game code'],
			['gamepad_reader.h', 'GamepadReader', 'game code'],
			['scripted_gamepad_source.h', 'ScriptedGamepadSource', 'game code'],
		],
	},
	{
		name: 'audio',
		summary: 'Sound banks, voices and streamed Ogg Vorbis music, behind the AudioDevice seam.',
		headers: [
			['sound_bank.h', 'SoundBank', 'game code'],
			['music_stream.h', 'MusicStream', 'game code'],
			['audio_resources.h', 'AudioResources', 'game code'],
			['sound_group.h', 'SoundGroup', 'game code'],
			['audio_device.h', 'AudioDevice', 'game code'],
			['wave_data.h', 'Owned PCM wave data', 'game code'],
			['wav_file.h', 'PCM WAV files', 'game code'],
			['xwb_file.h', 'XWB files', 'game code'],
		],
	},
	{
		name: 'ui',
		summary: 'Widgets, focus, directional navigation and explicit pointer targets.',
		headers: [
			['widget.h', 'Widgets', 'game code'],
			['focus.h', 'FocusGroup', 'game code'],
			['button.h', 'Button', 'game code'],
			['navigation.h', 'Navigation', 'game code'],
			['pointer_target.h', 'Pointer targets', 'game code'],
		],
	},
	{
		name: 'assets',
		summary: 'The content manifest, the loader that walks it, and checked JSON.',
		headers: [
			['asset_manifest.h', 'AssetManifest', 'game code'],
			['resource_loader.h', 'ResourceLoader', 'game code'],
			['json.h', 'JSON', 'game code'],
			['asset_manifest_loader.h', 'Reading a manifest', 'game code'],
			['sprite_sheet_loader.h', 'Reading a sprite sheet', 'game code'],
			['sound_bank_loader.h', 'Reading a sound bank', 'game code'],
			['truetype_font_loader.h', 'Reading a TrueType font', 'game code'],
		],
	},
	{
		name: 'app',
		summary: 'The application shell: the window, the frame loop, and the services a game is handed.',
		headers: [
			['application.h', 'Application', 'game code'],
			['run_app.h', 'run_app', 'game code'],
			['content_root.h', 'Content paths', 'game code'],
			['motion_preference.h', 'Motion preference', 'game code'],
			['window.h', 'Window', 'game code'],
			['window_display_info.h', 'Window display metadata', 'game code'],
		],
	},
];

// Headers directly in a module folder intentionally excluded from the public
// reference, each with its reason. Backend and platform subfolders
// (engine/{app,render,audio,input}/*/*.h) are excluded automatically by
// BACKEND_FOLDERS in reference-indexes.ts.
export const UNPUBLISHED_HEADERS: [source: string, reason: string][] = [
	[
		'engine/app/key_label_filter.h',
		'The control-character predicate shared by the platform key-label builders; game code reads Keyboard::label from keyboard.h.',
	],
	[
		'engine/render/direct3d_startup.h',
		"Startup-only HRESULT classification private to the Direct3D 11 backend; callers catch RenderDeviceUnavailable from device_unavailable.h.",
	],
	[
		'engine/render/material_table.h',
		'Renderer-internal ownership, selection and validation shared by the backends; callers use MaterialSource and MaterialHandle through renderer.h.',
	],
	[
		'engine/render/renderer_checks.h',
		"The argument checks every backend's Renderer shares, private to the backends; the reference documents the throws a caller sees in renderer.h.",
	],
	[
		'engine/render/dxgi_device_kind.h',
		"Direct3D 11 adapter classification, private to it; the reference documents what a caller sees as RenderDeviceKind in renderer.h.",
	],
	[
		'engine/assets/json_object_keys.h',
		'Fixed-schema validation private to the manifest, sprite-sheet, sound-bank and TrueType-font loaders; game code uses JsonValue::keys() for its own dictionaries.',
	],
	[
		'engine/core/utf8.h',
		"The one UTF-8 encoder the keyboard's typed text and the render module's narrowing share, private to them; game code converts text through render/text_encoding.h.",
	],
	[
		'engine/core/name_index.h',
		'The name-to-slot map Registry and NameTable share, in labrador::detail; the reference documents what a game calls, in registry.h and name_table.h.',
	],
	[
		'engine/core/random.h',
		'Backwards-compatible forwarding header for engine/math/random.h; Random lives in LabradorMath so math-only rules libraries can use it.',
	],
	[
		'engine/core/step_timer.h',
		"Microsoft's timer from the DirectX templates, carried as written (NOTICE) and private to Application.",
	],
	[
		'engine/audio/wave_tables.h',
		'The wave-name and voice tables the SDL3, Web Audio and null audio backends share, private to them; the reference documents what a game calls, in audio_device.h and sound_bank.h.',
	],
	[
		'engine/audio/wave_data_checks.h',
		'Load-time validation shared by audio backends; caller contracts are in wave_data.h and audio_device.h.',
	],
	[
		'engine/audio/ogg_vorbis_stream.h',
		'Ogg Vorbis streaming decoder private to the SDL3, Web Audio and null audio backends; game code plays streamed music through music_stream.h and audio_resources.h.',
	],
	[
		'engine/input/gamepad_slots.h',
		'Stable gamepad slot-assignment helper in labrador::detail shared by the SDL3 and Web input backends; game code reads slots through gamepads.h and gamepad.h.',
	],
	[
		'engine/input/vibration_output.h',
		'The lifetime rules the SDL3, Web and ScriptedGamepadSource transports share behind Gamepads::vibrate, private to them; the reference documents what a game calls, in gamepads.h and gamepad.h.',
	],
	[
		'engine/app/modifier_sides.h',
		'The physical modifier sides the platform windows (win32, sdl3, web) track behind one public key, private to them; a game reads Key::shift, Key::control and Key::alt from keyboard.h.',
	],
	[
		'engine/app/frame_timer.h',
		'The arithmetic behind Application::frame_timings() and behind how long a minimised loop sleeps, private to Application; the reference documents what it publishes, in application.h.',
	],
];

export const REFERENCE_HEADERS: ReferenceHeader[] = REFERENCE_MODULES.flatMap((module) =>
	module.headers.map(([file, title, audience, audienceNote], index) => ({
		module: module.name,
		source: `engine/${module.name}/${file}`,
		slug: `docs/reference/${module.name}/${file.replace(/\.h$/, '').replace(/_/g, '-')}`,
		title,
		order: index + 1,
		audience,
		...(audienceNote === undefined ? {} : { audienceNote }),
	}))
);

export function validateReferenceAudiences(headers: readonly ReferenceHeader[] = REFERENCE_HEADERS): void {
	for (const header of headers) {
		if (!REFERENCE_AUDIENCES.includes(header.audience)) {
			throw new Error(
				`Reference header '${header.source}' needs an audience: game code or renderer writer ` +
					`(website/src/lib/published.ts).`
			);
		}
	}
}

export function moduleSlug(module: ReferenceModule): string {
	return `docs/reference/${module.name}`;
}

// Every repository file that has a page of its own, keyed by repository path.
export function publishedPages(): Map<string, string> {
	const pages = new Map<string, string>();
	for (const document of DESIGN_DOCUMENTS) {
		pages.set(document.source, `/${document.slug}/`);
	}
	for (const header of REFERENCE_HEADERS) {
		pages.set(header.source, `/${header.slug}/`);
	}
	return pages;
}
