// The Labrador website: a showcase, a getting-started path and the
// documentation, built as static files from this checkout.
//
// Nothing in the engine's build depends on this directory, and nothing here
// is built by CMake. The site reads the rest of the repository - design
// documents, sample source, engine headers - at build time, so it always
// describes the revision it was built from (src/lib/repository.ts).

import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';
import { satteri } from '@astrojs/markdown-satteri';
import starlightLinksValidator from 'starlight-links-validator';
import { checkoutLinks, mermaidBlocks, referenceLinks } from './src/lib/markdown-plugins';
import { GITHUB_REPOSITORY, EDIT_BRANCH, RELEASE_SOURCE } from './src/lib/repository';
import { SITE_BASE } from './src/lib/site-path';
import { REFERENCE_MODULES, moduleSlug } from './src/lib/published';

export default defineConfig({
	// The one host the site is served from. Canonical links and the sitemap
	// are built from it, and wrangler.jsonc serves no workers.dev copy.
	site: 'https://labradorengine.com',
	base: SITE_BASE,
	// Candidate snapshots have their own output folder; publishing and retaining
	// permanent versions is a separate operation.
	outDir: RELEASE_SOURCE ? './dist/snapshot/' : './dist/',
	markdown: {
		processor: satteri({ mdastPlugins: [checkoutLinks, mermaidBlocks, referenceLinks] }),
	},
	integrations: [
		starlight({
			title: 'Labrador',
			description:
				'A 2D game engine for people who want to build games in ordinary C++ and be able to read everything underneath them.',
			favicon: '/favicon.svg',
			logo: { src: './src/assets/mark.svg', alt: '', replacesTitle: false },
			social: [{ icon: 'github', label: 'Labrador on GitHub', href: GITHUB_REPOSITORY }],
			editLink: { baseUrl: RELEASE_SOURCE
				? `${GITHUB_REPOSITORY}/blob/${RELEASE_SOURCE.commit}/website/`
				: `${GITHUB_REPOSITORY}/edit/${EDIT_BRANCH}/website/` },
			customCss: ['./src/styles/site.css'],
			routeMiddleware: './src/route-data.ts',
			components: {
				Head: './src/components/overrides/Head.astro',
				Header: './src/components/overrides/Header.astro',
				Footer: './src/components/overrides/Footer.astro',
				EditLink: './src/components/overrides/EditLink.astro',
				MarkdownContent: './src/components/overrides/MarkdownContent.astro',
				Sidebar: './src/components/overrides/Sidebar.astro',
				Banner: './src/components/overrides/Banner.astro',
				Hero: './src/components/overrides/Hero.astro',
			},
			// Every group starts collapsed; Starlight opens the one holding the
			// current page, so the reader sees where they are without scrolling.
			sidebar: [
				{ label: 'Overview', link: '/docs/' },
				{
					label: 'Get Started',
					collapsed: true,
					items: [
						{ label: 'Introduction', link: '/docs/get-started/' },
						{ label: 'Install the tools', link: '/docs/get-started/prerequisites/' },
						{ label: 'Get the starter project', link: '/docs/get-started/starter/' },
						{ label: 'Make a first change', link: '/docs/get-started/first-change/' },
						{ label: 'Read your starter\'s C++', link: '/docs/concepts/read-your-code/' },
						{ label: 'Setup words', link: '/docs/get-started/glossary/' },
						{ label: 'Read a build error', link: '/docs/get-started/build-errors/' },
						{ label: 'Edit and debug in Visual Studio', link: '/docs/get-started/debug-your-game/' },
						// The route for readers who use Git, which makes the same project.
						{
							label: 'With Git instead',
							collapsed: true,
							items: [
								{ label: 'Build Labrador', link: '/docs/get-started/build-labrador/' },
								{ label: 'Run the minimal sample', link: '/docs/get-started/run-minimal/' },
								{ label: 'Start your own project', link: '/docs/get-started/your-project/' },
							],
						},
					],
				},
				{ label: 'Concepts', collapsed: true, items: [{ autogenerate: { directory: 'docs/concepts' } }] },
				{
					label: 'Guides',
					collapsed: true,
					items: [
						{ label: 'Overview', link: '/docs/guides/' },
						{
							label: 'Core Engine Guides',
							collapsed: true,
							items: [
								{ label: 'Run the samples', link: '/docs/guides/samples/' },
								{ label: 'Sprites and text', link: '/docs/guides/sprites-and-text/' },
								{ label: 'Render targets and scissor clipping', link: '/docs/guides/render-targets-and-clipping/' },
								{ label: 'Input', link: '/docs/guides/input/' },
								{ label: 'Copy keyboard rebinding', link: '/docs/guides/rebinding/' },
								{ label: 'Menus', link: '/docs/guides/menus/' },
								{ label: 'Settings and saves', link: '/docs/guides/settings-and-saves/' },
								{ label: 'Recover a failed save', link: '/docs/guides/save-recovery/' },
								{ label: 'Content and the manifest', link: '/docs/guides/assets/' },
								{ label: 'Collision', link: '/docs/guides/collision/' },
								{ label: 'Audio', link: '/docs/guides/audio/' },
								{ label: 'Local multiplayer', link: '/docs/guides/local-multiplayer/' },
								{ label: 'Test your game', link: '/docs/guides/testing/' },
								{ label: 'Profiling and GPU debugging', link: '/docs/guides/profiling/' },
							],
						},
						{
							label: 'Starter Project Tutorials',
							collapsed: true,
							items: [
								{ label: 'Put a picture in your game', link: '/docs/guides/your-picture/' },
								{ label: 'Animate a sprite sheet', link: '/docs/guides/your-animation/' },
								{ label: 'Fonts and text in your game', link: '/docs/guides/your-font/' },
								{ label: 'Play a sound in your game', link: '/docs/guides/your-sound/' },
								{ label: 'Play sounds from an XWB bank', link: '/docs/guides/your-sound-xwb/' },
								{ label: 'Colours, the window and the background', link: '/docs/guides/your-window/' },
								{ label: 'Write a post-processing shader', link: '/docs/guides/your-shader/' },
								{ label: 'Add a screen to your game', link: '/docs/guides/your-screen/' },
								{ label: 'Add a second level', link: '/docs/guides/your-level/' },
								{ label: 'Make a title menu', link: '/docs/guides/your-menu/' },
								{ label: 'Add a rule and a test', link: '/docs/guides/your-rule/' },
								{ label: 'Roll a die in your game', link: '/docs/guides/your-random/' },
								{ label: 'Copy the components into your game', link: '/docs/guides/your-components/' },
								{ label: 'Put collision in your game', link: '/docs/guides/your-collision/' },
								{ label: 'A camera that follows the player', link: '/docs/guides/your-camera/' },
								{ label: 'Two players in your game', link: '/docs/guides/your-two-players/' },
								{ label: 'Save settings in your game', link: '/docs/guides/your-settings/' },
								{ label: 'Rename your game', link: '/docs/guides/your-name/' },
								{ label: 'Install optional content tools', link: '/docs/guides/content-tools/' },
							],
						},
						{
							label: 'Publishing & CI',
							collapsed: true,
							items: [
								{ label: 'Ship a Windows release', link: '/docs/guides/windows-release/' },
								{ label: 'Send your game to a friend', link: '/docs/guides/your-release/' },
								{ label: 'Keep matching Release symbols', link: '/docs/guides/release-symbols/' },
								{ label: 'Build for the browser', link: '/docs/guides/browser/' },
								{ label: 'Put your game on the web', link: '/docs/guides/your-web-page/' },
								{ label: 'Put your game on a web host', link: '/docs/guides/web-host/' },
								{ label: 'Embed the LineSweeper bundle', link: '/docs/guides/linesweeper-bundle/' },
								{ label: 'Check your game in CI', link: '/docs/guides/ci/' },
								{ label: 'Check your browser build in CI', link: '/docs/guides/browser-ci/' },
								{ label: 'Save and undo changes with Git', link: '/docs/guides/your-git/' },
								{ label: 'Put your project on GitHub', link: '/docs/guides/your-github/' },
								{ label: 'Put your project in Git', link: '/docs/guides/starter-to-git/' },
							],
						},
						{
							label: 'Upgrading & Support',
							collapsed: true,
							items: [
								{ label: 'Move your engine pin', link: '/docs/guides/move-pin/' },
								{ label: 'Update your code for a newer Labrador', link: '/docs/guides/migrate/' },
								{ label: 'Move a starter project to a newer Labrador', link: '/docs/guides/starter-update/' },
								{ label: 'Which Labrador you have', link: '/docs/guides/your-version/' },
								{ label: 'Ask for help', link: '/docs/guides/ask-for-help/' },
							],
						},
					],
				},
				{
					label: 'API Reference',
					collapsed: true,
					items: [
						{ label: 'About the reference', link: '/docs/reference/' },
						{ label: 'Common tasks', link: '/docs/reference/quick-reference/' },
						// One collapsed group per module, in the order published.ts lists them.
						...REFERENCE_MODULES.map((module) => ({
							label: module.name,
							collapsed: true,
							items: [
								{ label: 'Overview', link: `/${moduleSlug(module)}/` },
								{ autogenerate: { directory: `docs/reference/${module.name}` } },
							],
						})),
					],
				},
				{ label: 'Design', collapsed: true, items: [{ autogenerate: { directory: 'docs/design' } }] },
				{ label: 'Troubleshooting', link: '/docs/troubleshooting/' },
			],
			plugins: [starlightLinksValidator()],
		}),
	],
});
