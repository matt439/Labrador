"""Package prebuilt Windows x64 Release Labrador samples into a deterministic ZIP.

Packages all six runnable sample executables from a built `x64-release` tree
alongside their runtime content, runtime DLLs, a top-level README.txt, and
third-party licence notices under `notices/`.

Debug symbols (`.pdb`), import libraries (`.lib`, `.exp`, `.ilk`), CMake
internals, and `*Tests.exe` test binaries are excluded.

Optional `--verify` extracts the generated ZIP to a temporary directory and
runs `--smoke-test` on `MinimalSample.exe` and `CollisionSample.exe` from the
extracted folders.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[1] / "lib"
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))
import deterministic_zip  # noqa: E402
import git_local  # noqa: E402

TOP_DIR = "labrador-samples-windows-x64"
TAG_RE = re.compile(r"v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")

SAMPLES: tuple[tuple[str, str, str], ...] = (
    ("minimal", "MinimalSample.exe", "Starter template: moving label, confirm screen, keyboard/gamepad/touch."),
    ("linesweeper", "LineSweeperSample.exe", "Complete falling-block game with 10,000-particle bursts."),
    ("collision", "CollisionSample.exe", "Collision layers, masks, walls, triggers, and analytic resolution."),
    ("audio", "AudioSample.exe", "Sound banks, WAV assets, and looping effect instances."),
    ("local_multiplayer", "LocalMultiplayerSample.exe", "Two-player split-screen views with independent cameras."),
    ("components", "ComponentsGallery.exe", "Copyable UI and input widgets gallery."),
)

SMOKE_TEST_SAMPLES: tuple[tuple[str, str], ...] = (
    ("minimal", "MinimalSample.exe"),
    ("collision", "CollisionSample.exe"),
)

EXCLUDED_SUFFIXES = frozenset({
    ".pdb",
    ".exp",
    ".lib",
    ".ilk",
    ".obj",
    ".tlog",
    ".lastbuildstate",
    ".log",
    ".tmp",
    ".cmake",
})

EXCLUDED_DIR_NAMES = frozenset({
    "CMakeFiles",
    "content",
    "Testing",
})

EXCLUDED_FILE_NAMES = frozenset({
    "CTestTestfile.cmake",
    "cmake_install.cmake",
})


class Refusal(SystemExit):
    """Usage or input-state refusal (exit code 2)."""

    def __init__(self, reason: str) -> None:
        super().__init__(2)
        self.reason = reason

    def __str__(self) -> str:
        return self.reason


def _is_engine_git_repo(engine: Path) -> bool:
    if not (engine / ".git").exists():
        return False
    try:
        toplevel = git_local.git(engine, "rev-parse", "--show-toplevel", text=True).stdout.strip()
        return Path(toplevel).resolve() == engine.resolve()
    except (git_local.GitError, OSError):
        return False


def commit_zip_time(engine: Path) -> tuple[int, int, int, int, int, int]:
    """Return HEAD committer UTC timestamp for deterministic ZIP entries."""
    if not _is_engine_git_repo(engine):
        return (2026, 1, 1, 0, 0, 0)
    try:
        seconds = int(git_local.git(engine, "log", "-1", "--format=%ct", text=True).stdout.strip())
        return max(deterministic_zip.DEFAULT_ZIP_TIME, tuple(time.gmtime(seconds)[:6]))
    except (git_local.GitError, ValueError):
        return (2026, 1, 1, 0, 0, 0)


def engine_commit(engine: Path) -> str:
    if not _is_engine_git_repo(engine):
        return "unknown"
    try:
        return git_local.git(engine, "rev-parse", "HEAD", text=True).stdout.strip()
    except git_local.GitError:
        return "unknown"


def engine_version(engine: Path) -> str:
    manifest = engine / "vcpkg.json"
    if not manifest.is_file():
        return "unknown"
    return str(json.loads(manifest.read_text(encoding="utf-8")).get("version-string", "unknown"))


def is_excluded_sample_path(rel_path: Path, expected_exe: str) -> bool:
    """Return True if a file inside a sample build directory must not be packaged."""
    if any(part in EXCLUDED_DIR_NAMES for part in rel_path.parts[:-1]):
        return True
    name = rel_path.name
    if name in EXCLUDED_FILE_NAMES:
        return True
    suffix = rel_path.suffix.lower()
    if suffix in EXCLUDED_SUFFIXES:
        return True
    if suffix == ".exe" and name.lower() != expected_exe.lower():
        return True
    return False


def build_readme_text(engine: Path, release: str | None) -> str:
    version_line = release if release else f"development build (vcpkg.json {engine_version(engine)})"
    commit = engine_commit(engine)
    lines = [
        "Labrador — Prebuilt Windows x64 Release Samples",
        "===============================================",
        "",
        f"Version: {version_line}",
        f"Commit:  {commit}",
        "Backend: Direct3D 11 + SDL3 (Windows x64 Release)",
        "",
        "Samples included",
        "----------------",
    ]
    for folder, exe, description in SAMPLES:
        lines.append(f"  {folder}\\{exe}")
        lines.append(f"      {description}")
    lines.extend([
        "",
        "Requirements",
        "------------",
        "- Windows 10/11 (x64) with a Direct3D 11 hardware GPU.",
        "  (Ordinary Direct3D Release builds refuse software-only adapters.)",
        "- Microsoft Visual C++ 2015-2022 Redistributable (x64) if not already installed.",
        "",
        "Each sample folder is self-contained: double-click its .exe or run it from",
        "any working directory. Third-party licence notices are in notices\\.",
        "",
        "Documentation & source: https://labradorengine.com/examples/",
        "",
    ])
    return "\r\n".join(lines)


RUNTIME_DLL_ALLOWLIST = frozenset({"sdl3.dll"})


def read_cmake_cache(build_dir: Path) -> dict[str, str]:
    """Read key=value entries from build_dir/CMakeCache.txt."""
    cache_path = build_dir / "CMakeCache.txt"
    entries: dict[str, str] = {}
    if not cache_path.is_file():
        return entries
    for line in cache_path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line or line.startswith(("#", "//")) or "=" not in line:
            continue
        key_type, value = line.split("=", 1)
        key = key_type.split(":", 1)[0].strip()
        if key:
            entries[key] = value.strip()
    return entries


def validate_build_identity(build_dir: Path, cache: dict[str, str]) -> str:
    """Validate that build_dir is a Windows Release D3D11 + SDL3 hardware build and return its triplet."""
    if not (build_dir / "CMakeCache.txt").is_file():
        raise Refusal(f"CMakeCache.txt not found in build directory: {build_dir}")
    build_type = cache.get("CMAKE_BUILD_TYPE", "")
    if build_type != "Release":
        raise Refusal(f"Expected CMAKE_BUILD_TYPE=Release in {build_dir}, got '{build_type}'.")
    render_backend = cache.get("LABRADOR_RENDER_BACKEND", "")
    if render_backend != "d3d11":
        raise Refusal(f"Expected LABRADOR_RENDER_BACKEND=d3d11 in {build_dir}, got '{render_backend}'.")
    audio_backend = cache.get("LABRADOR_AUDIO_BACKEND", "")
    if audio_backend and audio_backend != "sdl3":
        raise Refusal(f"Expected LABRADOR_AUDIO_BACKEND=sdl3 in {build_dir}, got '{audio_backend}'.")
    software_test = cache.get("LABRADOR_D3D_SOFTWARE_TEST", "").upper()
    if software_test in ("ON", "TRUE", "1", "YES"):
        raise Refusal(f"Refusing to package WARP software-test build (LABRADOR_D3D_SOFTWARE_TEST={software_test}).")
    return cache.get("VCPKG_TARGET_TRIPLET") or "x64-windows"


def resolve_vcpkg_installed_dir(build_dir: Path, cache: dict[str, str] | None = None) -> Path:
    """Resolve VCPKG_INSTALLED_DIR from CMakeCache.txt, falling back to build_dir/vcpkg_installed."""
    values = cache if cache is not None else read_cmake_cache(build_dir)
    configured = values.get("VCPKG_INSTALLED_DIR", "")
    if configured:
        return Path(configured)
    return build_dir / "vcpkg_installed"


def collect_notices(
    engine: Path,
    build_dir: Path,
    *,
    triplet: str = "x64-windows",
    cache: dict[str, str] | None = None,
) -> dict[str, Path]:
    """Collect required and vcpkg licence notice files."""
    notices: dict[str, Path] = {}
    required = {
        "notices/Labrador.txt": engine / "LICENSE",
        "notices/Labrador-NOTICE.txt": engine / "NOTICE",
        "notices/rapidjson.txt": engine / "external" / "rapidjson" / "license.txt",
        "notices/OFL-JetBrainsMono.txt": engine / "samples" / "minimal" / "content" / "fonts" / "OFL.txt",
    }
    for arc_name, src in required.items():
        if not src.is_file():
            raise Refusal(f"Required notice file missing: {src}")
        notices[arc_name] = src

    vcpkg_share = resolve_vcpkg_installed_dir(build_dir, cache) / triplet / "share"
    vcpkg_notices = {
        "notices/SDL3.txt": vcpkg_share / "sdl3" / "copyright",
        "notices/stb.txt": vcpkg_share / "stb" / "copyright",
        "notices/lodepng.txt": vcpkg_share / "lodepng" / "copyright",
    }
    for arc_name, src in vcpkg_notices.items():
        if not src.is_file():
            raise Refusal(f"Required third-party notice file missing: {src}")
        notices[arc_name] = src
    return notices


def collect_vcpkg_runtime_dlls(
    build_dir: Path,
    *,
    triplet: str = "x64-windows",
    cache: dict[str, str] | None = None,
) -> list[Path]:
    """Return allowlisted runtime DLLs from vcpkg_installed/<triplet>/bin if present."""
    bin_dir = resolve_vcpkg_installed_dir(build_dir, cache) / triplet / "bin"
    if not bin_dir.is_dir():
        return []
    return sorted(
        p for p in bin_dir.iterdir()
        if p.is_file() and p.name.lower() in RUNTIME_DLL_ALLOWLIST
    )


def collect_package_entries(
    engine: Path,
    build_dir: Path,
    *,
    release: str | None = None,
) -> dict[str, bytes | Path]:
    """Build a sorted mapping of archive-relative paths to file Paths or bytes."""
    if release is not None and not TAG_RE.fullmatch(release):
        raise Refusal(f"Invalid --release tag '{release}'; expected vX.Y.Z.")

    samples_root = build_dir / "samples"
    if not samples_root.is_dir():
        raise Refusal(f"Build directory does not contain samples/: {build_dir}")

    cache = read_cmake_cache(build_dir)
    triplet = validate_build_identity(build_dir, cache)

    entries: dict[str, bytes | Path] = {
        f"{TOP_DIR}/README.txt": build_readme_text(engine, release).encode("utf-8"),
    }

    for arc_name, src in collect_notices(engine, build_dir, triplet=triplet, cache=cache).items():
        entries[f"{TOP_DIR}/{arc_name}"] = src

    vcpkg_dlls = collect_vcpkg_runtime_dlls(build_dir, triplet=triplet, cache=cache)

    for folder, exe_name, _ in SAMPLES:
        sample_dir = samples_root / folder
        exe_path = sample_dir / exe_name
        if not exe_path.is_file():
            raise Refusal(f"Expected sample executable not found: {exe_path}")

        included_dlls: set[str] = set()
        for path in sorted(sample_dir.rglob("*")):
            if not path.is_file():
                continue
            rel = path.relative_to(sample_dir)
            if is_excluded_sample_path(rel, exe_name):
                continue
            arc_path = f"{TOP_DIR}/{folder}/{rel.as_posix()}"
            entries[arc_path] = path
            if len(rel.parts) == 1 and path.suffix.lower() == ".dll":
                included_dlls.add(path.name.lower())

        for dll in vcpkg_dlls:
            if dll.name.lower() not in included_dlls:
                entries[f"{TOP_DIR}/{folder}/{dll.name}"] = dll
                included_dlls.add(dll.name.lower())

        if "sdl3.dll" not in included_dlls:
            raise Refusal(f"Required runtime DLL SDL3.dll missing for sample '{folder}'.")

    return dict(sorted(entries.items()))


def write_deterministic_zip(
    entries: dict[str, bytes | Path],
    output_path: Path,
    zip_time: tuple[int, int, int, int, int, int],
) -> tuple[str, int]:
    """Write entries to output_path deterministically and return (sha256_hex, size_bytes)."""
    deterministic_zip.write_deterministic_zip(entries, output_path, zip_time)
    digest = hashlib.sha256(output_path.read_bytes()).hexdigest()
    size = output_path.stat().st_size
    return digest, size


def verify_zip_smoke_tests(zip_path: Path) -> None:
    """Extract zip_path to a temporary directory and run --smoke-test on supported samples."""
    with tempfile.TemporaryDirectory(prefix="labrador-samples-verify-") as tmp:
        extract_root = Path(tmp)
        with zipfile.ZipFile(zip_path, "r") as archive:
            archive.extractall(extract_root)
        for folder, exe_name in SMOKE_TEST_SAMPLES:
            exe = extract_root / TOP_DIR / folder / exe_name
            if not exe.is_file():
                raise RuntimeError(f"Extracted ZIP is missing {folder}/{exe_name}")
            print(f"Verifying {folder}/{exe_name} --smoke-test ...")
            completed = subprocess.run(
                [str(exe), "--smoke-test"],
                cwd=extract_root,
                capture_output=True,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=60,
                check=False,
            )
            if completed.returncode != 0:
                detail = completed.stderr.strip() or completed.stdout.strip()
                raise RuntimeError(
                    f"{folder}/{exe_name} --smoke-test exited with {completed.returncode}: "
                    f"{detail}"
                )
            print(f"  PASS: {folder}/{exe_name} --smoke-test (exit 0)")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--build-dir",
        type=Path,
        required=True,
        help="Path to the built x64-release directory (e.g. out/build/x64-release).",
    )
    parser.add_argument(
        "--output",
        type=Path,
        required=True,
        help="Path of the output ZIP archive to write.",
    )
    parser.add_argument(
        "--release",
        default=None,
        help="Optional release tag label (e.g. v0.5.0).",
    )
    parser.add_argument(
        "--engine",
        type=Path,
        default=Path(__file__).resolve().parents[2],
        help="Path to the Labrador repository root (default: this checkout).",
    )
    parser.add_argument(
        "--verify",
        action="store_true",
        help="Extract the ZIP to a temp directory and run --smoke-test on supported samples.",
    )
    args = parser.parse_args(argv)

    engine = args.engine.resolve()
    build_dir = args.build_dir.resolve()
    output = args.output.resolve()

    entries = collect_package_entries(engine, build_dir, release=args.release)
    zip_time = commit_zip_time(engine)
    digest, size = write_deterministic_zip(entries, output, zip_time)
    print(f"Wrote {output} ({len(entries)} entries, {size:,} bytes)")
    print(f"SHA-256: {digest}")

    if args.verify:
        verify_zip_smoke_tests(output)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Refusal as refusal:
        print(f"Error: {refusal}", file=sys.stderr)
        sys.exit(refusal.code)
    except RuntimeError as error:
        print(f"Error: {error}", file=sys.stderr)
        sys.exit(1)
