"""Offline unit tests for tools/consumer_check/fetchcontent_check.py."""

from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from tools.tests.tool_fixtures import load_tool

ROOT = Path(__file__).resolve().parents[3]
fetchcontent_check = load_tool("tools/consumer_check/fetchcontent_check.py")


class FetchContentCheckTests(unittest.TestCase):
    def test_generate_project_writes_expected_files_and_manifest(self) -> None:
        engine_manifest = json.loads((ROOT / "vcpkg.json").read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory() as tmp:
            work_dir = Path(tmp)
            generated = fetchcontent_check.generate_project(
                ROOT,
                work_dir,
                render_backend="null",
                audio_backend="null",
            )
            names = [path.name for path in generated]
            self.assertEqual(
                names,
                ["CMakeLists.txt", "CMakePresets.json", "main.cpp", "vcpkg.json"],
            )

            cmake_text = (work_dir / "CMakeLists.txt").read_text(encoding="utf-8")
            self.assertIn("cmake_minimum_required(VERSION 3.26)", cmake_text)
            self.assertIn("include(FetchContent)", cmake_text)
            self.assertIn("FetchContent_Declare(", cmake_text)
            self.assertIn("FetchContent_MakeAvailable(labrador)", cmake_text)
            self.assertIn('include("${labrador_SOURCE_DIR}/cmake/add_game.cmake")', cmake_text)
            self.assertIn("labrador_add_game(FetchSmoke", cmake_text)
            self.assertIn("SMOKE_TEST", cmake_text)

            manifest = json.loads((work_dir / "vcpkg.json").read_text(encoding="utf-8"))
            self.assertEqual(manifest["name"], "fetchsmoke")
            self.assertEqual(manifest["dependencies"], engine_manifest["dependencies"])
            self.assertEqual(manifest["builtin-baseline"], engine_manifest["builtin-baseline"])

            presets = json.loads((work_dir / "CMakePresets.json").read_text(encoding="utf-8"))
            cache_vars = presets["configurePresets"][0]["cacheVariables"]
            self.assertEqual(cache_vars["LABRADOR_RENDER_BACKEND"], "null")
            self.assertEqual(cache_vars["LABRADOR_AUDIO_BACKEND"], "null")

    def test_validate_ctest_inventory_accepts_single_consumer_test(self) -> None:
        output = (
            "Test project C:/tmp/out/build/fetch-debug\n"
            "  Test #1: FetchSmokeSmokeTests\n"
            "\n"
            "Total Tests: 1\n"
        )
        fetchcontent_check.validate_ctest_inventory(output)

    def test_validate_ctest_inventory_rejects_leaked_engine_tests(self) -> None:
        leaked = (
            "Test project C:/tmp/out/build/fetch-debug\n"
            "  Test #1: FetchSmokeSmokeTests\n"
            "  Test #2: MathTests\n"
            "\n"
            "Total Tests: 2\n"
        )
        with self.assertRaises(RuntimeError):
            fetchcontent_check.validate_ctest_inventory(leaked)

    def test_dry_run_exits_zero_without_running_build(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            work_dir = Path(tmp) / "consumer"
            code = fetchcontent_check.main(["--dry-run", "--work-dir", str(work_dir)])
            self.assertEqual(code, 0)
            self.assertTrue((work_dir / "CMakeLists.txt").is_file())
            self.assertTrue((work_dir / "vcpkg.json").is_file())

    def test_refuses_non_empty_work_dir(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            work_dir = Path(tmp) / "nonempty"
            work_dir.mkdir()
            (work_dir / "existing.txt").write_text("keep", encoding="utf-8")
            with self.assertRaises(RuntimeError):
                fetchcontent_check.generate_project(ROOT, work_dir)


if __name__ == "__main__":
    unittest.main()
