"""Assemble the project Get Started's "Start your own project" page builds.

The page is website/src/content/docs/docs/get-started/your-project.mdx. This
does its steps 3 to 6 to an empty folder, taking everything from one engine
tree, which it copies to external/labrador where step 2 adds a submodule:
samples/minimal copied to game/, every include the page lists edited, the
files in website/src/walkthrough/ put where its README says, and the
vcpkg.json the page derives from the engine's own. The assembled copy also
gets game-owned README/comments; the page's manual copy keeps the template's
until the reader changes them. Executable game code is the same. It does not run git
init or git submodule add, and it builds nothing; README.md beside this says
what to run next. starter_zip.py beside this writes the same project, engine
included, to the starter ZIP a release carries.

The include edits and the manifest are derived here by the rules the page's
two components use (website/src/components/IncludeChanges.astro and
ConsumerManifest.astro). A change to either rule is made in both.
"""

from __future__ import annotations

import argparse
import io
import json
import shutil
import sys
from pathlib import Path, PurePosixPath

_TOOLS_LIB = str(Path(__file__).resolve().parents[1] / "lib")
if _TOOLS_LIB not in sys.path:
    sys.path.insert(0, _TOOLS_LIB)
import git_local  # noqa: E402

ENGINE = Path("external/labrador")
SAMPLE = PurePosixPath("samples/minimal")
INCLUDE_FROM = '#include "samples/minimal/'
INCLUDE_TO = '#include "game/'
ENGINE_ROOT_FILES = frozenset({
    "CMakeLists.txt",
    "LICENSE",
    "NOTICE",
    "CHANGES.md",
    "vcpkg.json",
    "samples/minimal/README.md",
    "samples/minimal/game_icon.rc",
    "samples/minimal/dpi_aware.manifest",
    "samples/audio/source/ping.wav",
    "samples/audio/content/sounds/tones.json",
    "samples/audio/content/sounds/tones.xwb",
    "tools/dev/grid_sheet.py",
    "tools/lib/native_process_observation.h",
    "tools/verify/hold_key.ps1",
    "tools/web_bundle/Microsoft-LICENSE.txt",
    "tools/web_bundle/bundle.mjs",
    "tools/consumer_check/save_fixture.py",
    "website/src/walkthrough/game-CMakeLists.txt",
    "website/acceptance/server.mjs",
    "website/scripts/snapshot-source.mjs",
    "tests/web/run_page.mjs",
    "tests/web/chromium_driver.mjs",
    "tests/web/chromium_process.mjs",
    "tests/web/devtools.mjs",
    "tests/web/page_harness.mjs",
    "tests/web/page_wait.mjs",
    "tests/web/sample_key.mjs",
    "tests/render/web/webgl_extension.mjs",
})
ENGINE_DIR_PREFIXES = (
    "cmake/",
    "engine/",
    "external/rapidjson/",
    "samples/components/",
    "tools/save_check/",
)

# Walkthrough file -> where the page puts it (website/src/walkthrough/README.md).
WALKTHROUGH = PurePosixPath("website/src/walkthrough")
PLACED = {
    "root-CMakeLists.txt": "CMakeLists.txt",
    "game-CMakeLists.txt": "game/CMakeLists.txt",
    "game-README.md": "game/README.md",
    "CMakePresets.json": "CMakePresets.json",
    "gitignore.txt": ".gitignore",
    "ci.yml": ".github/workflows/ci.yml",
    "labrador.vsconfig": "labrador.vsconfig",
}

# Optional native command wrappers share one discovery/environment runner.
HELPERS = {
    "build.cmd": "build.cmd",
    "test.cmd": "test.cmd",
    "play.cmd": "play.cmd",
    "starter_commands.ps1": "tools/starter_commands.ps1",
}

# The page's <ConsumerManifest name="mygame" />.
PROJECT_NAME = "mygame"


class Refusal(SystemExit):
    """A run that cannot start as asked: a folder or checkout not in the state
    it needs. It exits 2, the status argparse gives a bad command line, where
    a check that ran and failed exits 1; the entry point prints its reason."""

    def __init__(self, reason: str) -> None:
        super().__init__(2)
        self.reason = reason

    def __str__(self) -> str:
        return self.reason


def tree_files(engine: Path) -> list[Path]:
    """The files a commit of the engine tree would hold, as they are on disk.

    Tracked and untracked-but-not-ignored, so a local run sees uncommitted work
    and never copies out/, node_modules/ or a worktree folder.
    """
    return sorted({Path(name) for name in git_local.tree_files(engine) if (engine / name).is_file()})


def engine_package_files(engine: Path, files: list[Path] | None = None) -> list[Path]:
    """The subset of the engine tree a consumer project needs under external/labrador/."""
    if files is None:
        files = tree_files(engine)
    selected: list[Path] = []
    for relative in files:
        posix = relative.as_posix()
        if posix in ENGINE_ROOT_FILES or posix.startswith(ENGINE_DIR_PREFIXES):
            selected.append(relative)
    return selected


def copy_engine(engine: Path, destination: Path) -> None:
    files = engine_package_files(engine)
    for relative in files:
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(engine / relative, target)
    print(f"engine: {len(files)} files from {engine} to {destination}")


def edited_includes(source: bytes) -> tuple[bytes, list[str]]:
    """The source with each line starting INCLUDE_FROM rewritten, and those lines as edited.

    Line endings are kept as they are, whichever they are.
    """
    lines = io.StringIO(source.decode("utf-8"), newline="").readlines()
    edited = [INCLUDE_TO + line[len(INCLUDE_FROM):] if line.startswith(INCLUDE_FROM) else line for line in lines]
    changes = [after.strip() for before, after in zip(lines, edited) if before != after]
    return "".join(edited).encode("utf-8"), changes


def edited_comments(source: bytes, replacements: dict[str, str], *, html: bool = False) -> bytes:
    """Adapt only standalone C++ or HTML comment lines, keeping indentation and line endings."""
    lines = io.StringIO(source.decode("utf-8"), newline="").readlines()
    edited = []
    inside_html = False
    for line in lines:
        body = line.lstrip(" \t").rstrip("\r\n")
        prefix = line[:len(line) - len(line.lstrip(" \t"))]
        ending = line[len(prefix) + len(body):]
        if html and body.startswith("<!--"):
            inside_html = True
        if (inside_html if html else body.startswith("//")) and body in replacements:
            replacement = replacements[body]
            if ("\n" in replacement or "\r" in replacement
                    or (not html and (not replacement.startswith("//") or replacement.endswith("\\")))
                    or (html and ("<!--" in replacement or "-->" in replacement))):
                raise Refusal("An assembled comment replacement must remain one comment line.")
            line = prefix + replacement + ending
        edited.append(line)
        if html and "-->" in body:
            inside_html = False
    return "".join(edited).encode("utf-8")


def derived_manifest(engine_manifest: Path) -> dict:
    """The game's vcpkg.json: every dependency the engine's vcpkg.json names, unchanged, at its baseline."""
    engine = json.loads(engine_manifest.read_text(encoding="utf-8"))
    return {
        "name": PROJECT_NAME,
        "version-string": "0.1.0",
        "dependencies": engine["dependencies"],
        "builtin-baseline": engine["builtin-baseline"],
    }


def project_files(engine: Path, files: list[Path] | None = None) -> dict[str, bytes]:
    """Every file of the assembled project except the engine, by its path in the project.

    The page's steps 3 to 6: the template under game/ with its includes edited,
    adapted game comments/README, the walkthrough build files and derived vcpkg.json.
    Each path is relative to the project's root and spelt with forward slashes.
    files is the engine tree's listing, tree_files(engine) when not given.
    """
    if files is None:
        files = tree_files(engine)
    project: dict[str, bytes] = {}
    comments = json.loads((engine / WALKTHROUGH / "game-comments.json").read_text(encoding="utf-8"))
    changed = 0
    for relative in files:
        posix = PurePosixPath(relative.as_posix())
        if SAMPLE not in posix.parents:
            continue
        placed = (PurePosixPath("game") / posix.relative_to(SAMPLE)).as_posix()
        content = (engine / relative).read_bytes()
        if posix.suffix in {".h", ".cpp"}:
            content, changes = edited_includes(content)
            changed += len(changes)
            for change in changes:
                print(f"include: {placed}: {change}")
        if posix.suffix in {".h", ".cpp", ".html"}:
            content = edited_comments(content, comments.get(posix.relative_to(SAMPLE).as_posix(), {}),
                                      html=posix.suffix == ".html")
        project[placed] = content
    if changed == 0:
        raise SystemExit(f"No line in {SAMPLE.as_posix()} starts with {INCLUDE_FROM}; the Get Started page needs rewriting.")

    for name, placed in PLACED.items():
        project[placed] = (engine / WALKTHROUGH / name).read_bytes()
        print(f"walkthrough: {name} -> {placed}")

    for name, placed in HELPERS.items():
        project[placed] = (engine / WALKTHROUGH / "helpers" / name).read_bytes()
        print(f"optional helper: {name} -> {placed}")

    manifest = derived_manifest(engine / "vcpkg.json")
    project["vcpkg.json"] = (json.dumps(manifest, indent=2) + "\n").encode("utf-8")
    print(f"vcpkg.json: {', '.join(d if isinstance(d, str) else d['name'] for d in manifest['dependencies'])}")
    return dict(sorted(project.items()))


def assemble(engine: Path, project: Path) -> None:
    if project.exists() and any(project.iterdir()):
        raise Refusal(f"{project} is not empty; assemble into a new folder.")
    copy_engine(engine, project / ENGINE)
    for placed, content in project_files(engine).items():
        target = project / placed
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("project", type=Path, help="the folder to assemble into; new or empty, on a short path")
    parser.add_argument(
        "--engine",
        type=Path,
        default=Path(__file__).resolve().parents[2],
        help="the engine tree to consume (default: the checkout this script is in)",
    )
    arguments = parser.parse_args()
    assemble(arguments.engine.resolve(), arguments.project.resolve())
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Refusal as refusal:
        print(refusal, file=sys.stderr)
        sys.exit(refusal.code)
