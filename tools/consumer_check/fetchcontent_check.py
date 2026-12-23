"""Verify CMake FetchContent consumption of Labrador from a standalone consumer project.

Generates a minimal consumer CMake project that pulls Labrador via
`FetchContent_Declare` / `FetchContent_MakeAvailable`, links `LabradorEngine`
and `labrador_settings` through `labrador_add_game(... SMOKE_TEST)`, derives
its top-level `vcpkg.json` from the engine's manifest, and asserts that
`ctest -N` registers only the consumer's `FetchSmokeSmokeTests` target with
zero engine tests or samples leaked.

Modes:
- `--dry-run` (default): generate the consumer project and print the CMake and
  CTest commands without invoking compilers or build tools.
- `--execute`: configure, build, verify the CTest inventory, and run CTest.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

CONSUMER_DIR = Path(__file__).resolve().parent
if str(CONSUMER_DIR) not in sys.path:
    sys.path.insert(0, str(CONSUMER_DIR))
import assemble  # noqa: E402

EXPECTED_TEST = "FetchSmokeSmokeTests"
CTEST_ENTRY_RE = re.compile(r"^\s*Test\s+#\d+:\s+(\S+)\s*$")
CTEST_TOTAL_RE = re.compile(r"^\s*Total Tests:\s+(\d+)\s*$")


def consumer_vcpkg_manifest(engine_manifest: Path) -> dict:
    """Derive a FetchContent consumer's top-level vcpkg.json from Labrador's manifest."""
    manifest = assemble.derived_manifest(engine_manifest)
    manifest["name"] = "fetchsmoke"
    return manifest


def consumer_cmakelists(engine_dir: Path) -> str:
    """Return the consumer project's CMakeLists.txt using FetchContent."""
    engine_posix = engine_dir.resolve().as_posix()
    return f"""cmake_minimum_required(VERSION 3.26)
project(FetchSmoke LANGUAGES CXX)

enable_testing()

include(FetchContent)
FetchContent_Declare(
    labrador
    SOURCE_DIR "{engine_posix}"
)
FetchContent_MakeAvailable(labrador)

include("${{labrador_SOURCE_DIR}}/cmake/add_game.cmake")
labrador_add_game(FetchSmoke
    NATIVE_MAIN main.cpp
    SMOKE_TEST
)
"""


def consumer_presets(render_backend: str | None, audio_backend: str | None) -> dict:
    """Return a minimal CMakePresets.json chaining vcpkg."""
    cache_variables: dict[str, str] = {
        "CMAKE_BUILD_TYPE": "Debug",
    }
    if render_backend:
        cache_variables["LABRADOR_RENDER_BACKEND"] = render_backend
    if audio_backend:
        cache_variables["LABRADOR_AUDIO_BACKEND"] = audio_backend
    return {
        "version": 6,
        "configurePresets": [
            {
                "name": "fetch-debug",
                "generator": "Ninja",
                "binaryDir": "${sourceDir}/out/build/fetch-debug",
                "toolchainFile": "$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake",
                "cacheVariables": cache_variables,
            }
        ],
        "buildPresets": [
            {
                "name": "fetch-debug",
                "configurePreset": "fetch-debug",
            }
        ],
        "testPresets": [
            {
                "name": "fetch-debug",
                "configurePreset": "fetch-debug",
                "output": {"outputOnFailure": True},
            }
        ],
    }


def consumer_main_cpp() -> str:
    """Return a minimal consumer main.cpp that uses run_app and honours --smoke-test."""
    return """#include "engine/app/run_app.h"
#include "engine/core/state.h"

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <cstdint>
#include <memory>
#include <string_view>

namespace
{
	constexpr std::uint64_t smoke_frames = 5;

	class SmokeState : public labrador::State
	{
	public:
		explicit SmokeState(labrador::Application* app, bool smoke_test) :
			app_(app), smoke_test_(smoke_test)
		{
		}

		void init() override {}

		void update(float) override
		{
			if (smoke_test_ && app_->frame_timings().frame >= smoke_frames)
			{
				app_->quit();
			}
		}

		void draw(labrador::Renderer&) const override {}

	private:
		labrador::Application* app_ = nullptr;
		bool smoke_test_ = false;
	};

	int run_fetch_smoke(bool smoke_test)
	{
		labrador::ApplicationOptions options;
		options.window_class_name = L"FetchSmokeWindowClass";
		options.window_title = L"FetchSmoke";
		options.resolution = labrador::ScreenResolution::s_1280_720;
		options.visible = !smoke_test;
		options.vsync = !smoke_test;
		options.view_capacity = 1;

		return labrador::run_app(
			std::move(options),
			[smoke_test](labrador::Application& app)
			{
				return std::make_unique<SmokeState>(&app, smoke_test);
			});
	}
}

#if defined(_WIN32)
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command_line, int)
{
	const bool smoke_test = command_line != nullptr &&
		std::wstring_view(command_line).find(L"--smoke-test") != std::wstring_view::npos;
	return run_fetch_smoke(smoke_test);
}
#else
int main(int argc, char** argv)
{
	bool smoke_test = false;
	for (int index = 1; index < argc; ++index)
	{
		if (std::string_view(argv[index]) == "--smoke-test")
		{
			smoke_test = true;
		}
	}
	return run_fetch_smoke(smoke_test);
}
#endif
"""


def generate_project(
    engine_dir: Path,
    work_dir: Path,
    *,
    render_backend: str | None = None,
    audio_backend: str | None = None,
) -> list[Path]:
    """Write the FetchContent consumer project files into work_dir."""
    if work_dir.exists() and any(work_dir.iterdir()):
        raise RuntimeError(f"Refusing to overwrite non-empty --work-dir: {work_dir}")
    work_dir.mkdir(parents=True, exist_ok=True)
    files = {
        work_dir / "CMakeLists.txt": consumer_cmakelists(engine_dir),
        work_dir / "CMakePresets.json": json.dumps(
            consumer_presets(render_backend, audio_backend), indent=2
        ) + "\n",
        work_dir / "vcpkg.json": json.dumps(
            consumer_vcpkg_manifest(engine_dir / "vcpkg.json"), indent=2
        ) + "\n",
        work_dir / "main.cpp": consumer_main_cpp(),
    }
    for path, content in files.items():
        path.write_text(content, encoding="utf-8", newline="\n")
    return sorted(files.keys())


def parse_ctest_inventory(output: str) -> tuple[list[str], int | None]:
    """Extract test names and Total Tests count from `ctest -N` output."""
    tests: list[str] = []
    total: int | None = None
    for line in output.splitlines():
        match = CTEST_ENTRY_RE.match(line)
        if match:
            tests.append(match.group(1))
            continue
        total_match = CTEST_TOTAL_RE.match(line)
        if total_match:
            total = int(total_match.group(1))
    return tests, total


def validate_ctest_inventory(output: str) -> None:
    """Assert that `ctest -N` lists only EXPECTED_TEST and zero leaked engine tests."""
    tests, total = parse_ctest_inventory(output)
    if tests != [EXPECTED_TEST] or total != 1:
        raise RuntimeError(
            f"Expected only [{EXPECTED_TEST}] (Total Tests: 1), "
            f"got {tests} (Total Tests: {total})."
        )


def planned_commands(work_dir: Path) -> list[list[str]]:
    """Return the exact configure/build/inventory/test commands for work_dir."""
    build_dir = work_dir / "out" / "build" / "fetch-debug"
    return [
        ["cmake", "--preset", "fetch-debug"],
        ["cmake", "--build", "--preset", "fetch-debug"],
        ["ctest", "-N", "--test-dir", str(build_dir)],
        ["ctest", "--preset", "fetch-debug", "--no-tests=error", "--output-on-failure"],
    ]


def run_step(command: list[str], cwd: Path, *, capture: bool = False) -> str:
    print(f"+ {' '.join(command)}")
    completed = subprocess.run(
        command,
        cwd=cwd,
        text=True,
        encoding="utf-8",
        errors="replace",
        capture_output=capture,
        check=False,
    )
    if capture and completed.stdout:
        print(completed.stdout, end="")
    if capture and completed.stderr:
        print(completed.stderr, end="", file=sys.stderr)
    if completed.returncode != 0:
        raise RuntimeError(f"Command failed with exit code {completed.returncode}: {' '.join(command)}")
    return completed.stdout if capture else ""


def execute_check(
    engine_dir: Path,
    work_dir: Path,
    *,
    execute: bool,
    render_backend: str | None,
    audio_backend: str | None,
) -> int:
    generated = generate_project(
        engine_dir,
        work_dir,
        render_backend=render_backend,
        audio_backend=audio_backend,
    )
    print(f"Generated FetchContent consumer project in {work_dir} ({len(generated)} files).")
    commands = planned_commands(work_dir)
    if not execute:
        print("Dry run — planned commands:")
        for command in commands:
            print(f"  {' '.join(command)}")
        return 0

    if not os.environ.get("VCPKG_ROOT"):
        raise RuntimeError("VCPKG_ROOT must be set to run --execute.")

    run_step(commands[0], work_dir)
    run_step(commands[1], work_dir)
    inventory_output = run_step(commands[2], work_dir, capture=True)
    validate_ctest_inventory(inventory_output)
    print(f"CTest inventory verified: [{EXPECTED_TEST}] (0 leaked engine tests).")
    run_step(commands[3], work_dir)
    print("FetchContent consumer check passed.")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument(
        "--dry-run",
        action="store_true",
        help="Generate the consumer project and print planned commands (default).",
    )
    mode.add_argument(
        "--execute",
        action="store_true",
        help="Configure, build, check CTest inventory, and run CTest.",
    )
    parser.add_argument(
        "--engine",
        type=Path,
        default=Path(__file__).resolve().parents[2],
        help="Path to the Labrador engine checkout (default: this repository).",
    )
    parser.add_argument(
        "--work-dir",
        type=Path,
        default=None,
        help="Directory to generate the consumer project in (default: temporary directory).",
    )
    parser.add_argument(
        "--render-backend",
        default=None,
        help="Optional LABRADOR_RENDER_BACKEND override (e.g. null, d3d11, gl, vulkan).",
    )
    parser.add_argument(
        "--audio-backend",
        default=None,
        help="Optional LABRADOR_AUDIO_BACKEND override (e.g. null, sdl3).",
    )
    args = parser.parse_args(argv)

    engine_dir = args.engine.resolve()
    if not (engine_dir / "CMakeLists.txt").is_file() or not (engine_dir / "vcpkg.json").is_file():
        print(f"Error: {engine_dir} does not look like a Labrador checkout.", file=sys.stderr)
        return 2

    if args.work_dir is not None:
        return execute_check(
            engine_dir,
            args.work_dir.resolve(),
            execute=args.execute,
            render_backend=args.render_backend,
            audio_backend=args.audio_backend,
        )

    with tempfile.TemporaryDirectory(prefix="labrador-fetchcontent-") as tmp:
        return execute_check(
            engine_dir,
            Path(tmp),
            execute=args.execute,
            render_backend=args.render_backend,
            audio_backend=args.audio_backend,
        )


if __name__ == "__main__":
    try:
        sys.exit(main())
    except RuntimeError as error:
        print(f"Error: {error}", file=sys.stderr)
        sys.exit(1)
