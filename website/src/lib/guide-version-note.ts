import { compareTags } from '../../scripts/published-versions.mjs';

export interface GuideVersionNoteState {
	latestRelease: string;
	shippedInLatest: boolean;
	fallbackTag: string | undefined;
}

export function resolveGuideVersionNote(
	releaseTags: readonly string[],
	firstRelease?: string,
	options?: { releaseSource?: boolean },
): GuideVersionNoteState {
	const sorted = [...releaseTags].sort((a, b) => compareTags(b, a));
	const latestRelease = sorted[0] ?? 'latest';
	if (!options?.releaseSource && firstRelease && !sorted.includes(firstRelease)) {
		throw new Error(`GuideVersionNote names an unpublished first release: ${firstRelease}`);
	}
	const shippedInLatest = Boolean(firstRelease && sorted.length > 0 && compareTags(firstRelease, latestRelease) <= 0);
	const fallbackTag = shippedInLatest
		? sorted.find((tag) => compareTags(tag, firstRelease!) < 0)
		: sorted[0] ?? 'latest';
	return { latestRelease, shippedInLatest, fallbackTag };
}
