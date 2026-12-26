// IDBFS's Emscripten library dependencies do not pull in run-dependency
// helpers unless another feature (such as source maps or --embed-file) does.
// Force-retain both helpers whenever IDBFS save mounting is enabled.
addToLibrary({
	$addRunDependency__force: true,
	$removeRunDependency__force: true,
});
