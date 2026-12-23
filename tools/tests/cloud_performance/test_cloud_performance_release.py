"""Offline release tests using synthetic data and local fixtures."""

from __future__ import annotations

import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path

from tools.cloud_performance import release
from tools.tests.cloud_performance.cloud_performance_fixtures import config
from tools.tests.tool_fixtures import isolate_repository, isolated_git_environment


class ReleaseTests(unittest.TestCase):
    def test_bundle_records_dirty_source_and_detects_tamper(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            repo = root / "repo"
            repo.mkdir()
            git_env, hooks = isolated_git_environment(root, "Test")
            def git(*args):
                subprocess.run(["git", *args], cwd=repo, check=True, env=git_env,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            git("init")
            isolate_repository(git, hooks)
            (repo / "engine").mkdir()
            (repo / "engine" / "tracked.cpp").write_text("tracked", encoding="utf-8")
            (repo / "CMakeLists.txt").write_text("project(Test)", encoding="utf-8")
            git("add", ".")
            git("commit", "-m", "base")
            (repo / "engine" / "dirty.cpp").write_text("uncommitted", encoding="utf-8")
            payload = root / "payload"
            payload.mkdir()
            (payload / "LineSweeperFrameBench.exe").write_bytes(b"binary")
            archive = root / "out" / "bundle.zip"
            result = release.bundle(payload, archive, root=repo)
            manifest = release.verify(archive, result["archive_sha256"])
            self.assertTrue(manifest["git"]["dirty"])
            self.assertIn("source/engine/dirty.cpp", manifest["files"])
            self.assertIn("payload/LineSweeperFrameBench.exe", manifest["files"])
            release.verify_workspace_snapshot(manifest, repo)
            (repo / "engine" / "tracked.cpp").write_text("changed", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "source drift"):
                release.verify_workspace_snapshot(manifest, repo)
            tampered = root / "tampered.zip"
            with zipfile.ZipFile(archive) as source, zipfile.ZipFile(tampered, "w") as output:
                for member in source.infolist():
                    data = source.read(member.filename)
                    output.writestr(member.filename, b"changed" if member.filename.endswith(".exe") else data)
            with self.assertRaisesRegex(ValueError, "drift"):
                release.verify(tampered)

    def test_archive_traversal_and_output_overwrite_are_refused(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            archive = root / "bad.zip"
            with zipfile.ZipFile(archive, "w") as output:
                output.writestr("../escape", b"bad")
            with self.assertRaisesRegex(ValueError, "root"):
                release.verify(archive)
            payload = root / "payload"
            payload.mkdir()
            (payload / "operator.pem").write_text("secret", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "credentials"):
                release.payload_files(payload)
            repo = root / "repo"
            repo.mkdir()
            git_env, hooks = isolated_git_environment(root, "Test")
            def git(*args):
                subprocess.run(["git", *args], cwd=repo, check=True, env=git_env,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            git("init")
            isolate_repository(git, hooks)
            existing = root / "existing.zip"
            existing.write_bytes(b"already here")
            with self.assertRaises(FileExistsError):
                release.bundle(payload, existing, root=repo)
            self.assertEqual(existing.read_bytes(), b"already here")

    def test_declared_backend_requires_executable_and_both_assets(self):
        backend = config()["workload"]["backends"]
        manifest = {"files": {
            "payload/d3d11/LineSweeperFrameBench.exe": {},
        }}
        with self.assertRaisesRegex(ValueError, "runtime input"):
            release.verify_benchmark_payload(manifest, backend)

        manifest["files"].update({
            "payload/d3d11/fonts/jetbrains_mono_bold_16.spritefont": {},
            "payload/d3d11/textures/white.dds": {},
        })
        release.verify_benchmark_payload(manifest, backend)


if __name__ == "__main__":
    unittest.main()
