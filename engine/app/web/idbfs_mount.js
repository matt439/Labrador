// Optional Emscripten --pre-js hook enabled by LABRADOR_WEB_IDBFS_SAVES=ON.
// Mounts IDBFS at /save in browser environments and pulls persisted saves
// before main() runs, without disturbing Node/headless test runs.
(function () {
	if (typeof window === 'undefined') {
		return;
	}
	const previousPreRun = Module.preRun;
	const mountHook = function () {
		if (typeof FS === 'undefined' || typeof IDBFS === 'undefined') {
			return;
		}
		try {
			FS.mkdir('/save');
		} catch (e) {
			if (!e || e.errno !== 20) {
				// Ignore EEXIST (20); rethrow unexpected filesystem failures.
				throw e;
			}
		}
		const existing = FS.analyzePath('/save').object;
		if (!existing || !existing.mount || existing.mount.type !== IDBFS) {
			FS.mount(IDBFS, {}, '/save');
		}
		if (typeof addRunDependency !== 'function' ||
			typeof removeRunDependency !== 'function') {
			throw new Error(
				'Labrador IDBFS mount requires addRunDependency and removeRunDependency.');
		}
		addRunDependency('labrador_idbfs');
		FS.syncfs(true, function (err) {
			if (err && typeof console !== 'undefined' && console.error) {
				console.error('Labrador IDBFS initial sync failed:', err);
			}
			removeRunDependency('labrador_idbfs');
		});
	};
	if (Array.isArray(previousPreRun)) {
		previousPreRun.push(mountHook);
	} else if (typeof previousPreRun === 'function') {
		Module.preRun = [previousPreRun, mountHook];
	} else {
		Module.preRun = [mountHook];
	}
})();
