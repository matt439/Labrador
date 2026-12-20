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


def evidence_manifest(root: Path) -> dict[str, dict[str, int | str]]:
    manifest = {}
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.name in {"success.json", "failure.json"}:
            continue
        content = path.read_bytes()
        manifest[path.relative_to(root).as_posix()] = {
            "bytes": len(content), "sha256": hashlib.sha256(content).hexdigest(),
        }
    return manifest


def refresh_terminal_manifest(root: Path) -> None:
    marker_path = root / "success.json"
    marker = json.loads(marker_path.read_text())
    marker["evidence_files"] = evidence_manifest(root)
    write_json(marker_path, marker)


def window_display(refresh: int | None = 144, monitor: str | None = r"\\.\DISPLAY1") -> dict:
    snapshot = {"monitor_id": monitor, "nominal_refresh_hz": refresh}
    return {"sampling": "before_frame_loop_and_after_last_present",
            "refresh_scope": "nominal_configured_integer_hz_not_measured",
            "start": dict(snapshot), "end": dict(snapshot)}


def without_window_display(value):
    """Leave all pre-existing verdicts, samples, targets and summaries available for equality checks."""
    if isinstance(value, dict):
        return {key: without_window_display(item) for key, item in value.items()
                if key not in {"window_display", "window_display_context"}}
    if isinstance(value, list):
        return [without_window_display(item) for item in value]
    return value



class AnalysisTestBase(unittest.TestCase):
    def evidence(self, root: Path) -> dict:
        now = datetime.now(timezone.utc)
        document = config(now)
        document["authorization"]["allow_launch"] = True
        worker_sha = "e" * 64
        release_document = {
            "schema_version": 1,
            "scope": "labrador-cloud-performance-payload",
            "git": {"commit": "c" * 40, "dirty": True, "status_sha256": "d" * 64},
            "files": {"source/tools/cloud_performance/worker.ps1": {
                "sha256": worker_sha, "bytes": 1,
            }},
        }
        document["bundle"]["release_sha256"] = hashlib.sha256(
            canonical(release_document)).hexdigest()
        config_sha = hashlib.sha256(canonical(validate_config(document))).hexdigest()
        shared = {
            "schema_version": 1,
            "run_id": document["run_id"],
            "bundle_sha256": document["bundle"]["sha256"],
            "release_sha256": document["bundle"]["release_sha256"],
            "config_sha256": config_sha,
            "worker_sha256": worker_sha,
        }
        write_json(root / "output" / "config.json", document)
        write_json(root / "output" / "release.json", release_document)
        template_bytes = canonical(infrastructure.template(
            document, require_authorization=True, check_time=False))
        template_path = root / "output" / "template.json"
        template_path.parent.mkdir(parents=True, exist_ok=True)
        template_path.write_bytes(template_bytes)
        template_sha = hashlib.sha256(template_bytes).hexdigest()
        shared["template_sha256"] = template_sha
        write_json(root / "ssm" / "launch.json", shared | {
            "stack_id": "stack", "instance_id": "i-test", "command_id": "command",
        })
        completed = (now + timedelta(minutes=1)).isoformat()
        gpu_row = "NVIDIA L4-6Q, 0x1234, 555.1, P0, 40, 1000, 5000"
        write_json(root / "output" / "host.json", {
            "schema_version": 1,
            "run_id": document["run_id"],
            "instance": {
                "instanceType": document["instance_type"], "imageId": document["ami_id"],
                "region": document["region"], "availabilityZone": document["availability_zone"],
                "instanceId": "i-test", "accountId": "123456789012",
            },
            "cpu_options": {"core_count": 4, "logical_processors": 4},
            "cpu": [{"Name": "AMD EPYC"}],
            "os": {"build_number": "20348"},
            "video": [{"Name": "NVIDIA L4-6Q", "CurrentHorizontalResolution": 1920,
                       "CurrentVerticalResolution": 1080, "CurrentRefreshRate": 60}],
            "session": {"id": 0, "user": "SYSTEM"},
            "aws_identity": {
                "role_name": "labrador-runner-role",
                "account_id": "123456789012",
                "caller_arn": "arn:aws:sts::123456789012:assumed-role/labrador-runner-role/i-test",
            },
            "visual_cpp_runtime": [
                {"name": "MSVCP140.dll", "version": "14.0"},
                {"name": "VCRUNTIME140.dll", "version": "14.0"},
                {"name": "VCRUNTIME140_1.dll", "version": "14.0"},
            ],
            "power_plan": "Power Scheme GUID: 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c",
            "nvidia_smi_before": [gpu_row], "nvidia_smi_after": [gpu_row],
            "nvidia_smi_identity": ["NVIDIA L4-6Q|0x1234|555.1"],
            "completed_utc": completed,
            "bundle_sha256": document["bundle"]["sha256"],
            "release_sha256": document["bundle"]["release_sha256"],
            "config_sha256": config_sha, "worker_sha256": worker_sha,
            "template_sha256": template_sha,
        })
        write_json(root / "output" / "success.json", shared | {
            "status": "success", "completed_utc": completed,
        })
        samples = []
        for ordinal in range(document["workload"]["sample_frames"]):
            samples.append({
                "ordinal": ordinal,
                "update_ns": 5 + ordinal,
                "begin_ns": 10 + ordinal,
                "record_submit_ns": 20 + ordinal,
                "present_ns": 30 + ordinal,
                "whole_frame_ns": 65 + 4 * ordinal,
                "scheduled_interval_ns": 16_666_667 + ordinal,
            })
        summary = {phase: phase_summary([sample[phase] for sample in samples])
                   for phase in analysis.PHASES}
        for repetition in range(1, document["workload"]["repetitions"] + 1):
            write_json(root / "output" / "results" / f"result-d3d11-{repetition:03d}.json", {
                "schema_version": 1,
                "scope": "linesweeper_frame_benchmark",
                "status": "complete",
                "run": document["run_id"],
                "release_sha256": document["bundle"]["release_sha256"],
                "started_utc": now.isoformat(),
                "finished_utc": completed,
                "build": {"configuration": "release", "render_backend": "d3d11"},
                "measurement_class": "hardware_raster",
                "render_device": {"api": "Direct3D 11", "device_name": "NVIDIA L4-6Q",
                                  "vendor_id": 0x10DE, "device_id": 1, "kind": "hardware"},
                "workload": {"name": "full_well_top_out",
                             "resolution": {"width": 1280, "height": 720},
                             "refresh_hz": 60, "warmup_frames": 120, "sample_frames": 100,
                             "live_particles": 9600, "target_frame_ns": 16666667},
                "timing": {"clock": "std::chrono::steady_clock", "unit": "nanoseconds",
                           "summary_method": "nearest-rank",
                           "interval_scope": (
                               "software-paced frame-start interval; not display scan-out"),
                           "sample_count": 100,
                           "scheduled_interval_ns": [
                               sample["scheduled_interval_ns"] for sample in samples]},
                "samples": samples,
                "summary": summary,
            })
        evidence_root = root / "output"
        write_json(root / "output" / "success.json", shared | {
            "status": "success", "completed_utc": completed,
            "evidence_files": evidence_manifest(evidence_root),
        })
        return document

    def replace_samples(self, root: Path, repetition: int, samples: list[dict]) -> None:
        path = root / "output" / "results" / f"result-d3d11-{repetition:03d}.json"
        result = json.loads(path.read_text())
        result["samples"] = samples
        result["timing"]["scheduled_interval_ns"] = [
            sample["scheduled_interval_ns"] for sample in samples]
        result["summary"] = {
            phase: phase_summary([sample[phase] for sample in samples])
            for phase in analysis.PHASES + analysis.PACING_PHASES
            if phase in samples[0]
        }
        write_json(path, result)
        refresh_terminal_manifest(root / "output")

    def record_policies(self, root: Path) -> None:
        for path in (root / "output" / "results").glob("result-*.json"):
            result = json.loads(path.read_text())
            result["timing"].update({"pacer": "win32_high_resolution_waitable_timer",
                                     "deadline_policy": "absolute_catch_up"})
            result["render_device"].update({"present_mode": "dxgi_sync_interval",
                                            "requested_swap_interval": 1,
                                            "reported_swap_interval": None})
            for sample in result["samples"]:
                sample.update({"pacing_wait_ns": 1000, "start_lateness_ns": 100})
            for phase in analysis.PACING_PHASES:
                result["summary"][phase] = phase_summary(
                    [sample[phase] for sample in result["samples"]])
            write_json(path, result)
        refresh_terminal_manifest(root / "output")

    def analyze_command(self, root: Path) -> tuple[int, dict]:
        stdout = io.StringIO()
        argv = ["tools.cloud_performance", "analyze", "--input", str(root),
                "--out", str(root / "analysis.json")]
        with mock.patch.object(sys, "argv", argv), contextlib.redirect_stdout(stdout):
            status = cli.main()
        return status, json.loads(stdout.getvalue())
