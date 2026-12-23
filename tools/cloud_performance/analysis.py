"""Fail-closed analysis of cloud and local performance evidence."""

from __future__ import annotations

from .evidence import analyze
from .local import (
    LOCAL_BACKENDS,
    LOCAL_INTERPRETATION,
    LOCAL_PACERS,
    MAX_REFRESH_HZ,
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
