import { compareTags } from '../scripts/published-versions.mjs';
import { FIXTURE_ONLY_PATH, FIXTURE_TAGS } from './fixture.mjs';
import { WebDriverError } from './webdriver.mjs';

// What the fixture contains (acceptance/fixture.mjs): its releases, newest
// first, as the release index and the selector list them.
export const RELEASES = [...FIXTURE_TAGS].sort((a, b) => compareTags(b, a));
export const LATEST = RELEASES[0];
export const OLDEST = RELEASES.at(-1);
export const SHARED_PAGE = 'docs/guides/your-version/';
export const SHARED_HEADING = '#what-was-checked';
export const SHARED_TITLE = 'Which Labrador you have';
export const FIXTURE_ONLY = FIXTURE_ONLY_PATH.slice(1);
export const FIXTURE_ONLY_TITLE = 'Fixture-only guide';
export const ERRATUM_TITLE = 'Fixture erratum';
export const CANONICAL_ORIGIN = 'https://labradorengine.com';
export const PHONE_WIDTHS = [320, 360, 430];
export const DESKTOP_WINDOW = { width: 1440, height: 900 };
export const THEMES = ['light', 'dark'];
export const MIN_OUTLINE_PX = 2;

// The arrival notice, written out rather than taken from the site's own
// version-switch.mjs, which is the code under test.
export const EXPECTED_NOTICE = {
	Development: `The page ${FIXTURE_ONLY_PATH} that you were reading in Development is not part of ${OLDEST}, `
		+ `so this is the ${OLDEST} documentation overview.`,
	[LATEST]: `The page ${FIXTURE_ONLY_PATH} that you were reading in ${LATEST} is not part of ${OLDEST}, `
		+ `so this is the ${OLDEST} documentation overview.`,
};

export function versionPath(label) {
	return label === 'Development' ? '/' : `/versions/${label}/`;
}

// The accessible name the driver computes, or null when the driver has no
// such command.
export async function accessibleName(context, element) {
	try {
		return await context.session.send('GET', `${context.session.element(element)}/computedlabel`);
	} catch (error) {
		if (error instanceof WebDriverError && ['unknown command', 'unsupported operation', 'unknown method'].includes(error.code)) return null;
		throw error;
	}
}
