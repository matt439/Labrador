"""Fail-closed analysis of cloud and local performance evidence."""

from __future__ import annotations

from .evidence import (
    _backend_summary,
    _device_identity,
    _gpu_identity,
    _observation,
    _process_observation_metadata,
    _sample_phases,
    _utc,
    _validate_evidence_files,
    _validate_identity,
    _validate_presentation,
    _validate_result,
    _validate_window_display,
    _window_display_context,
    analyze,
)
from .local import (
    LOCAL_BACKENDS,
    LOCAL_INTERPRETATION,
    LOCAL_PACERS,
    MAX_REFRESH_HZ,
    _refresh_valid,
    _validate_local_result,
    analyze_local,
)
from .statistics import (
    DEVICE_FIELDS,
    FRAME_PHASES,
    HIGH_PERFORMANCE_POWER_PLAN,
    INTERPRETATION,
    PACING_PHASES,
    PHASES,
    PRESENTATION_FIELDS,
    _diagnostics,
    _json,
    _long_call_pattern,
    _percentile,
    _presentation_lock,
    _repetition_ranges,
    _summary,
    _target_frame_ns,
    _vendor_id,
    _withheld,
)

__all__ = [
    "DEVICE_FIELDS",
    "FRAME_PHASES",
    "HIGH_PERFORMANCE_POWER_PLAN",
    "INTERPRETATION",
    "LOCAL_BACKENDS",
    "LOCAL_INTERPRETATION",
    "LOCAL_PACERS",
    "MAX_REFRESH_HZ",
    "PACING_PHASES",
    "PHASES",
    "PRESENTATION_FIELDS",
    "analyze",
    "analyze_local",
]
