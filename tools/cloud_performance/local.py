"""Analysis of local LineSweeperFrameBench JSON captures."""

from __future__ import annotations

import math
import re
from pathlib import Path
from typing import Any

from .common import integer
from .evidence import (
    _backend_summary,
    _device_identity,
    _observation,
    _sample_phases,
    _utc,
    _validate_presentation,
    _validate_window_display,
)
from .statistics import (
    FRAME_PHASES,
    INTERPRETATION,
    PACING_PHASES,
    PHASES,
    _diagnostics,
    _json,
    _summary,
    _target_frame_ns,
    _withheld,
)

LOCAL_BACKENDS = ("d3d11", "gl", "vulkan")
# pacer -> (deadline_policy, interval_scope, whether the pacer's own phases are recorded)
LOCAL_PACERS = {
    "presentation_driven": (
        "none", "presentation-driven frame-start interval; not display scan-out", False),
    "win32_high_resolution_waitable_timer": (
        "absolute_catch_up", "software-paced frame-start interval; not display scan-out", True),
}
LOCAL_INTERPRETATION = (
    "A local capture is checked against its own contract only: no host, release, adapter "
    "or deadline declaration exists, so any vendor is accepted and the machine file the "
    "local procedure writes names the session. Repetitions are numbered in command-line "
    "order within each backend. The verdict rule is the cloud lane's. Under "
    "presentation_driven pacing there is no software pacer, so pacer idle is read from the "
    "gap between one frame's end and the next start; any gap of 1% of a period or more "
    "ends the tail there. The signature therefore holds when frames in the tail start one "
    "target period apart with no such gap. work_limited then says update plus "
    "record/submit takes the period; presentation_wait_candidate says begin plus present "
    "takes most of it, which is where synchronised presentation's wait is expected to fall, "
    "but these CPU durations include work and waits and do not establish the cause. "
    "not_locked follows from a gap between frames late in the run, from a cadence that does "
    "not average the period, or from a display whose refresh differs from target_frame_ns "
    "by more than 2%, for which --refresh-hz states the display's rate. A software-paced "
    "capture's period is its pacer's.")
MAX_REFRESH_HZ = 1000


def _refresh_valid(refresh_hz: Any) -> bool:
    """The bench's own range, so that the period is never rounded to zero."""
    return (isinstance(refresh_hz, int) and not isinstance(refresh_hz, bool)
            and 0 < refresh_hz <= MAX_REFRESH_HZ)


def _validate_local_result(result: Any) -> tuple[dict[str, list[int]], bool]:
    """Validate one capture without a declaration; return its phases and pacing kind."""
    if not isinstance(result, dict):
        raise TypeError("benchmark result must be an object")
    if (result.get("schema_version") != 1
            or result.get("scope") != "linesweeper_frame_benchmark"
            or result.get("status") != "complete"):
        raise ValueError("benchmark result has the wrong schema, scope or status")
    _validate_window_display(result)
    if (not isinstance(result.get("run"), str) or not result["run"]
            or not isinstance(result.get("release_sha256"), str)
            or re.fullmatch(r"[0-9a-f]{64}", result["release_sha256"]) is None):
        raise ValueError("benchmark run identifier or release hash is absent")
    started = _utc(result.get("started_utc"), "benchmark started_utc")
    finished = _utc(result.get("finished_utc"), "benchmark finished_utc")
    if finished < started:
        raise ValueError("benchmark finished before it started")
    build = result.get("build")
    if not isinstance(build, dict):
        raise TypeError("benchmark build identity must be an object")
    if (build.get("configuration") != "release"
            or build.get("render_backend") not in LOCAL_BACKENDS
            or result.get("measurement_class") != "hardware_raster"):
        raise ValueError("benchmark was not a Release hardware-raster measurement")
    device = result.get("render_device")
    if not isinstance(device, dict):
        raise TypeError("benchmark render_device must be an object")
    if device.get("kind") != "hardware":
        raise ValueError("benchmark device kind is not hardware")
    if not _validate_presentation(device, build["render_backend"]):
        raise ValueError("benchmark presentation metadata is absent")
    if (not all(isinstance(device.get(field), str) and device[field]
                for field in ("api", "device_name"))
            or any(isinstance(device.get(field), bool) or not isinstance(device.get(field), int)
                   for field in ("vendor_id", "device_id"))):
        raise ValueError("benchmark adapter identity is incomplete")
    workload = result.get("workload")
    if not isinstance(workload, dict):
        raise TypeError("benchmark workload must be an object")
    refresh_hz = workload.get("refresh_hz")
    if (workload.get("name") != "full_well_top_out"
            or not _refresh_valid(refresh_hz)
            or workload.get("target_frame_ns") != _target_frame_ns(refresh_hz)):
        raise ValueError("benchmark workload is not the top-out or its period differs")
    timing = result.get("timing")
    if not isinstance(timing, dict):
        raise TypeError("benchmark timing must be an object")
    pacing = LOCAL_PACERS.get(timing.get("pacer"))
    if (timing.get("clock") != "std::chrono::steady_clock"
            or timing.get("unit") != "nanoseconds"
            or timing.get("summary_method") != "nearest-rank"
            or pacing is None
            or (timing.get("deadline_policy"), timing.get("interval_scope")) != pacing[:2]):
        raise ValueError("benchmark timing or pacing contract differs")
    software = pacing[2]
    samples = result.get("samples")
    if (not isinstance(samples, list) or not samples
            or len(samples) != workload.get("sample_frames")):
        raise ValueError("raw benchmark sample count differs from its workload")
    reported = result.get("summary")
    if not isinstance(reported, dict):
        raise TypeError("benchmark summary must be an object")
    if not software and (
            any(phase in reported for phase in PACING_PHASES)
            or any(isinstance(sample, dict) and any(phase in sample for phase in PACING_PHASES)
                   for sample in samples)):
        raise ValueError("a presentation-driven capture records software pacer phases")
    return _sample_phases(samples, timing, reported,
                          PHASES + PACING_PHASES if software else PHASES), software


def analyze_local(paths: list[str | Path], refresh_hz: int | None = None) -> dict[str, Any]:
    """Apply the cloud lane's lock verdict and pooled summaries to local captures.

    The cloud host attestation is not applied: a local run has no nvidia-smi,
    configuration or release manifest. Everything a capture states about
    itself is still checked, and a failure withholds the analysis.
    """
    if not paths:
        return _withheld("no_results")
    if refresh_hz is not None and not _refresh_valid(refresh_hz):
        return _withheld("refresh_invalid", refresh_hz=refresh_hz)
    entries: dict[str, list[tuple[dict[str, Any], dict[str, list[int]]]]] = {}
    identities: dict[str, tuple[Any, ...]] = {}
    targets: dict[str, int] = {}
    runs: set[str] = set()
    source = None
    try:
        for path in paths:
            source = str(path)
            result = _json(Path(path))
            phases, software = _validate_local_result(result)
            if result["run"] in runs:
                raise ValueError("the same run identifier is given twice")
            runs.add(result["run"])
            if refresh_hz is not None and software:
                raise ValueError("--refresh-hz applies only to presentation-driven captures")
            target = (_target_frame_ns(refresh_hz) if refresh_hz is not None
                      else result["workload"]["target_frame_ns"])
            backend = result["build"]["render_backend"]
            identity = (result["timing"]["pacer"], result.get("release_sha256"),
                        *_device_identity(result["render_device"], True))
            if backend in identities and (identities[backend], targets[backend]) != (
                    identity, target):
                raise ValueError(
                    "executable, render device, pacing or period differs within a backend")
            identities[backend], targets[backend] = identity, target
            backend_entries = entries.setdefault(backend, [])
            observation = _observation(len(backend_entries) + 1, source, result, phases,
                                       target, (software, True))
            observation["run"] = result["run"]
            backend_entries.append((observation, phases))
    except (OSError, ValueError, KeyError, TypeError) as exc:
        return _withheld("result_validation_failed", error=str(exc), source=source)
    return {
        "schema_version": 1,
        "complete": True,
        "scope": "local_captures",
        "interpretation": {**INTERPRETATION, "local_capture": LOCAL_INTERPRETATION},
        "target_frame_source": ("refresh_hz_argument" if refresh_hz is not None
                                else "workload.target_frame_ns"),
        "backends": {
            name: {"pacer": identities[name][0], "release_sha256": identities[name][1],
                   **_backend_summary(entries[name], identities[name][2:], targets[name])}
            for name in sorted(entries)
        },
    }
