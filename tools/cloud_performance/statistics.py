"""Shared constants and nonparametric statistics for performance analysis."""

from __future__ import annotations

import json
import math
from pathlib import Path
from typing import Any

from .common import integer

PHASES = (
    "update_ns", "begin_ns", "record_submit_ns", "present_ns", "whole_frame_ns",
    "scheduled_interval_ns",
)
FRAME_PHASES = PHASES[:4]
PACING_PHASES = ("pacing_wait_ns", "start_lateness_ns")
PRESENTATION_FIELDS = (
    "present_mode", "requested_swap_interval", "reported_swap_interval",
)
DEVICE_FIELDS = ("api", "device_name", "vendor_id", "device_id", "kind")
# Windows' built-in High performance power scheme, which the host must attest.
HIGH_PERFORMANCE_POWER_PLAN = "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c"


INTERPRETATION = {
    "pooled_summary": (
        "All declared samples and repetitions are retained. Pooled percentiles can "
        "hide differences between processes; inspect cadence_pools, repetitions "
        "and repetition_ranges."),
    "cadence_pools": (
        "Separate raw-sample summaries for whole repetitions with the same "
        "presentation_lock verdict. Every repetition and sample appears in exactly "
        "one pool, including samples before a tail's onset; empty verdicts are omitted. "
        "The verdict classifies the retained tail, not every frame or the cause of "
        "a wait. not_locked can include split cadence and does not mean wait-free. "
        "The existing all-repetition summary is unchanged; no p99 column is selected."),
    "long_begin_or_present": (
        "CPU-observed begin/present durations exceeding half the target frame period. "
        "These include work and waits; their cause and GPU time are not measured. "
        "Episode sample indices are zero-based within each retained repetition. "
        "Alternating spans include both short and long samples; ties retain the first span."),
    "cadence": (
        "Frame-start intervals, not display scan-out. Realized Hz uses the mean "
        "interval; a median alone can hide alternating short and long intervals."),
    "presentation_lock": (
        "A repetition whose pacer never waits from tail_first_sample to the end "
        "while whole frame and interval both average one period has a cadence "
        "signature, not an established cause. If update plus record/submit uses "
        "at least 98% of the budget it is work_limited. If begin plus present "
        "dominates more than half a period while update plus record/submit stays "
        "below half, it is a presentation_wait_candidate; other signatures are "
        "ambiguous_cadence. CPU phase durations include work and waits and do not "
        "prove presentation pacing or GPU cost. Inspect the phases and repetitions "
        "before attributing whole_frame_ns to work or presentation. "
        "docs/performance/2026-09-19-g6f-ratchet.md#2 describes one independently "
        "investigated mechanism."),
}


def _target_frame_ns(refresh_hz: int) -> int:
    """The frame period in whole nanoseconds, rounded as the bench and worker.ps1 round it."""
    return (1_000_000_000 + refresh_hz // 2) // refresh_hz


def _json(path: Path) -> Any:
    with path.open("r", encoding="utf-8-sig") as stream:
        return json.load(stream)


def _withheld(reason: str, **evidence: Any) -> dict[str, Any]:
    return {"schema_version": 1, "complete": False, "analysis_withheld": reason, **evidence}


def _vendor_id(value: Any) -> int:
    if isinstance(value, str):
        return int(value, 0)
    return integer(value, "device.vendor_id")


def _percentile(values: list[int], fraction: float) -> int:
    ordered = sorted(values)
    return ordered[max(0, math.ceil(fraction * len(ordered)) - 1)]


def _summary(values: list[int]) -> dict[str, int]:
    return {
        "count": len(values),
        "min": min(values),
        "p50": _percentile(values, 0.50),
        "p95": _percentile(values, 0.95),
        "p99": _percentile(values, 0.99),
        "max": max(values),
    }


def _long_call_pattern(flags: list[bool]) -> dict[str, Any]:
    """Locate slow episodes without losing their onset to a pooled percentile."""
    indices = [index for index, flagged in enumerate(flags) if flagged]
    longest = alternating = 0
    longest_start = alternating_start = None
    consecutive = changing = 0
    for index, flagged in enumerate(flags):
        consecutive = consecutive + 1 if flagged else 0
        if consecutive > longest:
            longest, longest_start = consecutive, index - consecutive + 1
        changing = (changing + 1 if index and flagged != flags[index - 1] else 1)
        if changing > 1 and changing > alternating:
            alternating, alternating_start = changing, index - changing + 1
    return {
        "count": len(indices),
        "first_sample": indices[0] if indices else None,
        "last_sample": indices[-1] if indices else None,
        "longest_consecutive_count": longest,
        "longest_consecutive_start_sample": longest_start,
        "longest_alternating_count": alternating,
        "longest_alternating_start_sample": alternating_start,
    }


def _presentation_lock(phases: dict[str, list[int]], target_frame_ns: int) -> dict[str, Any]:
    """Report the cadence signature and a conservative phase-based inference.

    The signature is docs/performance/2026-09-19-g6f-ratchet.md#5: from some
    sample to the end of the retained minute the pacer never waits, and the
    whole frame and the frame-start interval both average one period. That
    signature alone also describes CPU work exhausting the frame budget.
    Begin/present must dominate the tail before presentation wait is even a
    candidate; their CPU durations cannot establish the cause of a wait. The
    verdict is over that tail only, so a mid-run onset is reported rather than diluted,
    and the tail must last at least a second so that one catch-up frame at the
    end of a free repetition cannot pass. The pacer's own wait is used where it
    was recorded; a legacy capture retains only the gap between one frame's
    end and the next frame's start, which cannot be seen for the first sample.
    """
    whole_frames = phases["whole_frame_ns"]
    intervals = phases["scheduled_interval_ns"]
    count = len(whole_frames)
    if "pacing_wait_ns" in phases:
        source = "pacing_wait_ns"
        idle_flags = [wait * 100 < target_frame_ns for wait in phases["pacing_wait_ns"]]
    else:
        source = "frame_end_to_next_start"
        idle_flags = [False] + [
            (intervals[index] - whole_frames[index - 1]) * 100 < target_frame_ns
            for index in range(1, count)
        ]
    onset = count
    while onset > 0 and idle_flags[onset - 1]:
        onset -= 1
    tail = count - onset
    minimum_tail = round(1_000_000_000 / target_frame_ns)
    tolerance = target_frame_ns * 2 // 100
    tail_whole_frame = sum(whole_frames[onset:]) / tail if tail else None
    tail_interval = sum(intervals[onset:]) / tail if tail else None
    cadence_signature = (tail >= minimum_tail
                         and abs(tail_whole_frame - target_frame_ns) <= tolerance
                         and abs(tail_interval - target_frame_ns) <= tolerance)
    tail_work = (sum(phases["update_ns"][onset:])
                 + sum(phases["record_submit_ns"][onset:])) / tail if tail else None
    tail_renderer = (sum(phases["begin_ns"][onset:])
                     + sum(phases["present_ns"][onset:])) / tail if tail else None
    classification = "not_locked"
    if cadence_signature:
        if tail_work >= target_frame_ns - tolerance:
            classification = "work_limited"
        elif tail_renderer > target_frame_ns / 2 and tail_work < target_frame_ns / 2:
            classification = "presentation_wait_candidate"
        else:
            classification = "ambiguous_cadence"
    verdict: dict[str, Any] = {
        "verdict": classification,
        "cadence_signature": cadence_signature,
        "pacer_idle_source": source,
        "pacer_idle_threshold_ns": target_frame_ns // 100,
        "pacer_idle_count": sum(idle_flags),
        "tail_first_sample": onset if tail else None,
        "tail_sample_count": tail,
        "minimum_tail_sample_count": minimum_tail,
        "tail_mean_whole_frame_ns": tail_whole_frame,
        "tail_mean_interval_ns": tail_interval,
        "tail_mean_update_record_submit_ns": tail_work,
        "tail_mean_begin_present_ns": tail_renderer,
        "renderer_dominance_threshold_ns": target_frame_ns / 2,
        "tolerance_ns": tolerance,
    }
    if tail and "start_lateness_ns" in phases:
        lateness = phases["start_lateness_ns"][onset:]
        verdict["tail_start_lateness_ns"] = {
            "first": lateness[0], "last": lateness[-1],
            "min": min(lateness), "max": max(lateness),
        }
    return verdict


def _diagnostics(phases: dict[str, list[int]], target_frame_ns: int) -> dict[str, Any]:
    """Describe cadence and long calls without inferring why a call took time."""
    intervals = phases["scheduled_interval_ns"]
    count = len(intervals)
    interval_total = sum(intervals)
    threshold = target_frame_ns // 2
    long_begin = [value > threshold for value in phases["begin_ns"]]
    long_present = [value > threshold for value in phases["present_ns"]]
    long_calls = [begin or present for begin, present in zip(long_begin, long_present)]
    over_budget = sum(value > target_frame_ns for value in phases["whole_frame_ns"])
    diagnostics = {
        "cadence": {
            "mean_interval_ns": interval_total / count,
            "realized_hz": 1_000_000_000 * count / interval_total if interval_total else None,
            "over_target_count": sum(value > target_frame_ns for value in intervals),
            "under_half_target_count": sum(2 * value < target_frame_ns for value in intervals),
            "over_one_and_half_target_count": sum(
                2 * value > 3 * target_frame_ns for value in intervals),
        },
        "whole_frame_over_target_count": over_budget,
        "whole_frame_over_target_fraction": over_budget / count,
        "whole_frame_over_target": _long_call_pattern([
            value > target_frame_ns for value in phases["whole_frame_ns"]]),
        "long_begin_or_present": {
            "threshold_ns": threshold,
            "begin_count": sum(long_begin),
            "present_count": sum(long_present),
            "either_count": sum(long_calls),
            # A count of N/2 alone cannot distinguish alternating long/short
            # calls from one contiguous slow half. Do not join repetitions.
            "adjacent_transition_count": sum(
                left != right for left, right in zip(long_calls, long_calls[1:])),
            "begin": _long_call_pattern(long_begin),
            "present": _long_call_pattern(long_present),
            "either": _long_call_pattern(long_calls),
        },
    }
    if "start_lateness_ns" in phases:
        diagnostics["start_lateness_over_target"] = _long_call_pattern([
            value > target_frame_ns for value in phases["start_lateness_ns"]])
    diagnostics["presentation_lock"] = _presentation_lock(phases, target_frame_ns)
    return diagnostics


def _repetition_ranges(observations: list[dict[str, Any]]) -> dict[str, Any]:
    return {
        phase: {
            percentile: {
                "min": min(item["summary"][phase][percentile] for item in observations),
                "max": max(item["summary"][phase][percentile] for item in observations),
            }
            for percentile in ("p50", "p99")
        }
        for phase in observations[0]["summary"]
    }


