"""Offline cloud performance analysis tests."""

from __future__ import annotations

import contextlib
import copy
import hashlib
import io
import json
import sys
import tempfile
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

from tools.cloud_performance import __main__ as cli
from tools.cloud_performance import analysis, infrastructure
from tools.cloud_performance.common import canonical, validate_config
from tools.tests.cloud_performance.cloud_performance_fixtures import config, phase_summary, write_json
from tools.tests.cloud_performance.analysis_fixtures import (
    AnalysisTestBase,
    evidence_manifest,
    refresh_terminal_manifest,
    window_display,
    without_window_display,
)


class WindowDisplayMetadataTests(unittest.TestCase):
    def test_optional_metadata_accepts_legacy_unknown_partial_and_integer_boundaries(self):
        analysis._validate_window_display({})
        for refresh, monitor in ((None, None), (None, r"\\.\DISPLAY1"),
                                 (2, "monitor"), (59, "monitor"), (2_147_483_647, "monitor")):
            document = {"window_display": window_display(refresh, monitor)}
            before = copy.deepcopy(document)
            analysis._validate_window_display(document)
            self.assertEqual(document, before)

    def test_invalid_metadata_and_implicit_unknowns_are_refused(self):
        invalid = [None, False, [], {}]
        for field, value in (("sampling", "per_frame"), ("refresh_scope", "measured_fps"),
                             ("start", None), ("end", [])):
            item = window_display()
            item[field] = value
            invalid.append(item)
        for snapshot in ("start", "end"):
            for field in ("monitor_id", "nominal_refresh_hz"):
                item = window_display()
                del item[snapshot][field]
                invalid.append(item)
            for refresh in (True, False, 0, 1, -60, 60.0, "60", 2_147_483_648):
                item = window_display()
                item[snapshot]["nominal_refresh_hz"] = refresh
                invalid.append(item)
            for monitor in (None, "", 1, True, []):
                item = window_display()
                item[snapshot]["monitor_id"] = monitor
                invalid.append(item)
        for item in invalid:
            with self.subTest(item=item), self.assertRaisesRegex((ValueError, TypeError), "window_display"):
                analysis._validate_window_display({"window_display": item})



class AnalysisEvidenceTests(AnalysisTestBase):
    def test_command_exits_zero_only_for_complete_evidence(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            status, printed = self.analyze_command(root)
            self.assertEqual(status, 0)
            self.assertTrue(printed["complete"])
        with tempfile.TemporaryDirectory() as temporary:
            status, printed = self.analyze_command(Path(temporary))
            self.assertEqual(status, 1)
            self.assertEqual(printed["analysis_withheld"],
                             "terminal_success_marker_missing_or_ambiguous")

    def test_cloud_preserves_display_facts_and_labels_mixed_snapshots_without_changing_policy(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            legacy = analysis.analyze(root)
            expected = []
            for repetition, rate in ((1, 59), (2, 144)):
                path = root / "output/results" / f"result-d3d11-{repetition:03d}.json"
                result = json.loads(path.read_text())
                result["window_display"] = window_display(rate, f"monitor-{repetition}")
                expected.append(result["window_display"])
                write_json(path, result)
            refresh_terminal_manifest(root / "output")
            report = analysis.analyze(root)
            self.assertTrue(report["complete"], report)
            self.assertEqual(without_window_display(report), legacy)
            backend = report["backends"]["d3d11"]
            self.assertEqual([item["window_display"] for item in backend["repetitions"]], expected)
            self.assertEqual(backend["target_frame_ns"], 16_666_667)
            self.assertEqual(backend["window_display_context"]["status"], "mixed_known_snapshots")
            pool = backend["cadence_pools"]["not_locked"]
            self.assertEqual(pool["window_display_context"]["status"], "mixed_known_snapshots")
            self.assertEqual(pool["window_display_context"]["pooling_policy"],
                             "existing_backend_and_cadence_rules_unchanged")

    def test_cloud_rejects_invalid_optional_display_metadata(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            path = root / "output/results/result-d3d11-001.json"
            result = json.loads(path.read_text())
            result["window_display"] = window_display(True)
            write_json(path, result)
            refresh_terminal_manifest(root / "output")
            report = analysis.analyze(root)
            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "result_validation_failed")
            self.assertIn("window_display", report["error"])

    def test_partial_or_changed_presentation_metadata_is_refused(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            path = root / "output" / "results" / "result-d3d11-002.json"
            original = json.loads(path.read_text())
            changes = [
                ("present_mode", "fifo"), ("requested_swap_interval", 0),
                ("requested_swap_interval", True), ("requested_swap_interval", 1.0),
                ("reported_swap_interval", 1),
            ]
            for key, value in changes:
                with self.subTest(field=key, value=value):
                    result = copy.deepcopy(original)
                    result["render_device"][key] = value
                    write_json(path, result)
                    refresh_terminal_manifest(root / "output")
                    report = analysis.analyze(root)
                    self.assertFalse(report["complete"])
                    self.assertIn("presentation", report["error"])
            for field in analysis.PRESENTATION_FIELDS:
                with self.subTest(missing=field):
                    result = copy.deepcopy(original)
                    del result["render_device"][field]
                    write_json(path, result)
                    refresh_terminal_manifest(root / "output")
                    report = analysis.analyze(root)
                    self.assertFalse(report["complete"])
                    self.assertIn("presentation metadata is incomplete", report["error"])

    def test_backend_presentation_contracts_are_checked(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            document = self.evidence(root)
            self.record_policies(root)
            original = json.loads((root / "output" / "results" /
                                   "result-d3d11-001.json").read_text())
            policies = {
                "d3d11": ("dxgi_sync_interval", 1, None),
                "gl": ("wgl_swap_interval", 1, 1),
                "vulkan": ("fifo", None, None),
            }
            for name, policy in policies.items():
                with self.subTest(backend=name):
                    result = copy.deepcopy(original)
                    result["build"]["render_backend"] = name
                    result["render_device"].update(dict(zip(analysis.PRESENTATION_FIELDS, policy)))
                    backend = document["workload"]["backends"][0] | {"name": name}
                    phases = analysis._validate_result(result, backend, document)
                    self.assertEqual(len(phases["pacing_wait_ns"]), 100)
                    result["render_device"]["reported_swap_interval"] = 0
                    with self.assertRaisesRegex(ValueError, "presentation policy"):
                        analysis._validate_result(result, backend, document)

    def test_legacy_and_recorded_policies_cannot_be_mixed_in_one_run(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            path = root / "output" / "results" / "result-d3d11-002.json"
            result = json.loads(path.read_text())
            for field in analysis.PRESENTATION_FIELDS:
                del result["render_device"][field]
            del result["timing"]["pacer"]
            del result["timing"]["deadline_policy"]
            for phase in analysis.PACING_PHASES:
                del result["summary"][phase]
                for sample in result["samples"]:
                    del sample[phase]
            write_json(path, result)
            refresh_terminal_manifest(root / "output")

            report = analysis.analyze(root)

            self.assertFalse(report["complete"])
            self.assertIn("policies are mixed", report["error"])

    def test_omitting_a_whole_metadata_group_cannot_downgrade_the_run(self):
        for category in ("presentation", "pacing"):
            with self.subTest(category=category), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                self.evidence(root)
                self.record_policies(root)
                for path in (root / "output" / "results").glob("result-*.json"):
                    result = json.loads(path.read_text())
                    if category == "presentation":
                        for field in analysis.PRESENTATION_FIELDS:
                            del result["render_device"][field]
                    else:
                        del result["timing"]["pacer"]
                        del result["timing"]["deadline_policy"]
                        for phase in analysis.PACING_PHASES:
                            del result["summary"][phase]
                            for sample in result["samples"]:
                                del sample[phase]
                    write_json(path, result)
                refresh_terminal_manifest(root / "output")

                report = analysis.analyze(root)

                self.assertFalse(report["complete"])
                self.assertIn("must be recorded together", report["error"])

    def test_presentation_driven_diagnostic_cannot_pass_as_cloud_workload(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            path = root / "output" / "results" / "result-d3d11-001.json"
            result = json.loads(path.read_text())
            result["timing"].update({"pacer": "presentation_driven",
                                     "deadline_policy": "none"})
            write_json(path, result)
            refresh_terminal_manifest(root / "output")

            report = analysis.analyze(root)

            self.assertFalse(report["complete"])
            self.assertIn("pacing metadata", report["error"])

    def test_incomplete_or_identity_drift_withholds_analysis(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            (root / "output" / "results" / "result-d3d11-002.json").unlink()
            report = analysis.analyze(root)
            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "evidence_manifest_invalid")

            marker_path = root / "output" / "success.json"
            marker = json.loads(marker_path.read_text())
            marker["evidence_files"].pop("results/result-d3d11-002.json")
            write_json(marker_path, marker)
            report = analysis.analyze(root)
            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "fixed_sample_incomplete")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host = json.loads((root / "output" / "host.json").read_text())
            host["instance"]["imageId"] = "ami-deadbeef"
            write_json(root / "output" / "host.json", host)
            refresh_terminal_manifest(root / "output")
            report = analysis.analyze(root)
            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "host_or_release_identity_invalid")

    def test_nested_non_objects_are_withheld_instead_of_crashing(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host_path = root / "output" / "host.json"
            host = json.loads(host_path.read_text())
            host["instance"] = []
            write_json(host_path, host)
            refresh_terminal_manifest(root / "output")

            report = analysis.analyze(root)

            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "host_or_release_identity_invalid")

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            result_path = root / "output" / "results" / "result-d3d11-001.json"
            result = json.loads(result_path.read_text())
            result["render_device"] = []
            write_json(result_path, result)
            refresh_terminal_manifest(root / "output")

            report = analysis.analyze(root)

            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "result_validation_failed")

    def test_session_gpu_and_deadline_identity_are_enforced(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host_path = root / "output" / "host.json"
            host = json.loads(host_path.read_text())
            host["session"] = {"id": 2, "user": "Administrator"}
            write_json(host_path, host)
            refresh_terminal_manifest(root / "output")
            self.assertEqual(
                analysis.analyze(root)["analysis_withheld"],
                "host_or_release_identity_invalid",
            )

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host_path = root / "output" / "host.json"
            host = json.loads(host_path.read_text())
            host["aws_identity"]["caller_arn"] = (
                "arn:aws:sts::123456789012:assumed-role/unrelated-role/i-test")
            write_json(host_path, host)
            refresh_terminal_manifest(root / "output")
            self.assertEqual(
                analysis.analyze(root)["analysis_withheld"],
                "host_or_release_identity_invalid",
            )

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host_path = root / "output" / "host.json"
            host = json.loads(host_path.read_text())
            host["nvidia_smi_after"][0] = host["nvidia_smi_after"][0].replace(
                "555.1", "556.2")
            write_json(host_path, host)
            refresh_terminal_manifest(root / "output")
            self.assertEqual(
                analysis.analyze(root)["analysis_withheld"],
                "host_or_release_identity_invalid",
            )

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            document = self.evidence(root)
            marker_path = root / "output" / "success.json"
            marker = json.loads(marker_path.read_text())
            marker["completed_utc"] = document["authorization"]["deadline_utc"]
            write_json(marker_path, marker)
            self.assertEqual(
                analysis.analyze(root)["analysis_withheld"],
                "host_or_release_identity_invalid",
            )

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            host = json.loads((root / "output" / "host.json").read_text())
            host["video"][0]["CurrentRefreshRate"] = 30
            write_json(root / "output" / "host.json", host)
            refresh_terminal_manifest(root / "output")
            report = analysis.analyze(root)
            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "host_or_release_identity_invalid")



if __name__ == "__main__":
    unittest.main()
