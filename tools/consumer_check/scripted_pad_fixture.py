"""Add an opt-in same-library pad fixture after an assembled starter's baseline checks."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys

CMAKE_TEMPLATE = """
# A consumer fixture; the distributed starter retains its own two tests.
add_executable(ScriptedPadConsumerTests
    {source_path})
target_link_libraries(ScriptedPadConsumerTests PRIVATE LabradorEngine labrador_settings)
if(EMSCRIPTEN)
    target_link_options(ScriptedPadConsumerTests PRIVATE "-sENVIRONMENT=node")
endif()
add_test(NAME ScriptedPadConsumerTests COMMAND ScriptedPadConsumerTests)
set_tests_properties(ScriptedPadConsumerTests PROPERTIES TIMEOUT 60)
"""


def prepare(project: Path, source_engine: Path | None = None) -> None:
    """Check the assembled project and fixture before changing its CMake file."""
    root = project / "CMakeLists.txt"
    text = root.read_text(encoding="utf-8")
    if text.count("add_subdirectory(game)") != 1:
        raise ValueError("Expected one add_subdirectory(game); assemble a fresh starter first.")
    if "ScriptedPadConsumerTests" in text:
        raise ValueError("The scripted pad fixture is already present; use a fresh starter.")
    if source_engine is not None:
        fixture = source_engine / "tools/consumer_check/scripted_pad.cpp"
        if not fixture.is_file():
            raise ValueError(f"Missing consumer fixture: {fixture}")
        destination = project / "game/scripted_pad_fixture/scripted_pad.cpp"
        if destination.exists():
            raise ValueError(f"Refusing to overwrite game-owned file at {destination}")
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(fixture.read_bytes())
        cmake_source = "game/scripted_pad_fixture/scripted_pad.cpp"
    else:
        fixture = project / "external/labrador/tools/consumer_check/scripted_pad.cpp"
        if not fixture.is_file():
            raise ValueError(f"Missing consumer fixture: {fixture}")
        cmake_source = "external/labrador/tools/consumer_check/scripted_pad.cpp"
    root.write_text(text + CMAKE_TEMPLATE.format(source_path=cmake_source), encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="an assembled starter after its baseline checks")
    parser.add_argument("--source", type=Path, default=None,
                        help="Labrador repository root holding tools/consumer_check/scripted_pad.cpp")
    options = parser.parse_args()
    source_engine = options.source.resolve() if options.source is not None else None
    prepare(options.project.resolve(), source_engine)
    print("Added ScriptedPadConsumerTests; build and run it against the configured engine.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as error:
        print(f"scripted pad fixture: {error}", file=sys.stderr)
        sys.exit(2)
