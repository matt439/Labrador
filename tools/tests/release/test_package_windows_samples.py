"""Offline unit tests for tools/release/package_windows_samples.py."""

from __future__ import annotations

import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.tests.tool_fixtures import load_tool

ROOT = Path(__file__).resolve().parents[3]
packager = load_tool("tools/release/package_windows_samples.py")


def _make_fake_build_dir(build_dir: Path) -> None:
    """Create a synthetic x64-release build tree with all six samples and noise files."""
    for folder, exe_name, _ in packager.SAMPLES:
        sample_dir = build_dir / "samples" / folder
        sample_dir.mkdir(parents=True, exist_ok=True)
        (sample_dir / exe_name).write_bytes(b"MZ-fake-exe-" + folder.encode("ascii"))
        (sample_dir / "manifest.json").write_text("{}", encoding="utf-8")
        (sample_dir / "fonts").mkdir(exist_ok=True)
        (sample_dir / "fonts" / "font.spritefont").write_bytes(b"font")
        # Noise files that MUST be excluded
        (sample_dir / f"{Path(exe_name).stem}.pdb").write_bytes(b"pdb")
        (sample_dir / f"{Path(exe_name).stem}.ilk").write_bytes(b"ilk")
        (sample_dir / "SampleTests.exe").write_bytes(b"test-exe")
        (sample_dir / "CMakeFiles").mkdir(exist_ok=True)
        (sample_dir / "CMakeFiles" / "internal.obj").write_bytes(b"obj")
        (sample_dir / "cmake_install.cmake").write_text("# install", encoding="utf-8")

    # vcpkg runtime DLL + notices
    vcpkg_bin = build_dir / "vcpkg_installed" / "x64-windows" / "bin"
    vcpkg_bin.mkdir(parents=True, exist_ok=True)
    (vcpkg_bin / "SDL3.dll").write_bytes(b"MZ-fake-sdl3")

    vcpkg_share = build_dir / "vcpkg_installed" / "x64-windows" / "share"
    for pkg in ("sdl3", "stb", "lodepng"):
        pkg_dir = vcpkg_share / pkg
        pkg_dir.mkdir(parents=True, exist_ok=True)
        (pkg_dir / "copyright").write_text(f"{pkg} license\n", encoding="utf-8")


class PackageWindowsSamplesTests(unittest.TestCase):
    def test_packages_all_six_samples_notices_and_excludes_noise(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            build_dir = tmp_path / "build"
            _make_fake_build_dir(build_dir)
            out_zip = tmp_path / "out" / "samples.zip"

            code = packager.main([
                "--build-dir", str(build_dir),
                "--output", str(out_zip),
                "--release", "v0.4.0",
            ])
            self.assertEqual(code, 0)
            self.assertTrue(out_zip.is_file())

            with zipfile.ZipFile(out_zip, "r") as archive:
                names = archive.namelist()

            # Sorted deterministically
            self.assertEqual(names, sorted(names))

            # Top-level README and notices
            self.assertIn(f"{packager.TOP_DIR}/README.txt", names)
            for notice in (
                "Labrador.txt",
                "Labrador-NOTICE.txt",
                "rapidjson.txt",
                "OFL-JetBrainsMono.txt",
                "SDL3.txt",
                "stb.txt",
                "lodepng.txt",
            ):
                self.assertIn(f"{packager.TOP_DIR}/notices/{notice}", names)

            # All 6 sample EXEs + SDL3.dll + content
            for folder, exe_name, _ in packager.SAMPLES:
                self.assertIn(f"{packager.TOP_DIR}/{folder}/{exe_name}", names)
                self.assertIn(f"{packager.TOP_DIR}/{folder}/SDL3.dll", names)
                self.assertIn(f"{packager.TOP_DIR}/{folder}/manifest.json", names)

            # No excluded files
            for name in names:
                self.assertFalse(name.endswith(".pdb"), f"Leaked PDB: {name}")
                self.assertFalse(name.endswith(".ilk"), f"Leaked ILK: {name}")
                self.assertFalse(name.endswith("Tests.exe"), f"Leaked test exe: {name}")
                self.assertNotIn("CMakeFiles/", name)
                self.assertFalse(name.endswith("cmake_install.cmake"))

    def test_deterministic_bytes_across_repeated_runs(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            build_dir = tmp_path / "build"
            _make_fake_build_dir(build_dir)
            zip1 = tmp_path / "first.zip"
            zip2 = tmp_path / "second.zip"

            packager.main(["--build-dir", str(build_dir), "--output", str(zip1)])
            packager.main(["--build-dir", str(build_dir), "--output", str(zip2)])
            self.assertEqual(zip1.read_bytes(), zip2.read_bytes())

    def test_refuses_missing_sample_exe(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            build_dir = tmp_path / "build"
            (build_dir / "samples" / "minimal").mkdir(parents=True)
            with self.assertRaises(packager.Refusal):
                packager.collect_package_entries(ROOT, build_dir)

    def test_refuses_invalid_release_tag(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            build_dir = tmp_path / "build"
            _make_fake_build_dir(build_dir)
            with self.assertRaises(packager.Refusal):
                packager.collect_package_entries(ROOT, build_dir, release="not-a-tag")


if __name__ == "__main__":
    unittest.main()
